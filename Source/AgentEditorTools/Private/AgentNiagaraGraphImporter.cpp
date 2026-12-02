// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentNiagaraGraphImporter.h"

#include "AgentGraphImportCommon.h"
#include "Containers/Map.h"
#include "Containers/Set.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphUtilities.h"
#include "Misc/Base64.h"
#include "Misc/ScopeExit.h"
#include "NiagaraClipboard.h"
#include "NiagaraCommon.h"
#include "NiagaraEditorModule.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraGraph.h"
#include "NiagaraNode.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeInput.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraScriptVariable.h"
#include "NiagaraShared.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "UObject/Class.h"
#include "UObject/ObjectPtr.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"

namespace AgentNiagaraGraphImporterLocal
{

using AgentGraphImportCommon::AddDiagnostic;
using AgentGraphImportCommon::Finish;

static constexpr TCHAR SynchronizationReason[] = TEXT("AgentEditorTools graph import");
static constexpr TCHAR UnsupportedUsageFormat[] = TEXT("%s is a Niagara script used as %s; only module, dynamic input and function scripts are supported");
static constexpr TCHAR NoGraphFormat[] = TEXT("%s has no script graph");
static constexpr TCHAR OutputNodeCountFormat[] = TEXT("%s has %d output nodes; only a graph with exactly one output node is supported");
static constexpr TCHAR NotNiagaraClipboardFormat[] = TEXT("The text for %s is not a Niagara clipboard object with exported nodes");
static constexpr TCHAR EmptyImportFormat[] = TEXT("Importing the node text (%d characters after removing output nodes) into %s created no nodes");
static constexpr TCHAR FunctionNameConflictFormat[] = TEXT("%s already has a function call named '%s'");
static constexpr TCHAR InputTypeConflictFormat[] = TEXT("%s already has a parameter input named '%s' of type %s; the imported one is of type %s");
static constexpr TCHAR PropagatedStaticSwitchFormat[] = TEXT("The function call '%s' propagates static switch parameters, which this tool cannot add to %s");
static constexpr TCHAR ScriptVariableKeptFormat[] = TEXT("%s already has a script variable named '%s' with a different change id; its metadata was kept and the clipboard's was not imported");
static constexpr TCHAR CompileErrorFormat[] = TEXT("%s: %s");
static constexpr TCHAR CompileMessageSeparator[] = TEXT("\n");

static UNiagaraGraph* GetScriptGraph(const UNiagaraScript& Script)
{
	const UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Script.GetLatestSource());
	return Source ? Source->NodeGraph.Get() : nullptr;
}

static UNiagaraNodeOutput* FindSingleOutputNode(UNiagaraScript& Script, FAgentGraphImportResult& Result)
{
	if (!Script.IsStandaloneScript())
	{
		const FString UsageName = StaticEnum<ENiagaraScriptUsage>()->GetNameStringByValue(static_cast<int64>(Script.GetUsage()));
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnsupportedAsset, FString::Printf(UnsupportedUsageFormat, *Result.Asset, *UsageName));
		return nullptr;
	}

	const UNiagaraGraph* Graph = GetScriptGraph(Script);
	if (!Graph)
	{
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnsupportedAsset, FString::Printf(NoGraphFormat, *Result.Asset));
		return nullptr;
	}

	TArray<UNiagaraNodeOutput*> OutputNodes;
	Graph->GetNodesOfClass(OutputNodes);
	if (OutputNodes.Num() != 1)
	{
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnsupportedAsset, FString::Printf(OutputNodeCountFormat, *Result.Asset, OutputNodes.Num()));
		return nullptr;
	}
	return OutputNodes[0];
}

static bool DecodeExportedNodes(const FString& Text, TStrongObjectPtr<UNiagaraClipboardContent>& OutContent, FString& OutNodeText)
{
	OutContent.Reset(FNiagaraClipboard::ClipboardContentFromString(Text));
	return OutContent && !OutContent->ExportedNodes.IsEmpty() && FBase64::Decode(OutContent->ExportedNodes, OutNodeText) && !OutNodeText.IsEmpty();
}

static bool IsParameterInput(const UEdGraphNode* Node)
{
	const UNiagaraNodeInput* InputNode = Cast<UNiagaraNodeInput>(Node);
	return InputNode && InputNode->Usage == ENiagaraInputNodeUsage::Parameter;
}

static void CheckPropagatedStaticSwitches(const TSet<UEdGraphNode*>& PastedNodes, FAgentGraphImportResult& Result)
{
	for (const UEdGraphNode* Node : PastedNodes)
	{
		const UNiagaraNodeFunctionCall* FunctionCall = Cast<UNiagaraNodeFunctionCall>(Node);
		if (FunctionCall && !FunctionCall->PropagatedStaticSwitchParameters.IsEmpty())
		{
			AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::PropagatedStaticSwitch, FString::Printf(PropagatedStaticSwitchFormat, *FunctionCall->GetFunctionName(), *Result.Asset));
		}
	}
}

static void CheckNameConflicts(const UNiagaraGraph& Graph, const TSet<UEdGraphNode*>& PastedNodes, FAgentGraphImportResult& Result)
{
	TSet<FString> ExistingFunctionNames;
	TMap<FName, FNiagaraTypeDefinition> ExistingInputTypes;
	for (UEdGraphNode* Node : Graph.Nodes)
	{
		if (PastedNodes.Contains(Node))
		{
			continue;
		}
		if (const UNiagaraNodeFunctionCall* FunctionCall = Cast<UNiagaraNodeFunctionCall>(Node))
		{
			ExistingFunctionNames.Add(FunctionCall->GetFunctionName());
		}
		else if (IsParameterInput(Node))
		{
			const FNiagaraVariable& Input = CastChecked<UNiagaraNodeInput>(Node)->Input;
			ExistingInputTypes.Add(Input.GetName(), Input.GetType());
		}
	}

	for (const UEdGraphNode* Node : PastedNodes)
	{
		if (const UNiagaraNodeFunctionCall* FunctionCall = Cast<UNiagaraNodeFunctionCall>(Node))
		{
			if (ExistingFunctionNames.Contains(FunctionCall->GetFunctionName()))
			{
				AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::NameConflict, FString::Printf(FunctionNameConflictFormat, *Result.Asset, *FunctionCall->GetFunctionName()));
			}
		}
		else if (IsParameterInput(Node))
		{
			const FNiagaraVariable& Input = CastChecked<UNiagaraNodeInput>(Node)->Input;
			const FNiagaraTypeDefinition* ExistingType = ExistingInputTypes.Find(Input.GetName());
			if (ExistingType && *ExistingType != Input.GetType())
			{
				AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::NameConflict, FString::Printf(InputTypeConflictFormat, *Result.Asset, *Input.GetName().ToString(), *ExistingType->GetName(), *Input.GetType().GetName()));
			}
		}
	}
}

static bool CheckInCopy(UNiagaraScript& Script, const FString& NodeText, bool bReplace, FAgentGraphImportResult& Result)
{
	UNiagaraScript* CheckCopy = CastChecked<UNiagaraScript>(StaticDuplicateObject(&Script, GetTransientPackage(), NAME_None));
	ON_SCOPE_EXIT
	{
		CheckCopy->ClearFlags(RF_Public | RF_Standalone);
		CheckCopy->MarkAsGarbage();
	};

	UNiagaraGraph* CopyGraph = GetScriptGraph(*CheckCopy);
	check(CopyGraph);

	TSet<UEdGraphNode*> PastedNodes;
	FEdGraphUtilities::ImportNodesFromText(CopyGraph, NodeText, PastedNodes);
	if (PastedNodes.IsEmpty())
	{
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::EmptyImport, FString::Printf(EmptyImportFormat, NodeText.Len(), *Result.Asset));
		return false;
	}

	const int32 DiagnosticsBeforeCheck = Result.Diagnostics.Num();
	CheckPropagatedStaticSwitches(PastedNodes, Result);
	if (!bReplace)
	{
		CheckNameConflicts(*CopyGraph, PastedNodes, Result);
	}
	return Result.Diagnostics.Num() == DiagnosticsBeforeCheck;
}

static void NotifyGraphChanged(UNiagaraGraph& Graph)
{
	static_cast<UEdGraph&>(Graph).NotifyGraphChanged();
}

static void MarkPastedNodes(UNiagaraGraph& Graph, const TSet<UEdGraphNode*>& PastedNodes, FAgentGraphImportResult& Result)
{
	for (UEdGraphNode* Node : PastedNodes)
	{
		Node->CreateNewGuid();
		if (UNiagaraNode* NiagaraNode = Cast<UNiagaraNode>(Node))
		{
			NiagaraNode->MarkNodeRequiresSynchronization(SynchronizationReason, false);
		}
		Result.CreatedNodes.Add(Node->GetName());
	}
	NotifyGraphChanged(Graph);
}

static void AddClipboardScriptVariables(UNiagaraGraph& Graph, const UNiagaraClipboardContent& Content, FAgentGraphImportResult& Result)
{
	for (const FNiagaraClipboardScriptVariable& ClipboardVariable : Content.ScriptVariables)
	{
		const UNiagaraScriptVariable* SourceVariable = ClipboardVariable.ScriptVariable;
		if (!SourceVariable)
		{
			continue;
		}

		const FName VariableName = SourceVariable->Variable.GetName();
		if (const UNiagaraScriptVariable* ExistingVariable = Graph.GetScriptVariable(VariableName))
		{
			if (ExistingVariable->GetChangeId() != ClipboardVariable.OriginalChangeId)
			{
				AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::ScriptVariableKept, FString::Printf(ScriptVariableKeptFormat, *Result.Asset, *VariableName.ToString()));
			}
			continue;
		}

		UNiagaraScriptVariable* NewVariable = NewObject<UNiagaraScriptVariable>(&Graph, NAME_None, RF_Transactional);
		NewVariable->InitFrom(SourceVariable);
		NewVariable->SetChangeId(ClipboardVariable.OriginalChangeId);
		Graph.GetAllMetaData().Add(NewVariable->Variable, NewVariable);
	}
}

static void FixUpPastedParameterInputs(const UNiagaraGraph& Graph, const TSet<UEdGraphNode*>& PastedNodes)
{
	TMap<FNiagaraVariableBase, const UNiagaraNodeInput*> ExistingInputs;
	int32 HighestSortOrder = INDEX_NONE;
	for (UEdGraphNode* Node : Graph.Nodes)
	{
		if (!PastedNodes.Contains(Node) && IsParameterInput(Node))
		{
			const UNiagaraNodeInput* InputNode = CastChecked<UNiagaraNodeInput>(Node);
			ExistingInputs.Add(InputNode->Input, InputNode);
			HighestSortOrder = FMath::Max(HighestSortOrder, InputNode->CallSortPriority);
		}
	}

	TMap<FNiagaraVariableBase, int32> NewSortOrders;
	for (UEdGraphNode* Node : PastedNodes)
	{
		if (!IsParameterInput(Node))
		{
			continue;
		}
		UNiagaraNodeInput* PastedInput = CastChecked<UNiagaraNodeInput>(Node);
		if (const UNiagaraNodeInput* const* MatchingInput = ExistingInputs.Find(PastedInput->Input))
		{
			PastedInput->CallSortPriority = (*MatchingInput)->CallSortPriority;
			PastedInput->ExposureOptions = (*MatchingInput)->ExposureOptions;
			if ((*MatchingInput)->Input.IsDataAllocated())
			{
				PastedInput->Input.SetData((*MatchingInput)->Input.GetData());
			}
			else
			{
				PastedInput->Input.ClearData();
			}
			continue;
		}
		const int32* SortOrder = NewSortOrders.Find(PastedInput->Input);
		PastedInput->CallSortPriority = SortOrder ? *SortOrder : NewSortOrders.Add(PastedInput->Input, ++HighestSortOrder);
	}
}

static UEdGraphPin* FindOutputNodeInputPin(const UNiagaraNodeOutput& OutputNode, FName PinName)
{
	for (UEdGraphPin* Pin : OutputNode.Pins)
	{
		if (Pin->Direction == EGPD_Input && Pin->PinName == PinName)
		{
			return Pin;
		}
	}
	return nullptr;
}

static bool CallsGraph(const UNiagaraGraph& Graph, const UNiagaraGraph& TargetGraph, TSet<const UNiagaraGraph*>& VisitedGraphs)
{
	bool bAlreadyVisited = false;
	VisitedGraphs.Add(&Graph, &bAlreadyVisited);
	if (bAlreadyVisited)
	{
		return false;
	}

	TArray<UNiagaraNodeFunctionCall*> FunctionCalls;
	Graph.GetNodesOfClass(FunctionCalls);
	for (const UNiagaraNodeFunctionCall* FunctionCall : FunctionCalls)
	{
		const UNiagaraGraph* CalledGraph = FunctionCall->GetCalledGraph();
		if (CalledGraph == &TargetGraph || (CalledGraph && CallsGraph(*CalledGraph, TargetGraph, VisitedGraphs)))
		{
			return true;
		}
	}
	return false;
}

static bool RefreshNodesReferencing(const UNiagaraGraph& Graph, const UNiagaraScript& Script)
{
	bool bRefreshed = false;
	TArray<UNiagaraNode*> Nodes;
	Graph.GetNodesOfClass(Nodes);
	for (UNiagaraNode* Node : Nodes)
	{
		if (Node->GetReferencedAsset() == &Script)
		{
			Node->RefreshFromExternalChanges();
			Node->MarkNodeRequiresSynchronization(SynchronizationReason, true);
			bRefreshed = true;
		}
	}
	return bRefreshed;
}

static TArray<UNiagaraScript*> ApplyToReferencingNodes(UNiagaraScript& Script, UObject& TopLevelAsset)
{
	TArray<UNiagaraScript*> ScriptsWithRefreshedNodes;
	TSet<const UNiagaraGraph*> VisitedGraphs;
	TSet<const UNiagaraGraph*> RefreshedGraphs;
	for (TObjectIterator<UNiagaraScript> It; It; ++It)
	{
		if (*It == &Script || !IsValid(*It))
		{
			continue;
		}
		const UNiagaraGraph* Graph = GetScriptGraph(**It);
		if (!Graph)
		{
			continue;
		}
		bool bAlreadyVisited = false;
		VisitedGraphs.Add(Graph, &bAlreadyVisited);
		if (!bAlreadyVisited && RefreshNodesReferencing(*Graph, Script))
		{
			RefreshedGraphs.Add(Graph);
		}
		if (RefreshedGraphs.Contains(Graph))
		{
			ScriptsWithRefreshedNodes.Add(*It);
		}
	}

	if (UNiagaraEmitter* Emitter = Cast<UNiagaraEmitter>(&TopLevelAsset))
	{
		Emitter->NotifyScratchPadScriptsChanged();
	}
	FNiagaraEditorModule::Get().ScriptApplied(&Script);
	return ScriptsWithRefreshedNodes;
}

static void ReportCompileError(const UNiagaraScript& Script, FAgentGraphImportResult& Result)
{
	if (Script.GetLastCompileStatus() != ENiagaraScriptCompileStatus::NCS_Error)
	{
		return;
	}
	TArray<FString> Messages;
	for (const FNiagaraCompileEvent& Event : Script.GetVMExecutableData().LastCompileEvents)
	{
		if (Event.Severity == FNiagaraCompileEventSeverity::Error)
		{
			Messages.Add(Event.Message);
		}
	}
	AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::CompileError, FString::Printf(CompileErrorFormat, *Script.GetPathName(), *FString::Join(Messages, CompileMessageSeparator)));
}

static void CompileStandaloneScript(UNiagaraScript& Script, FAgentGraphImportResult& Result)
{
	const FVersionedNiagaraScriptData* ScriptData = Script.GetLatestScriptData();
	check(ScriptData);
	Script.RequestCompile(ScriptData->Version.VersionGuid);
	ReportCompileError(Script, Result);
}

static void CompileSystem(UNiagaraSystem& System, FAgentGraphImportResult& Result)
{
	System.RequestCompile(false);
	System.WaitForCompilationComplete(false, false);

	ReportCompileError(*System.GetSystemSpawnScript(), Result);
	ReportCompileError(*System.GetSystemUpdateScript(), Result);
	for (const FNiagaraEmitterHandle& Handle : System.GetEmitterHandles())
	{
		const FVersionedNiagaraEmitterData* EmitterData = Handle.GetEmitterData();
		if (!EmitterData)
		{
			continue;
		}
		TArray<UNiagaraScript*> EmitterScripts;
		EmitterData->GetScripts(EmitterScripts);
		for (const UNiagaraScript* EmitterScript : EmitterScripts)
		{
			ReportCompileError(*EmitterScript, Result);
		}
	}
}

static TArray<UNiagaraScript*> CollectAffectedScripts(const UNiagaraScript& Script, const TArray<UNiagaraScript*>& ScriptsWithRefreshedNodes)
{
	const UNiagaraGraph* TargetGraph = GetScriptGraph(Script);
	check(TargetGraph);

	TArray<UNiagaraScript*> AffectedScripts(ScriptsWithRefreshedNodes);
	for (TObjectIterator<UNiagaraScript> It; It; ++It)
	{
		if (*It == &Script || !IsValid(*It) || AffectedScripts.Contains(*It))
		{
			continue;
		}
		const UNiagaraGraph* Graph = GetScriptGraph(**It);
		TSet<const UNiagaraGraph*> VisitedGraphs;
		if (Graph && CallsGraph(*Graph, *TargetGraph, VisitedGraphs))
		{
			AffectedScripts.Add(*It);
		}
	}
	return AffectedScripts;
}

static void CompileAffectedScripts(const TArray<UNiagaraScript*>& AffectedScripts, FAgentGraphImportResult& Result)
{
	TArray<FVersionedNiagaraEmitter> AffectedEmitters;
	for (UNiagaraScript* AffectedScript : AffectedScripts)
	{
		if (AffectedScript->IsParticleScript() || AffectedScript->IsEmitterSpawnScript() || AffectedScript->IsEmitterUpdateScript())
		{
			const FVersionedNiagaraEmitter OuterEmitter = AffectedScript->GetOuterEmitter();
			if (OuterEmitter.Emitter)
			{
				AffectedEmitters.AddUnique(OuterEmitter);
			}
		}
		else if (AffectedScript->IsSystemSpawnScript() || AffectedScript->IsSystemUpdateScript())
		{
			if (const UNiagaraSystem* System = AffectedScript->GetTypedOuter<UNiagaraSystem>())
			{
				for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
				{
					AffectedEmitters.AddUnique(Handle.GetInstance());
				}
			}
		}
		else
		{
			CompileStandaloneScript(*AffectedScript, Result);
		}
	}

	TArray<UNiagaraSystem*> SystemsToCompile;
	for (TObjectIterator<UNiagaraSystem> It; It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		UNiagaraSystem* System = *It;
		if (AffectedEmitters.ContainsByPredicate([System](const FVersionedNiagaraEmitter& Emitter) { return System->ReferencesInstanceEmitter(Emitter); }))
		{
			SystemsToCompile.Add(System);
		}
	}
	for (UNiagaraSystem* System : SystemsToCompile)
	{
		CompileSystem(*System, Result);
	}
}

}

FAgentGraphImportResult FAgentNiagaraGraphImporter::Import(UNiagaraScript& Script, const FString& Text, bool bReplace, bool bSave, FAgentGraphImportResult& Result)
{
	using namespace AgentNiagaraGraphImporterLocal;

	UNiagaraNodeOutput* OutputNode = FindSingleOutputNode(Script, Result);
	if (!OutputNode)
	{
		return Finish(Result);
	}

	UObject* TopLevelAsset = Script.GetOutermostObject();
	check(TopLevelAsset);
	if (AgentGraphImportCommon::RejectIfEditorOpen(*TopLevelAsset, Result))
	{
		return Finish(Result);
	}

	TStrongObjectPtr<UNiagaraClipboardContent> ClipboardContent;
	FString ExportedNodeText;
	if (!DecodeExportedNodes(Text, ClipboardContent, ExportedNodeText))
	{
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::NotNiagaraClipboard, FString::Printf(NotNiagaraClipboardFormat, *Result.Asset));
		return Finish(Result);
	}

	FString NodeText;
	TArray<AgentGraphImportCommon::FEndNodePinLinks> OutputPins;
	const bool bHasOutputBlock = AgentGraphImportCommon::ExtractEndNodeBlocks(ExportedNodeText, *UNiagaraNodeOutput::StaticClass(), NodeText, OutputPins, Result);

	if (!CheckInCopy(Script, NodeText, bReplace, Result))
	{
		return Finish(Result);
	}

	UNiagaraGraph* Graph = GetScriptGraph(Script);
	check(Graph);
	const TArray<TObjectPtr<UEdGraphNode>> PreviousNodes(Graph->Nodes);

	TSet<UEdGraphNode*> PastedNodes;
	FEdGraphUtilities::ImportNodesFromText(Graph, NodeText, PastedNodes);
	if (PastedNodes.IsEmpty())
	{
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::EmptyImport, FString::Printf(EmptyImportFormat, NodeText.Len(), *Result.Asset));
		return Finish(Result);
	}

	if (bReplace)
	{
		for (UEdGraphNode* PreviousNode : PreviousNodes)
		{
			if (PreviousNode != OutputNode)
			{
				PreviousNode->DestroyNode();
			}
		}
	}

	MarkPastedNodes(*Graph, PastedNodes, Result);
	AddClipboardScriptVariables(*Graph, *ClipboardContent, Result);
	FixUpPastedParameterInputs(*Graph, PastedNodes);

	if (bHasOutputBlock)
	{
		AgentGraphImportCommon::ConnectEndNodePins(PastedNodes, OutputPins, [OutputNode](FName PinName)
		{
			return FindOutputNodeInputPin(*OutputNode, PinName);
		}, Result);
	}
	else
	{
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::NoRoot, FString());
	}

	OutputNode->MarkNodeRequiresSynchronization(SynchronizationReason, true);
	NotifyGraphChanged(*Graph);

	const TArray<UNiagaraScript*> ScriptsWithRefreshedNodes = ApplyToReferencingNodes(Script, *TopLevelAsset);

	CompileStandaloneScript(Script, Result);
	CompileAffectedScripts(CollectAffectedScripts(Script, ScriptsWithRefreshedNodes), Result);

	TopLevelAsset->MarkPackageDirty();
	AgentGraphImportCommon::SaveIfRequested(*TopLevelAsset, bSave, Result);

	return Finish(Result);
}

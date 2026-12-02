// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentGraphImporter.h"
#include "AgentGraphImportResult.h"
#include "CQTest.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "HAL/FileManager.h"
#include "Misc/Guid.h"
#include "Misc/PackageName.h"
#include "NiagaraCommon.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeInput.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraScript.h"
#include "NiagaraScriptVariable.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "NiagaraVariableMetaData.h"
#include "Tests/Support/AgentGraphImportT3D.h"
#include "Tests/Support/AgentNiagaraGraphImportFixture.h"
#include "Tests/Support/AgentNiagaraGraphImportT3D.h"
#include "Tests/Support/AgentReadOnlyPackageFile.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

namespace AgentNiagaraGraphImporterTests
{

using AgentGraphImportT3D::HasDiagnostic;
using AgentNiagaraGraphImportT3D::FPinSpec;

static constexpr TCHAR FunctionCallNodeName[] = TEXT("NiagaraNodeFunctionCall_0");
static constexpr TCHAR FunctionCallNodeGuid[] = TEXT("B6000000000000000000000000000001");
static constexpr TCHAR FunctionCallInputPin[] = TEXT("A6000000000000000000000000000001");
static constexpr TCHAR FunctionCallOutputPin[] = TEXT("A6000000000000000000000000000002");
static constexpr TCHAR FunctionDisplayName[] = TEXT("AgentFunction");
static constexpr TCHAR PropagatedSwitchName[] = TEXT("AgentSwitch");
static constexpr TCHAR NewParameterInputName[] = TEXT("AgentNewInput");
static constexpr TCHAR ParameterInputNodeName[] = TEXT("NiagaraNodeInput_0");
static constexpr TCHAR ParameterInputNodeGuid[] = TEXT("B6000000000000000000000000000002");
static constexpr TCHAR ParameterInputOutputPin[] = TEXT("A6000000000000000000000000000003");
static constexpr TCHAR CustomHlslNodeName[] = TEXT("NiagaraNodeCustomHlsl_0");
static constexpr TCHAR CustomHlslNodeGuid[] = TEXT("B6000000000000000000000000000003");
static constexpr TCHAR CustomHlslInputPin[] = TEXT("A6000000000000000000000000000004");
static constexpr TCHAR CustomHlslOutputPin[] = TEXT("A6000000000000000000000000000005");
static constexpr TCHAR FunctionOutputBlockPin[] = TEXT("A6000000000000000000000000000006");
static constexpr TCHAR CustomHlslInputName[] = TEXT("In");
static constexpr TCHAR CustomHlslOutputName[] = TEXT("Out");
static constexpr TCHAR BrokenHlsl[] = TEXT("Out = In +;");
static constexpr TCHAR MissingOutputPinName[] = TEXT("No Such Output");
static constexpr TCHAR ScriptVariableDescription[] = TEXT("Value read by the imported module");
static constexpr int32 SortPriorityOffset = 5;
static constexpr TCHAR SavedPackageRoot[] = TEXT("/Temp/AgentNiagaraGraphImportTests/");
static constexpr TCHAR SavedScriptName[] = TEXT("SavedScript");

static UNiagaraNodeInput* FindCreatedInput(const UNiagaraScript& Script, const FAgentGraphImportResult& Result)
{
	for (const FString& NodeName : Result.CreatedNodes)
	{
		if (UNiagaraNodeInput* Input = Cast<UNiagaraNodeInput>(AgentNiagaraGraphImportFixture::FindNodeNamed(Script, NodeName)))
		{
			return Input;
		}
	}
	return nullptr;
}

static FString FunctionCallText(const UNiagaraScript& Function, TConstArrayView<FNiagaraVariable> PropagatedSwitches = {})
{
	using namespace AgentNiagaraGraphImportT3D;
	const FNiagaraVariable& FunctionInput = AgentNiagaraGraphImportFixture::FindParameterInput(Function)->Input;
	const FNiagaraVariable& FunctionOutput = AgentNiagaraGraphImportFixture::GetOutputNode(Function)->GetOutputs()[0];
	return Wrap(FunctionCallNode(FunctionCallNodeName, FunctionCallNodeGuid, Function, FunctionDisplayName, PropagatedSwitches, {
		{ .PinId = FunctionCallInputPin, .PinName = FunctionInput.GetName().ToString(), .Direction = EGPD_Input, .Type = FunctionInput.GetType(), .DefaultValue = AgentNiagaraGraphImportFixture::FloatDefaultValue },
		{ .PinId = FunctionCallOutputPin, .PinName = FunctionOutput.GetName().ToString(), .Direction = EGPD_Output, .Type = FunctionOutput.GetType() } }));
}

static FString ParameterInputText(const FNiagaraVariable& Input, int32 CallSortPriority)
{
	using namespace AgentNiagaraGraphImportT3D;
	return Wrap(InputNode(ParameterInputNodeName, ParameterInputNodeGuid, Input, CallSortPriority,
		{ .PinId = ParameterInputOutputPin, .PinName = AgentNiagaraGraphImportFixture::InputPinName, .Direction = EGPD_Output, .Type = Input.GetType() }));
}

static FString BrokenHlslFunctionText(const UNiagaraScript& Function)
{
	using namespace AgentNiagaraGraphImportT3D;
	const UNiagaraNodeInput* FunctionInput = AgentNiagaraGraphImportFixture::FindParameterInput(Function);
	const FNiagaraTypeDefinition& FloatType = FNiagaraTypeDefinition::GetFloatDef();

	FNiagaraFunctionSignature Signature;
	Signature.Name = CustomHlslNodeName;
	Signature.Inputs.Add(FNiagaraVariable(FloatType, CustomHlslInputName));
	Signature.Outputs.Add(FNiagaraVariable(FloatType, CustomHlslOutputName));

	const FString NodeText = InputNode(ParameterInputNodeName, ParameterInputNodeGuid, FunctionInput->Input, FunctionInput->CallSortPriority,
			{ .PinId = ParameterInputOutputPin, .PinName = AgentNiagaraGraphImportFixture::InputPinName, .Direction = EGPD_Output, .Type = FloatType, .Links = { { CustomHlslNodeName, CustomHlslInputPin } } })
		+ CustomHlslNode(CustomHlslNodeName, CustomHlslNodeGuid, BrokenHlsl, Signature, {
			{ .PinId = CustomHlslInputPin, .PinName = CustomHlslInputName, .Direction = EGPD_Input, .Type = FloatType, .Links = { { ParameterInputNodeName, ParameterInputOutputPin } } },
			{ .PinId = CustomHlslOutputPin, .PinName = CustomHlslOutputName, .Direction = EGPD_Output, .Type = FloatType, .Links = { { AgentNiagaraGraphImportFixture::OutputNodeName, FunctionOutputBlockPin } } } })
		+ OutputBlock(AgentNiagaraGraphImportFixture::OutputNodeName, AgentNiagaraGraphImportFixture::OutputNodeGuid, {
			{ .PinId = FunctionOutputBlockPin, .PinName = AgentNiagaraGraphImportFixture::FirstOutputPinName(Function).ToString(), .Direction = EGPD_Input, .Type = FloatType, .Links = { { CustomHlslNodeName, CustomHlslOutputPin } } } });
	return Wrap(NodeText);
}

static FString ModuleCallingFunctionText(const UNiagaraScript& Module, const UNiagaraScript& Function)
{
	using namespace AgentNiagaraGraphImportT3D;
	using namespace AgentNiagaraGraphImportFixture;
	const FNiagaraTypeDefinition& MapType = FNiagaraTypeDefinition::GetParameterMapDef();
	const FNiagaraTypeDefinition& FloatType = FNiagaraTypeDefinition::GetFloatDef();
	const UNiagaraNodeInput* ModuleInput = FindParameterInput(Module);
	const FNiagaraVariable& FunctionInput = FindParameterInput(Function)->Input;
	const FNiagaraVariable& FunctionOutput = GetOutputNode(Function)->GetOutputs()[0];

	const FString NodeText = InputNode(InputNodeName, InputNodeGuid, ModuleInput->Input, ModuleInput->CallSortPriority,
			{ .PinId = InputOutputPin, .PinName = InputPinName, .Direction = EGPD_Output, .Type = MapType, .Links = { { MapSetNodeName, MapSetSourcePin } } })
		+ FunctionCallNode(FunctionCallNodeName, FunctionCallNodeGuid, Function, FunctionDisplayName, {}, {
			{ .PinId = FunctionCallInputPin, .PinName = FunctionInput.GetName().ToString(), .Direction = EGPD_Input, .Type = FloatType, .DefaultValue = FloatDefaultValue },
			{ .PinId = FunctionCallOutputPin, .PinName = FunctionOutput.GetName().ToString(), .Direction = EGPD_Output, .Type = FloatType, .Links = { { MapSetNodeName, MapSetValuePin } } } })
		+ MapSetNode(MapSetNodeName, MapSetNodeGuid, {
			{ .PinId = MapSetSourcePin, .PinName = SourcePinName, .Direction = EGPD_Input, .Type = MapType, .Links = { { InputNodeName, InputOutputPin } } },
			{ .PinId = MapSetDestPin, .PinName = DestPinName, .Direction = EGPD_Output, .Type = MapType, .Links = { { OutputNodeName, OutputInputPin } } },
			{ .PinId = MapSetValuePin, .PinName = ParticleValueName, .Direction = EGPD_Input, .Type = FloatType, .Links = { { FunctionCallNodeName, FunctionCallOutputPin } }, .SubCategory = ParameterPinSubCategory } })
		+ OutputBlock(OutputNodeName, OutputNodeGuid, {
			{ .PinId = OutputInputPin, .PinName = FirstOutputPinName(Module).ToString(), .Direction = EGPD_Input, .Type = MapType, .Links = { { MapSetNodeName, MapSetDestPin } } } });
	return Wrap(NodeText);
}

static bool HasCompileErrorNaming(const FAgentGraphImportResult& Result, const FString& ScriptPath)
{
	return Result.Diagnostics.ContainsByPredicate([&ScriptPath](const FAgentGraphImportDiagnostic& Diagnostic)
	{
		return Diagnostic.Kind == EAgentGraphImportDiagnosticKind::CompileError && Diagnostic.Detail.Contains(ScriptPath);
	});
}

TEST_CLASS(AgentNiagaraGraphImporter, "AgentEditorTools.Unit.GraphImport")
{
	TStrongObjectPtr<UNiagaraScript> Module;
	TStrongObjectPtr<UNiagaraScript> Function;
	TStrongObjectPtr<UNiagaraSystem> System;
	TArray<TStrongObjectPtr<UNiagaraScript>> SavedScripts;
	TArray<FString> SavedFilenames;

	BEFORE_EACH()
	{
		using namespace AgentNiagaraGraphImportFixture;
		Module.Reset(DuplicateEngineObject<UNiagaraScript>(DefaultModulePath, GetTransientPackage()));
		Function.Reset(DuplicateEngineObject<UNiagaraScript>(DefaultFunctionPath, GetTransientPackage()));
		ASSERT_THAT(IsNotNull(Module.Get()));
		ASSERT_THAT(IsNotNull(Function.Get()));
	}

	AFTER_EACH()
	{
		AgentNiagaraGraphImportFixture::Discard(Module.Get());
		AgentNiagaraGraphImportFixture::Discard(Function.Get());
		AgentNiagaraGraphImportFixture::Discard(System.Get());
		Module.Reset();
		Function.Reset();
		System.Reset();
		DiscardSavedScripts();
	}

	UNiagaraSystem* MakeSystem()
	{
		System.Reset(AgentNiagaraGraphImportFixture::DuplicateEngineObject<UNiagaraSystem>(AgentNiagaraGraphImportFixture::TemplateSystemPath, GetTransientPackage()));
		return System.Get();
	}

	TEST_METHOD(ModuleValueChainConnectsToOutputNode)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), ModuleValueText(*Module), false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(AreEqual(3, Result.CreatedNodes.Num()));
		ASSERT_THAT(IsFalse(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::NoRoot)));
		ASSERT_THAT(IsFalse(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnmatchedRootPin)));

		const UEdGraphPin* OutputPin = GetOutputNode(*Module)->Pins[0];
		ASSERT_THAT(AreEqual(1, OutputPin->LinkedTo.Num()));
		const UEdGraphPin* LinkedPin = OutputPin->LinkedTo[0];
		ASSERT_THAT(IsTrue(LinkedPin->PinName == FName(DestPinName)));
		ASSERT_THAT(IsTrue(Result.CreatedNodes.Contains(LinkedPin->GetOwningNode()->GetName())));
	}

	TEST_METHOD(ReplaceRemovesExistingNodesAndKeepsOutputNode)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraNodeOutput* OutputNode = GetOutputNode(*Module);
		TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);
		PreviousNodes.Remove(OutputNode);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), ModuleValueText(*Module), true, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(GetOutputNode(*Module) == OutputNode));
		const TSet<UEdGraphNode*> CurrentNodes = NodesOf(*Module);
		ASSERT_THAT(AreEqual(Result.CreatedNodes.Num() + 1, CurrentNodes.Num()));
		ASSERT_THAT(IsTrue(CurrentNodes.Intersect(PreviousNodes).IsEmpty()));
	}

	TEST_METHOD(AppendKeepsExistingNodes)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), ModuleValueText(*Module), false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		const TSet<UEdGraphNode*> CurrentNodes = NodesOf(*Module);
		ASSERT_THAT(IsTrue(PreviousNodes.Difference(CurrentNodes).IsEmpty()));
		ASSERT_THAT(AreEqual(PreviousNodes.Num() + Result.CreatedNodes.Num(), CurrentNodes.Num()));
	}

	TEST_METHOD(BareNodeTextIsNotNiagaraClipboard)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), ModuleValueNodeText(*Module, true, FirstOutputPinName(*Module)), false, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::NotNiagaraClipboard)));
		ASSERT_THAT(IsTrue(HoldsExactly(*Module, PreviousNodes)));
	}

	TEST_METHOD(AppendedFunctionCallNamedLikeExistingIsNameConflict)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const FString Text = FunctionCallText(*Function);
		const FAgentGraphImportResult FirstResult = FAgentGraphImporter::Import(Module.Get(), Text, false, false);
		ASSERT_THAT(IsTrue(FirstResult.bSucceeded));
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);
		const FGuid PreviousChangeId = GetGraph(*Module)->GetChangeID();

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), Text, false, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::NameConflict)));
		ASSERT_THAT(IsTrue(HoldsExactly(*Module, PreviousNodes)));
		ASSERT_THAT(IsTrue(PreviousChangeId == GetGraph(*Module)->GetChangeID()));
	}

	TEST_METHOD(EmitterUsageScriptIsUnsupported)
	{
		using namespace AgentNiagaraGraphImportFixture;
		Module->SetUsage(ENiagaraScriptUsage::EmitterSpawnScript);
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), ModuleValueText(*Module), false, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnsupportedAsset)));
		ASSERT_THAT(IsTrue(HoldsExactly(*Module, PreviousNodes)));
	}

	TEST_METHOD(GraphWithTwoOutputNodesIsUnsupported)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const FString Text = ModuleValueText(*Module);
		FGraphNodeCreator<UNiagaraNodeOutput> OutputCreator(*GetGraph(*Module));
		OutputCreator.CreateNode(false);
		OutputCreator.Finalize();
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), Text, false, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnsupportedAsset)));
		ASSERT_THAT(IsTrue(HoldsExactly(*Module, PreviousNodes)));
	}

	TEST_METHOD(ParameterInputWithSameNameAndOtherTypeIsNameConflict)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const UNiagaraNodeInput* ExistingInput = FindParameterInput(*Function);
		ASSERT_THAT(IsNotNull(ExistingInput));
		const FNiagaraVariable OtherTypeInput(FNiagaraTypeDefinition::GetIntDef(), ExistingInput->Input.GetName());
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Function);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Function.Get(), ParameterInputText(OtherTypeInput, ExistingInput->CallSortPriority), false, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::NameConflict)));
		ASSERT_THAT(IsTrue(HoldsExactly(*Function, PreviousNodes)));
	}

	TEST_METHOD(ParameterInputWithSameNameAndTypeKeepsItsSortOrder)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const UNiagaraNodeInput* ExistingInput = FindParameterInput(*Function);
		ASSERT_THAT(IsNotNull(ExistingInput));
		const int32 TextSortPriority = ExistingInput->CallSortPriority + SortPriorityOffset;

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Function.Get(), ParameterInputText(ExistingInput->Input, TextSortPriority), false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		const UNiagaraNodeInput* CreatedInput = FindCreatedInput(*Function, Result);
		ASSERT_THAT(IsNotNull(CreatedInput));
		ASSERT_THAT(AreEqual(TextSortPriority, CreatedInput->CallSortPriority));
	}

	TEST_METHOD(ParameterInputWithNewNameTakesNextSortOrder)
	{
		using namespace AgentNiagaraGraphImportFixture;
		int32 HighestExistingSortPriority = INDEX_NONE;
		TArray<UNiagaraNodeInput*> ExistingInputs;
		GetGraph(*Function)->GetNodesOfClass(ExistingInputs);
		for (const UNiagaraNodeInput* ExistingInput : ExistingInputs)
		{
			if (ExistingInput->Usage == ENiagaraInputNodeUsage::Parameter)
			{
				HighestExistingSortPriority = FMath::Max(HighestExistingSortPriority, ExistingInput->CallSortPriority);
			}
		}
		const FNiagaraVariable NewInput(FNiagaraTypeDefinition::GetFloatDef(), NewParameterInputName);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Function.Get(), ParameterInputText(NewInput, HighestExistingSortPriority + SortPriorityOffset), false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		const UNiagaraNodeInput* CreatedInput = FindCreatedInput(*Function, Result);
		ASSERT_THAT(IsNotNull(CreatedInput));
		ASSERT_THAT(AreEqual(HighestExistingSortPriority + 1, CreatedInput->CallSortPriority));
	}

	TEST_METHOD(FunctionCallWithPropagatedStaticSwitchIsRejected)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const FNiagaraVariable Switch(FNiagaraTypeDefinition::GetBoolDef(), PropagatedSwitchName);
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*Module);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), FunctionCallText(*Function, { Switch }), false, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::PropagatedStaticSwitch)));
		ASSERT_THAT(IsTrue(HoldsExactly(*Module, PreviousNodes)));
	}

	TEST_METHOD(MissingOutputBlockWarnsNoRoot)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const FString Text = AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(*Module, false, FirstOutputPinName(*Module)));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), Text, false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::NoRoot)));
	}

	TEST_METHOD(OutputPinMissingFromTargetIsUnmatchedRootPin)
	{
		using namespace AgentNiagaraGraphImportFixture;
		const FString Text = AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(*Module, true, MissingOutputPinName));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), Text, false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnmatchedRootPin)));
	}

	TEST_METHOD(ClipboardScriptVariableIsAddedWithItsMetadata)
	{
		using namespace AgentNiagaraGraphImportFixture;
		TStrongObjectPtr<UNiagaraScriptVariable> ScriptVariable(NewObject<UNiagaraScriptVariable>(GetTransientPackage()));
		FNiagaraVariableMetaData Metadata;
		Metadata.Description = FText::FromString(ScriptVariableDescription);
		ScriptVariable->Init(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), ModuleValueName), Metadata);
		ScriptVariable->SetChangeId(FGuid::NewGuid());
		const UNiagaraScriptVariable* ScriptVariables[] = { ScriptVariable.Get() };

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(),
			AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(*Module, true, FirstOutputPinName(*Module)), ScriptVariables), false, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		const UNiagaraScriptVariable* Imported = GetGraph(*Module)->GetScriptVariable(FName(ModuleValueName));
		ASSERT_THAT(IsNotNull(Imported));
		ASSERT_THAT(AreEqual(FString(ScriptVariableDescription), Imported->Metadata.Description.ToString()));
	}

	TEST_METHOD(ExistingScriptVariableWithOtherChangeIdIsKept)
	{
		using namespace AgentNiagaraGraphImportFixture;
		TStrongObjectPtr<UNiagaraScriptVariable> ScriptVariable(NewObject<UNiagaraScriptVariable>(GetTransientPackage()));
		ScriptVariable->Init(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), ModuleValueName), FNiagaraVariableMetaData());
		ScriptVariable->SetChangeId(FGuid::NewGuid());
		const UNiagaraScriptVariable* ScriptVariables[] = { ScriptVariable.Get() };
		const FAgentGraphImportResult FirstResult = FAgentGraphImporter::Import(Module.Get(),
			AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(*Module, true, FirstOutputPinName(*Module)), ScriptVariables), true, false);
		ASSERT_THAT(IsTrue(FirstResult.bSucceeded));

		ScriptVariable->SetChangeId(FGuid::NewGuid());
		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(),
			AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(*Module, true, FirstOutputPinName(*Module)), ScriptVariables), true, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::ScriptVariableKept)));
	}

	TEST_METHOD(SystemScratchPadImportExposesStackInputAndCompiles)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraSystem* TemplateSystem = MakeSystem();
		ASSERT_THAT(IsNotNull(TemplateSystem));
		UNiagaraScript* ScratchModule = AddScratchModule(*TemplateSystem);
		ASSERT_THAT(IsNotNull(ScratchModule));
		const UNiagaraNodeFunctionCall* FunctionCall = AddModuleToParticleUpdate(*TemplateSystem, *ScratchModule);
		ASSERT_THAT(IsNotNull(FunctionCall));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(ScratchModule, ModuleValueText(*ScratchModule), true, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(StackHasInput(*TemplateSystem, *FunctionCall, ModuleValueName)));
		ASSERT_THAT(IsFalse(HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::CompileError)));
	}

	TEST_METHOD(ScriptAssetImportRefreshesAndRecompilesSystemUsingIt)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraSystem* TemplateSystem = MakeSystem();
		ASSERT_THAT(IsNotNull(TemplateSystem));
		const UNiagaraNodeFunctionCall* FunctionCall = AddModuleToParticleUpdate(*TemplateSystem, *Module);
		ASSERT_THAT(IsNotNull(FunctionCall));
		const UNiagaraScript* UpdateScript = ParticleUpdateScript(*TemplateSystem);
		ASSERT_THAT(IsNotNull(UpdateScript));
		ASSERT_THAT(IsFalse(UpdateScript->AreScriptAndSourceSynchronized()));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Module.Get(), ModuleValueText(*Module), true, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(StackHasInput(*TemplateSystem, *FunctionCall, ModuleValueName)));
		ASSERT_THAT(IsTrue(UpdateScript->AreScriptAndSourceSynchronized()));
	}

	TEST_METHOD(BrokenFunctionMarksCallingModuleCompileError)
	{
		const FAgentGraphImportResult ModuleResult = FAgentGraphImporter::Import(Module.Get(), ModuleCallingFunctionText(*Module, *Function), true, false);
		ASSERT_THAT(IsTrue(ModuleResult.bSucceeded));
		ASSERT_THAT(IsFalse(HasDiagnostic(ModuleResult, EAgentGraphImportDiagnosticKind::CompileError)));
		ASSERT_THAT(IsFalse(Module->GetLastCompileStatus() == ENiagaraScriptCompileStatus::NCS_Error));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Function.Get(), BrokenHlslFunctionText(*Function), true, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(Module->GetLastCompileStatus() == ENiagaraScriptCompileStatus::NCS_Error));
		ASSERT_THAT(IsTrue(HasCompileErrorNaming(Result, Module->GetPathName())));
	}

	TEST_METHOD(BrokenCustomHlslWarnsCompileError)
	{
		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Function.Get(), BrokenHlslFunctionText(*Function), true, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasCompileErrorNaming(Result, Function->GetPathName())));
	}

	UNiagaraScript* CreateSavedScript(const TCHAR* SourcePath)
	{
		const FString PackageName = SavedPackageRoot + FGuid::NewGuid().ToString();
		SavedFilenames.Add(FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension()));
		UNiagaraScript* Script = AgentNiagaraGraphImportFixture::DuplicateEngineObject<UNiagaraScript>(SourcePath, CreatePackage(*PackageName), SavedScriptName);
		if (Script)
		{
			Script->SetFlags(RF_Public | RF_Standalone);
			SavedScripts.Emplace(Script);
		}
		return Script;
	}

	void DiscardSavedScripts()
	{
		for (const TStrongObjectPtr<UNiagaraScript>& Script : SavedScripts)
		{
			UPackage* Package = Script->GetPackage();
			AgentNiagaraGraphImportFixture::Discard(Script.Get());
			ResetLoaders(Package);
		}
		SavedScripts.Reset();
		for (const FString& Filename : SavedFilenames)
		{
			IFileManager::Get().Delete(*Filename);
		}
		SavedFilenames.Reset();
	}

	static bool ImportedCleanlyAndSaved(const FAgentGraphImportResult& Result)
	{
		return Result.bSucceeded && Result.Diagnostics.IsEmpty() && Result.bSaved && !Result.CreatedNodes.IsEmpty();
	}

	TEST_METHOD(SameReplaceInputTwiceIsUnchangedAndKeepsNodes)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* Saved = CreateSavedScript(DefaultModulePath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = ModuleValueText(*Saved);
		ASSERT_THAT(IsTrue(ImportedCleanlyAndSaved(FAgentGraphImporter::Import(Saved, Text, true, true))));
		const TSet<UEdGraphNode*> Nodes = NodesOf(*Saved);

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, Text, true, true);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(Result.bUnchanged));
		ASSERT_THAT(IsTrue(Result.CreatedNodes.IsEmpty()));
		ASSERT_THAT(IsFalse(Result.bSaved));
		ASSERT_THAT(IsTrue(HoldsExactly(*Saved, Nodes)));
	}

	TEST_METHOD(ChangedReplaceInputImports)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* Saved = CreateSavedScript(DefaultModulePath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = ModuleValueText(*Saved);
		const FString ChangedText = AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(*Saved, false, FirstOutputPinName(*Saved)));
		ASSERT_THAT(IsTrue(ImportedCleanlyAndSaved(FAgentGraphImporter::Import(Saved, Text, true, true))));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, ChangedText, true, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.CreatedNodes.IsEmpty()));
		ASSERT_THAT(IsTrue(Result.bSaved));
	}

	TEST_METHOD(ForceImportsSameReplaceInput)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* Saved = CreateSavedScript(DefaultModulePath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = ModuleValueText(*Saved);
		ASSERT_THAT(IsTrue(ImportedCleanlyAndSaved(FAgentGraphImporter::Import(Saved, Text, true, true))));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, Text, true, true, true);

		ASSERT_THAT(IsTrue(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.CreatedNodes.IsEmpty()));
		ASSERT_THAT(IsTrue(Result.bSaved));
	}

	TEST_METHOD(ImportWithDiagnosticLeavesNoStamp)
	{
		UNiagaraScript* Saved = CreateSavedScript(AgentNiagaraGraphImportFixture::DefaultFunctionPath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = BrokenHlslFunctionText(*Saved);
		const FAgentGraphImportResult First = FAgentGraphImporter::Import(Saved, Text, true, true);
		ASSERT_THAT(IsTrue(First.bSaved));
		ASSERT_THAT(IsTrue(HasCompileErrorNaming(First, Saved->GetPathName())));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, Text, true, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.CreatedNodes.IsEmpty()));
	}

	TEST_METHOD(FailedSaveLeavesNoStamp)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* Saved = CreateSavedScript(DefaultModulePath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = ModuleValueText(*Saved);
		{
			const FAgentReadOnlyPackageFile ReadOnly(*TestRunner, *Saved->GetPackage());
			const FAgentGraphImportResult Failed = FAgentGraphImporter::Import(Saved, Text, true, true);
			ASSERT_THAT(IsFalse(Failed.bSaved));
			ASSERT_THAT(IsTrue(HasDiagnostic(Failed, EAgentGraphImportDiagnosticKind::SaveFailed)));
		}

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, Text, true, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.CreatedNodes.IsEmpty()));
		ASSERT_THAT(IsTrue(Result.bSaved));
	}

	TEST_METHOD(UnsavedImportIsImportedAgainWhenSaved)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* Saved = CreateSavedScript(DefaultModulePath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = ModuleValueText(*Saved);
		ASSERT_THAT(IsTrue(FAgentGraphImporter::Import(Saved, Text, true, false).bSucceeded));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, Text, true, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.CreatedNodes.IsEmpty()));
		ASSERT_THAT(IsTrue(Result.bSaved));
	}

	TEST_METHOD(AppendClearsStampOfReplace)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* Saved = CreateSavedScript(DefaultModulePath);
		ASSERT_THAT(IsNotNull(Saved));
		const FString Text = ModuleValueText(*Saved);
		ASSERT_THAT(IsTrue(ImportedCleanlyAndSaved(FAgentGraphImporter::Import(Saved, Text, true, true))));
		const FAgentGraphImportResult Appended = FAgentGraphImporter::Import(Saved, Text, false, true);
		ASSERT_THAT(IsFalse(Appended.bUnchanged));
		ASSERT_THAT(IsFalse(Appended.CreatedNodes.IsEmpty()));

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(Saved, Text, true, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.CreatedNodes.IsEmpty()));
	}
};

}

#endif

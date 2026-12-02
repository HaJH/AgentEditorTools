// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "NiagaraCommon.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeInput.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraParameterMapHistory.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Tests/Support/AgentNiagaraGraphImportT3D.h"
#include "UObject/FindObjectFlags.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectHash.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"

namespace AgentNiagaraGraphImportFixture
{

static constexpr TCHAR DefaultModulePath[] = TEXT("/Niagara/DefaultAssets/DefaultModule.DefaultModule");
static constexpr TCHAR DefaultFunctionPath[] = TEXT("/Niagara/DefaultAssets/DefaultFunction.DefaultFunction");
static constexpr TCHAR TemplateSystemPath[] = TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst.DirectionalBurst");
static constexpr TCHAR ScratchModuleName[] = TEXT("ScratchModule");
static constexpr TCHAR ModuleValueName[] = TEXT("Module.Value");
static constexpr TCHAR ParticleValueName[] = TEXT("Particles.AgentValue");
static constexpr TCHAR InputNodeName[] = TEXT("NiagaraNodeInput_0");
static constexpr TCHAR MapGetNodeName[] = TEXT("NiagaraNodeParameterMapGet_0");
static constexpr TCHAR MapSetNodeName[] = TEXT("NiagaraNodeParameterMapSet_0");
static constexpr TCHAR OutputNodeName[] = TEXT("NiagaraNodeOutput_0");
static constexpr TCHAR InputNodeGuid[] = TEXT("B5000000000000000000000000000001");
static constexpr TCHAR MapGetNodeGuid[] = TEXT("B5000000000000000000000000000002");
static constexpr TCHAR MapSetNodeGuid[] = TEXT("B5000000000000000000000000000003");
static constexpr TCHAR OutputNodeGuid[] = TEXT("B5000000000000000000000000000004");
static constexpr TCHAR InputOutputPin[] = TEXT("A5000000000000000000000000000001");
static constexpr TCHAR MapGetSourcePin[] = TEXT("A5000000000000000000000000000002");
static constexpr TCHAR MapGetValuePin[] = TEXT("A5000000000000000000000000000003");
static constexpr TCHAR MapGetDefaultPin[] = TEXT("A5000000000000000000000000000004");
static constexpr TCHAR MapSetSourcePin[] = TEXT("A5000000000000000000000000000005");
static constexpr TCHAR MapSetDestPin[] = TEXT("A5000000000000000000000000000006");
static constexpr TCHAR MapSetValuePin[] = TEXT("A5000000000000000000000000000007");
static constexpr TCHAR OutputInputPin[] = TEXT("A5000000000000000000000000000008");
static constexpr TCHAR MapGetValuePersistentGuid[] = TEXT("C5000000000000000000000000000001");
static constexpr TCHAR MapGetDefaultPersistentGuid[] = TEXT("C5000000000000000000000000000002");
static constexpr TCHAR InputPinName[] = TEXT("Input");
static constexpr TCHAR SourcePinName[] = TEXT("Source");
static constexpr TCHAR DestPinName[] = TEXT("Dest");
static constexpr TCHAR FloatDefaultValue[] = TEXT("0.0");

template <typename ObjectType>
ObjectType* DuplicateEngineObject(const TCHAR* ObjectPath, UObject* Outer, FName Name = NAME_None)
{
	const ObjectType* Source = LoadObject<ObjectType>(nullptr, ObjectPath);
	if (!Source)
	{
		return nullptr;
	}
	const FName CopyName = Name.IsNone() ? MakeUniqueObjectName(Outer, ObjectType::StaticClass(), Source->GetFName()) : Name;
	return CastChecked<ObjectType>(StaticDuplicateObject(Source, Outer, CopyName));
}

inline void Discard(UObject* Object)
{
	if (!Object)
	{
		return;
	}
	TArray<UObject*> Inner;
	GetObjectsWithOuter(Object, Inner, EGetObjectsFlags::IncludeNestedObjects);
	Inner.Add(Object);
	for (UObject* Discarded : Inner)
	{
		Discarded->ClearFlags(RF_Public | RF_Standalone);
		Discarded->MarkAsGarbage();
	}
}

inline UNiagaraGraph* GetGraph(const UNiagaraScript& Script)
{
	const UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Script.GetLatestSource());
	return Source ? Source->NodeGraph.Get() : nullptr;
}

inline UNiagaraNodeOutput* GetOutputNode(const UNiagaraScript& Script)
{
	TArray<UNiagaraNodeOutput*> OutputNodes;
	GetGraph(Script)->GetNodesOfClass(OutputNodes);
	return OutputNodes.IsEmpty() ? nullptr : OutputNodes[0];
}

inline UNiagaraNodeInput* FindParameterInput(const UNiagaraScript& Script)
{
	TArray<UNiagaraNodeInput*> InputNodes;
	GetGraph(Script)->GetNodesOfClass(InputNodes);
	UNiagaraNodeInput* const* Found = InputNodes.FindByPredicate([](const UNiagaraNodeInput* InputNode)
	{
		return InputNode->Usage == ENiagaraInputNodeUsage::Parameter;
	});
	return Found ? *Found : nullptr;
}

inline FName FirstOutputPinName(const UNiagaraScript& Script)
{
	return GetOutputNode(Script)->Pins[0]->PinName;
}

inline TSet<UEdGraphNode*> NodesOf(const UNiagaraScript& Script)
{
	TSet<UEdGraphNode*> Nodes;
	for (UEdGraphNode* Node : GetGraph(Script)->Nodes)
	{
		Nodes.Add(Node);
	}
	return Nodes;
}

inline bool HoldsExactly(const UNiagaraScript& Script, const TSet<UEdGraphNode*>& ExpectedNodes)
{
	const TSet<UEdGraphNode*> Nodes = NodesOf(Script);
	return Nodes.Num() == ExpectedNodes.Num() && Nodes.Includes(ExpectedNodes);
}

inline UEdGraphNode* FindNodeNamed(const UNiagaraScript& Script, const FString& NodeName)
{
	for (UEdGraphNode* Node : GetGraph(Script)->Nodes)
	{
		if (Node->GetName() == NodeName)
		{
			return Node;
		}
	}
	return nullptr;
}

inline FString ModuleValueNodeText(const UNiagaraScript& Target, bool bWithOutputBlock, FName OutputPinName)
{
	using namespace AgentNiagaraGraphImportT3D;
	const FNiagaraTypeDefinition& MapType = FNiagaraTypeDefinition::GetParameterMapDef();
	const FNiagaraTypeDefinition& FloatType = FNiagaraTypeDefinition::GetFloatDef();
	const UNiagaraNodeInput* TargetInput = FindParameterInput(Target);
	check(TargetInput);

	FString Text = InputNode(InputNodeName, InputNodeGuid, TargetInput->Input, TargetInput->CallSortPriority,
		{ .PinId = InputOutputPin, .PinName = InputPinName, .Direction = EGPD_Output, .Type = MapType, .Links = { { MapGetNodeName, MapGetSourcePin }, { MapSetNodeName, MapSetSourcePin } } });
	Text += MapGetNode(MapGetNodeName, MapGetNodeGuid, MapGetValuePersistentGuid, MapGetDefaultPersistentGuid, {
		{ .PinId = MapGetSourcePin, .PinName = SourcePinName, .Direction = EGPD_Input, .Type = MapType, .Links = { { InputNodeName, InputOutputPin } } },
		{ .PinId = MapGetValuePin, .PinName = ModuleValueName, .Direction = EGPD_Output, .Type = FloatType, .Links = { { MapSetNodeName, MapSetValuePin } }, .SubCategory = ParameterPinSubCategory, .PersistentGuid = MapGetValuePersistentGuid },
		{ .PinId = MapGetDefaultPin, .Direction = EGPD_Input, .Type = FloatType, .SubCategory = ParameterPinSubCategory, .PersistentGuid = MapGetDefaultPersistentGuid, .DefaultValue = FloatDefaultValue } });
	Text += MapSetNode(MapSetNodeName, MapSetNodeGuid, {
		{ .PinId = MapSetSourcePin, .PinName = SourcePinName, .Direction = EGPD_Input, .Type = MapType, .Links = { { InputNodeName, InputOutputPin } } },
		{ .PinId = MapSetDestPin, .PinName = DestPinName, .Direction = EGPD_Output, .Type = MapType, .Links = { { OutputNodeName, OutputInputPin } } },
		{ .PinId = MapSetValuePin, .PinName = ParticleValueName, .Direction = EGPD_Input, .Type = FloatType, .Links = { { MapGetNodeName, MapGetValuePin } }, .SubCategory = ParameterPinSubCategory } });
	if (bWithOutputBlock)
	{
		Text += OutputBlock(OutputNodeName, OutputNodeGuid, {
			{ .PinId = OutputInputPin, .PinName = OutputPinName.ToString(), .Direction = EGPD_Input, .Type = MapType, .Links = { { MapSetNodeName, MapSetDestPin } } } });
	}
	return Text;
}

inline FString ModuleValueText(const UNiagaraScript& Target)
{
	return AgentNiagaraGraphImportT3D::Wrap(ModuleValueNodeText(Target, true, FirstOutputPinName(Target)));
}

inline UNiagaraScript* AddScratchModule(UNiagaraSystem& System)
{
	UNiagaraScript* ScratchModule = DuplicateEngineObject<UNiagaraScript>(DefaultModulePath, &System, ScratchModuleName);
	if (ScratchModule)
	{
		System.ScratchPadScripts.Add(ScratchModule);
	}
	return ScratchModule;
}

inline FVersionedNiagaraEmitterData* FirstEmitterData(const UNiagaraSystem& System)
{
	return System.GetEmitterHandles().IsEmpty() ? nullptr : System.GetEmitterHandles()[0].GetEmitterData();
}

inline UNiagaraNodeFunctionCall* AddModuleToParticleUpdate(const UNiagaraSystem& System, UNiagaraScript& Module)
{
	const FVersionedNiagaraEmitterData* EmitterData = FirstEmitterData(System);
	const UNiagaraScriptSource* EmitterSource = EmitterData ? Cast<UNiagaraScriptSource>(EmitterData->GraphSource) : nullptr;
	if (!EmitterSource)
	{
		return nullptr;
	}
	TArray<UNiagaraNodeOutput*> OutputNodes;
	EmitterSource->NodeGraph->GetNodesOfClass(OutputNodes);
	UNiagaraNodeOutput* const* UpdateOutput = OutputNodes.FindByPredicate([](const UNiagaraNodeOutput* OutputNode)
	{
		return OutputNode->GetUsage() == ENiagaraScriptUsage::ParticleUpdateScript;
	});
	return UpdateOutput ? FNiagaraStackGraphUtilities::AddScriptModuleToStack(&Module, **UpdateOutput) : nullptr;
}

inline bool StackHasInput(const UNiagaraSystem& System, const UNiagaraNodeFunctionCall& FunctionCall, FName InputName)
{
	TArray<FNiagaraVariable> Inputs;
	FNiagaraStackGraphUtilities::GetStackFunctionInputs(FunctionCall, Inputs,
		FCompileConstantResolver(System.GetEmitterHandles()[0].GetInstance(), ENiagaraScriptUsage::ParticleUpdateScript),
		FNiagaraStackGraphUtilities::ENiagaraGetStackFunctionInputPinsOptions::ModuleInputsOnly);
	return Inputs.ContainsByPredicate([InputName](const FNiagaraVariable& Input)
	{
		return Input.GetName() == InputName;
	});
}

inline UNiagaraScript* ParticleUpdateScript(const UNiagaraSystem& System)
{
	const FVersionedNiagaraEmitterData* EmitterData = FirstEmitterData(System);
	return EmitterData ? EmitterData->UpdateScriptProps.Script.Get() : nullptr;
}

}

#endif

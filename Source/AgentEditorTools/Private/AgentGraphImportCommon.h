// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentGraphImportResult.h"
#include "Containers/ArrayView.h"
#include "Containers/Set.h"
#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "Templates/Function.h"

class UClass;
class UEdGraphNode;
class UEdGraphPin;
class UObject;

namespace AgentGraphImportCommon
{

struct FEndNodePinLinks
{
	FName PinName;
	TArray<FGuid> LinkedPinIds;
};

void AddDiagnostic(FAgentGraphImportResult& Result, EAgentGraphImportDiagnosticKind Kind, const FString& Detail);

FAgentGraphImportResult Finish(FAgentGraphImportResult& Result);

bool ExtractEndNodeBlocks(const FString& Text, const UClass& EndNodeClass, FString& OutNodeText, TArray<FEndNodePinLinks>& OutEndPins, FAgentGraphImportResult& Result);

void ConnectEndNodePins(const TSet<UEdGraphNode*>& PastedNodes, TConstArrayView<FEndNodePinLinks> EndPins, TFunctionRef<UEdGraphPin*(FName)> FindEndNodeInputPin, FAgentGraphImportResult& Result);

bool RejectIfEditorOpen(UObject& Asset, FAgentGraphImportResult& Result);

void SaveIfRequested(UObject& Asset, bool bSave, FAgentGraphImportResult& Result);

}

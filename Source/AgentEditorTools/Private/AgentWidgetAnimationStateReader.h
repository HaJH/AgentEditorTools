// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentWidgetAnimationStateResult.h"
#include "CoreMinimal.h"

class UWidgetAnimation;
class UWidgetBlueprint;
struct FAgentWidgetAnimationState;

class FAgentWidgetAnimationStateReader
{
public:
	static FAgentWidgetAnimationReadResult ReadToFile(const FString& WidgetBlueprintPath, const FString& AnimationName, const FString& OutFilePath);

	static void Read(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation, FAgentWidgetAnimationState& OutState, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);
};

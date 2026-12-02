// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentWidgetAnimationStateResult.h"
#include "CoreMinimal.h"

struct FAgentWidgetAnimationState;

class FAgentWidgetAnimationStateApplier
{
public:
	static FAgentWidgetAnimationStateResult ApplyFile(const FString& StateFilePath, bool bWrite, bool bForce = false);
	static FAgentWidgetAnimationStateResult ApplyJson(const FString& StateJson, bool bWrite, bool bForce = false);
	static FAgentWidgetAnimationStateResult Apply(const FAgentWidgetAnimationState& State, bool bWrite, bool bForce = false);
};

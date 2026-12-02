// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentWidgetAnimationStateResult.h"
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "AgentWidgetAnimationStateLibrary.generated.h"

UCLASS()
class AGENTEDITORTOOLS_API UAgentWidgetAnimationStateLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Agent Editor Tools|Widget Animation State")
	static FAgentWidgetAnimationStateResult ApplyWidgetAnimationStateFile(const FString& StateFilePath, bool bWrite, bool bForce = false);

	UFUNCTION(BlueprintCallable, Category = "Agent Editor Tools|Widget Animation State")
	static FAgentWidgetAnimationStateResult ApplyWidgetAnimationStateJson(const FString& StateJson, bool bWrite, bool bForce = false);

	UFUNCTION(BlueprintCallable, Category = "Agent Editor Tools|Widget Animation State")
	static FAgentWidgetAnimationReadResult ReadWidgetAnimationStateFile(const FString& WidgetBlueprint, const FString& Animation, const FString& OutFilePath);

	UFUNCTION(BlueprintCallable, Category = "Agent Editor Tools|Widget Animation State")
	static FString WidgetAnimationStateResultToJson(const FAgentWidgetAnimationStateResult& Result);

	UFUNCTION(BlueprintCallable, Category = "Agent Editor Tools|Widget Animation State")
	static FString WidgetAnimationReadResultToJson(const FAgentWidgetAnimationReadResult& Result);
};

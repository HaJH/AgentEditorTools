// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "Animation/WidgetAnimation.h"
#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"

#include "AgentWidgetAnimationBoundTestWidget.generated.h"

UCLASS()
class UAgentWidgetAnimationBoundTestWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient, meta = (BindWidgetAnim))
	TObjectPtr<UWidgetAnimation> Anim_Required;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> Anim_Optional;
};

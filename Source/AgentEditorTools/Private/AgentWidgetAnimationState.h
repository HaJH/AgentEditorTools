// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentWidgetAnimationStateResult.h"
#include "CoreMinimal.h"
#include "Misc/Optional.h"

enum class EAgentWidgetAnimationInterp : uint8
{
	Constant,
	Linear,
	Cubic
};

enum class EAgentWidgetAnimationTangentMode : uint8
{
	Auto,
	SmartAuto,
	User,
	Break
};

struct FAgentWidgetAnimationKey
{
	double Time = 0.0;
	float Value = 0.0f;
	EAgentWidgetAnimationInterp Interp = EAgentWidgetAnimationInterp::Cubic;
	EAgentWidgetAnimationTangentMode TangentMode = EAgentWidgetAnimationTangentMode::Auto;

	/** Value change per second. */
	double ArriveTangent = 0.0;

	/** Value change per second. */
	double LeaveTangent = 0.0;
};

struct FAgentWidgetAnimationRange
{
	TOptional<double> Start;
	TOptional<double> End;
	bool bStartExclusive = false;
	bool bEndInclusive = false;
};

struct FAgentWidgetAnimationTrackState
{
	FName Widget;
	FString Kind;
	FName Property;
	TArray<FName> Brush;
	TOptional<FAgentWidgetAnimationRange> Range;
	TMap<FString, TArray<FAgentWidgetAnimationKey>> Channels;
};

struct FAgentWidgetAnimationState
{
	FString Label;
	FString WidgetBlueprint;
	FString Animation;
	bool bCreate = false;
	double DisplayRate = 0.0;
	double Length = 0.0;
	TArray<FAgentWidgetAnimationTrackState> Tracks;

	static bool ParseJson(const FString& JsonText, FAgentWidgetAnimationState& OutState, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

	FString ToJson() const;
};

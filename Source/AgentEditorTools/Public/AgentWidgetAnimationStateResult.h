// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "AgentWidgetAnimationStateResult.generated.h"

UENUM(BlueprintType)
enum class EAgentWidgetAnimationStateDiagnosticKind : uint8
{
	FileReadFailed,
	InvalidState,
	BlueprintNotFound,
	NotAWidgetBlueprint,
	EditorOpen,
	AnimationNotFound,
	InvalidAnimationName,
	WidgetNotFound,
	PropertyNotFound,
	PropertyTypeMismatch,
	BrushMaterialNotFound,
	UnknownMaterialParameter,
	KeyOutOfRange,
	DuplicateTrack,
	UnsupportedTrack,
	UnsupportedValue,
	SaveFailed,
	CompileError,
	MissingBoundAnimation,
	FileWriteFailed
};

USTRUCT(BlueprintType)
struct FAgentWidgetAnimationStateDiagnostic
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	EAgentWidgetAnimationStateDiagnosticKind Kind = EAgentWidgetAnimationStateDiagnosticKind::FileReadFailed;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString Detail;
};

USTRUCT(BlueprintType)
struct FAgentWidgetAnimationStateResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString WidgetBlueprint;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString Animation;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	bool bCreated = false;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	bool bUnchanged = false;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	bool bWritten = false;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	int32 Tracks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	bool bSaved = false;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;
};

USTRUCT(BlueprintType)
struct FAgentWidgetAnimationReadResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString WidgetBlueprint;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString Animation;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	FString OutFile;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	int32 Tracks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Agent Widget Animation State")
	TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;
};

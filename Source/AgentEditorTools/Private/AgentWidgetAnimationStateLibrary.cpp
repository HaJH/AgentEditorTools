// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationStateLibrary.h"

#include "AgentWidgetAnimationStateApplier.h"
#include "AgentWidgetAnimationStateReader.h"
#include "JsonObjectConverter.h"

namespace AgentWidgetAnimationStateLibraryLocal
{

static constexpr TCHAR JsonConversionFailedFormat[] = TEXT("Converting the widget animation state result for %s to JSON failed");

template <typename ResultType>
static FString ResultToJson(const ResultType& Result)
{
	FString Json;
	verifyf(FJsonObjectConverter::UStructToJsonObjectString(Result, Json), JsonConversionFailedFormat, *Result.WidgetBlueprint);
	return Json;
}

}

FAgentWidgetAnimationStateResult UAgentWidgetAnimationStateLibrary::ApplyWidgetAnimationStateFile(const FString& StateFilePath, bool bWrite)
{
	return FAgentWidgetAnimationStateApplier::ApplyFile(StateFilePath, bWrite);
}

FAgentWidgetAnimationStateResult UAgentWidgetAnimationStateLibrary::ApplyWidgetAnimationStateJson(const FString& StateJson, bool bWrite)
{
	return FAgentWidgetAnimationStateApplier::ApplyJson(StateJson, bWrite);
}

FAgentWidgetAnimationReadResult UAgentWidgetAnimationStateLibrary::ReadWidgetAnimationStateFile(const FString& WidgetBlueprint, const FString& Animation, const FString& OutFilePath)
{
	return FAgentWidgetAnimationStateReader::ReadToFile(WidgetBlueprint, Animation, OutFilePath);
}

FString UAgentWidgetAnimationStateLibrary::WidgetAnimationStateResultToJson(const FAgentWidgetAnimationStateResult& Result)
{
	return AgentWidgetAnimationStateLibraryLocal::ResultToJson(Result);
}

FString UAgentWidgetAnimationStateLibrary::WidgetAnimationReadResultToJson(const FAgentWidgetAnimationReadResult& Result)
{
	return AgentWidgetAnimationStateLibraryLocal::ResultToJson(Result);
}

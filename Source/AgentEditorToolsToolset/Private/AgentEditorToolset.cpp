// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentEditorToolset.h"

#include "AgentGraphImportLibrary.h"
#include "AgentMaterialInstanceStateLibrary.h"
#include "AgentWidgetAnimationStateLibrary.h"

FString UAgentEditorToolset::ImportGraph(const FString& AssetPath, const FString& T3DFilePath, bool bReplace, bool bSave)
{
	return UAgentGraphImportLibrary::GraphImportResultToJson(UAgentGraphImportLibrary::ImportGraphFile(AssetPath, T3DFilePath, bReplace, bSave));
}

FString UAgentEditorToolset::ApplyMaterialInstanceState(const FString& StateFilePath, bool bWrite)
{
	return UAgentMaterialInstanceStateLibrary::MaterialInstanceStateResultToJson(UAgentMaterialInstanceStateLibrary::ApplyStateFile(StateFilePath, bWrite));
}

FString UAgentEditorToolset::ApplyWidgetAnimationState(const FString& StateFilePath, bool bWrite)
{
	return UAgentWidgetAnimationStateLibrary::WidgetAnimationStateResultToJson(UAgentWidgetAnimationStateLibrary::ApplyWidgetAnimationStateFile(StateFilePath, bWrite));
}

FString UAgentEditorToolset::ReadWidgetAnimationState(const FString& WidgetBlueprint, const FString& Animation, const FString& OutFilePath)
{
	return UAgentWidgetAnimationStateLibrary::WidgetAnimationReadResultToJson(UAgentWidgetAnimationStateLibrary::ReadWidgetAnimationStateFile(WidgetBlueprint, Animation, OutFilePath));
}

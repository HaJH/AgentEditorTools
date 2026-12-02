// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationStateReader.h"

#include "AgentEditorAssetUtils.h"
#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationTrackKind.h"
#include "Animation/WidgetAnimation.h"
#include "Misc/FileHelper.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTimeHelpers.h"
#include "MovieSceneTrack.h"
#include "UObject/Class.h"
#include "WidgetBlueprint.h"

namespace AgentWidgetAnimationStateReaderLocal
{

static constexpr TCHAR BlueprintNotFoundFormat[] = TEXT("No asset was found at '%s'");
static constexpr TCHAR NotAWidgetBlueprintFormat[] = TEXT("%s is a %s, not a widget blueprint");
static constexpr TCHAR AnimationNotFoundFormat[] = TEXT("%s has no animation named '%s'");
static constexpr TCHAR FileWriteFailedFormat[] = TEXT("Writing the state file '%s' failed");

static bool IsWarning(EAgentWidgetAnimationStateDiagnosticKind Kind)
{
	return Kind == EAgentWidgetAnimationStateDiagnosticKind::UnsupportedTrack || Kind == EAgentWidgetAnimationStateDiagnosticKind::UnsupportedValue;
}

static FAgentWidgetAnimationReadResult Finish(FAgentWidgetAnimationReadResult& Result)
{
	Result.bSucceeded = !Result.Diagnostics.ContainsByPredicate([](const FAgentWidgetAnimationStateDiagnostic& Diagnostic)
	{
		return !IsWarning(Diagnostic.Kind);
	});
	return MoveTemp(Result);
}

static const UWidgetAnimation* FindAnimation(const UWidgetBlueprint& Blueprint, FName Name)
{
	for (const UWidgetAnimation* Animation : Blueprint.Animations)
	{
		if (Animation && Animation->GetFName() == Name)
		{
			return Animation;
		}
	}
	return nullptr;
}

}

FAgentWidgetAnimationReadResult FAgentWidgetAnimationStateReader::ReadToFile(const FString& WidgetBlueprintPath, const FString& AnimationName, const FString& OutFilePath)
{
	using namespace AgentWidgetAnimationStateReaderLocal;
	using namespace AgentWidgetAnimationTrackKindUtils;

	FAgentWidgetAnimationReadResult Result;
	Result.WidgetBlueprint = WidgetBlueprintPath;
	Result.Animation = AnimationName;
	Result.OutFile = OutFilePath;

	const UObject* Asset = AgentEditorAssetUtils::LoadAssetAtPath(WidgetBlueprintPath);
	if (!Asset)
	{
		AddDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::BlueprintNotFound, FString::Printf(BlueprintNotFoundFormat, *WidgetBlueprintPath));
		return Finish(Result);
	}
	const UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(Asset);
	if (!Blueprint)
	{
		AddDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::NotAWidgetBlueprint, FString::Printf(NotAWidgetBlueprintFormat, *Asset->GetPathName(), *Asset->GetClass()->GetName()));
		return Finish(Result);
	}
	const UWidgetAnimation* Animation = FindAnimation(*Blueprint, FName(*AnimationName));
	if (!Animation)
	{
		AddDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::AnimationNotFound, FString::Printf(AnimationNotFoundFormat, *Blueprint->GetPathName(), *AnimationName));
		return Finish(Result);
	}

	FAgentWidgetAnimationState State;
	Read(*Blueprint, *Animation, State, Result.Diagnostics);
	Result.Tracks = State.Tracks.Num();
	if (!FFileHelper::SaveStringToFile(State.ToJson(), *OutFilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		AddDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::FileWriteFailed, FString::Printf(FileWriteFailedFormat, *OutFilePath));
	}
	return Finish(Result);
}

void FAgentWidgetAnimationStateReader::Read(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation, FAgentWidgetAnimationState& OutState, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	const UMovieScene* MovieScene = Animation.MovieScene;
	check(MovieScene);
	const FFrameRate TickResolution = MovieScene->GetTickResolution();
	const FFrameNumber LastTick = UE::MovieScene::DiscreteExclusiveUpper(MovieScene->GetPlaybackRange()) - 1;

	OutState.Label.Reset();
	OutState.WidgetBlueprint = Blueprint.GetPathName();
	OutState.Animation = Animation.GetName();
	OutState.bCreate = false;
	OutState.DisplayRate = MovieScene->GetDisplayRate().AsDecimal();
	OutState.Length = TickToSeconds(LastTick, TickResolution);
	OutState.Tracks.Reset();

	const TArray<FAgentWidgetAnimationTrackEntry> Entries = CollectAnimationTracks(Blueprint, Animation);
	for (const FString& Problem : CollectUnsupportedValues(Blueprint, Animation, Entries))
	{
		AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedValue, Problem);
	}
	for (const FAgentWidgetAnimationTrackEntry& Entry : Entries)
	{
		if (!Entry.Unsupported.IsEmpty())
		{
			AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedTrack, Entry.Unsupported);
			continue;
		}

		FAgentWidgetAnimationTrackState& Track = OutState.Tracks.AddDefaulted_GetRef();
		Track.Widget = Entry.Widget;
		Track.Kind = Entry.Kind->Kind();
		Track.Range = FromTickRange(SingleSection(*Entry.Track).GetRange(), TickResolution);
		Entry.Kind->Read(*Entry.Track, Track);
	}
}

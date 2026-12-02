// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentWidgetAnimationTrackKind.h"
#include "Containers/ArrayView.h"
#include "CoreMinimal.h"

class UClass;
class UScriptStruct;

class FAgentWidgetAnimationStructPropertyTrackKind : public FAgentWidgetAnimationTrackKind
{
public:
	virtual void Parse(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override final;
	virtual void ToJson(const FAgentWidgetAnimationTrackState& Track, FJsonObject& OutJson) const override final;
	virtual void Validate(UWidget& Widget, const FAgentWidgetAnimationTrackState& Track, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override final;
	virtual FString TrackIdentity(const FAgentWidgetAnimationTrackState& Track) const override final;
	virtual UMovieSceneSection* Build(UMovieScene& MovieScene, const FGuid& Binding, const FAgentWidgetAnimationTrackState& Track) const override final;
	virtual bool Recognizes(const UMovieSceneTrack& Track) const override final;
	virtual void Read(const UMovieSceneTrack& Track, FAgentWidgetAnimationTrackState& OutTrack) const override final;
	virtual FAgentWidgetAnimationTrackState MakeSample() const override final;

protected:
	virtual TConstArrayView<const TCHAR*> ChannelNames() const = 0;
	virtual UClass* TrackClass() const = 0;
	virtual bool IsExpectedStruct(const UScriptStruct& Struct) const = 0;
	virtual const TCHAR* ExpectedType() const = 0;
	virtual FName SampleProperty() const = 0;
	virtual float SampleBaseValue() const = 0;
	virtual FMovieSceneFloatChannel& ChannelAt(UMovieSceneSection& Section, int32 Index) const = 0;
	virtual const FMovieSceneFloatChannel& ChannelAt(const UMovieSceneSection& Section, int32 Index) const = 0;
};

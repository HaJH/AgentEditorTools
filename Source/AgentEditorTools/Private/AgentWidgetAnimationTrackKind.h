// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateResult.h"
#include "Containers/ArrayView.h"
#include "CoreMinimal.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "Serialization/JsonTypes.h"
#include "Templates/Function.h"
#include "Templates/SharedPointer.h"

class FJsonObject;
class FProperty;
class UClass;
class FJsonValue;
class UMovieScene;
class UMovieSceneSection;
class UMovieSceneTrack;
class UWidget;
class UWidgetAnimation;
class UWidgetBlueprint;
struct FMovieSceneFloatChannel;

struct FAgentWidgetAnimationTrackKind
{
	virtual ~FAgentWidgetAnimationTrackKind() = default;

	virtual const TCHAR* Kind() const = 0;

	virtual void Parse(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const = 0;

	virtual void ToJson(const FAgentWidgetAnimationTrackState& Track, FJsonObject& OutJson) const = 0;

	virtual void Validate(UWidget& Widget, const FAgentWidgetAnimationTrackState& Track, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const = 0;

	virtual FString TrackIdentity(const FAgentWidgetAnimationTrackState& Track) const = 0;

	virtual UMovieSceneSection* Build(UMovieScene& MovieScene, const FGuid& Binding, const FAgentWidgetAnimationTrackState& Track) const = 0;

	virtual bool Recognizes(const UMovieSceneTrack& Track) const = 0;

	virtual void Read(const UMovieSceneTrack& Track, FAgentWidgetAnimationTrackState& OutTrack) const = 0;

	virtual FAgentWidgetAnimationTrackState MakeSample() const = 0;
};

struct FAgentWidgetAnimationTrackEntry
{
	const UMovieSceneTrack* Track = nullptr;
	FName Widget;
	const FAgentWidgetAnimationTrackKind* Kind = nullptr;

	FString Unsupported;
};

namespace AgentWidgetAnimationTrackKinds
{

TConstArrayView<const FAgentWidgetAnimationTrackKind*> All();

const FAgentWidgetAnimationTrackKind* FindByKind(const FString& Kind);

const FAgentWidgetAnimationTrackKind* FindRecognizing(const UMovieSceneTrack& Track);

}

namespace AgentWidgetAnimationTrackKindUtils
{

void AddDiagnostic(TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind Kind, const FString& Detail);

void AddInvalidState(TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics, const FString& Detail);

TSharedPtr<FJsonValue> FindTypedField(const FJsonObject& Object, const TCHAR* Key, EJson Type, const FString& Where, bool bRequired, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

bool ReadString(const FJsonObject& Object, const TCHAR* Key, const FString& Where, bool bRequired, FString& OutValue, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

bool ReadNumber(const FJsonObject& Object, const TCHAR* Key, const FString& Where, bool bRequired, double& OutValue, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

FString MakeChannelName(const FString& Prefix, const TCHAR* Name);

void ParseKeys(const FJsonValue& Value, const FString& Where, TArray<FAgentWidgetAnimationKey>& OutKeys, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

TSharedRef<FJsonValue> KeysToJson(const TArray<FAgentWidgetAnimationKey>& Keys);

void ParseChannels(const FJsonObject& Object, const FString& Where, TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

TSharedRef<FJsonObject> ChannelsToJson(const FAgentWidgetAnimationTrackState& Track, TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix);

FFrameNumber SecondsToTick(double Seconds, FFrameRate TickResolution);

double TickToSeconds(FFrameNumber Tick, FFrameRate TickResolution);

TRange<FFrameNumber> ToTickRange(const TOptional<FAgentWidgetAnimationRange>& Range, FFrameRate TickResolution);

TOptional<FAgentWidgetAnimationRange> FromTickRange(const TRange<FFrameNumber>& Range, FFrameRate TickResolution);

bool IsTickRangeEmpty(const TRange<FFrameNumber>& Range);

FFrameRate TickResolutionOf(const UMovieSceneTrack& Track);

const UMovieSceneSection& SingleSection(const UMovieSceneTrack& Track);

void WriteChannel(FMovieSceneFloatChannel& Channel, const TArray<FAgentWidgetAnimationKey>& Keys, FFrameRate TickResolution);

void ReadChannel(const FMovieSceneFloatChannel& Channel, FFrameRate TickResolution, const FString& Name, FAgentWidgetAnimationTrackState& OutTrack);

void WriteChannels(const FAgentWidgetAnimationTrackState& Track, TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix, TFunctionRef<FMovieSceneFloatChannel&(int32)> ChannelAt, FFrameRate TickResolution);

void ReadChannels(TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix, TFunctionRef<const FMovieSceneFloatChannel&(int32)> ChannelAt, FFrameRate TickResolution, FAgentWidgetAnimationTrackState& OutTrack);

UMovieSceneSection& AddTrackWithSection(UMovieScene& MovieScene, const FGuid& Binding, UClass* TrackClass, TFunctionRef<void(UMovieSceneTrack&)> SetupTrack);

UMovieSceneSection& AddPropertyTrackWithSection(UMovieScene& MovieScene, const FGuid& Binding, UClass* TrackClass, FName Property);

bool IsTrackOfExactClass(const UMovieSceneTrack& Track, const UClass* TrackClass);

FName PropertyOf(const UMovieSceneTrack& Track);

TArray<FAgentWidgetAnimationKey> MakeSampleKeys(float BaseValue);

void ValidatePropertyType(UWidget& Widget, FName Property, TFunctionRef<bool(const FProperty&)> IsExpectedType, const TCHAR* ExpectedType, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics);

FName RootWidgetName(const UWidgetBlueprint& Blueprint);

TArray<FAgentWidgetAnimationTrackEntry> CollectAnimationTracks(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation);

TArray<FString> FindUnsupportedChannelValues(const FMovieSceneFloatChannel& Channel);

TArray<FString> CollectUnsupportedValues(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation, TConstArrayView<FAgentWidgetAnimationTrackEntry> Tracks);

}

// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationTrackKind.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "UObject/UnrealType.h"

namespace AgentWidgetAnimationOpacityTrackKindLocal
{

static constexpr TCHAR KindName[] = TEXT("opacity");
static constexpr TCHAR KeysKey[] = TEXT("keys");
static constexpr TCHAR KeysChannel[] = TEXT("keys");
static constexpr const TCHAR* KeysChannels[] = { KeysChannel };
static constexpr TCHAR OpacityProperty[] = TEXT("RenderOpacity");
static constexpr TCHAR FloatType[] = TEXT("float");
static constexpr float SampleBaseValue = 0.5f;

class FAgentWidgetAnimationOpacityTrackKind final : public FAgentWidgetAnimationTrackKind
{
public:
	virtual const TCHAR* Kind() const override { return KindName; }

	virtual void Parse(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		if (const TSharedPtr<FJsonValue> Keys = FindTypedField(Json, KeysKey, EJson::Array, Where, true, OutDiagnostics))
		{
			TArray<FAgentWidgetAnimationKey> ParsedKeys;
			ParseKeys(*Keys, Where, ParsedKeys, OutDiagnostics);
			OutTrack.Channels.Add(KeysChannel, MoveTemp(ParsedKeys));
		}
	}

	virtual void ToJson(const FAgentWidgetAnimationTrackState& Track, FJsonObject& OutJson) const override
	{
		const TArray<FAgentWidgetAnimationKey>* Keys = Track.Channels.Find(KeysChannel);
		OutJson.SetField(KeysKey, AgentWidgetAnimationTrackKindUtils::KeysToJson(Keys ? *Keys : TArray<FAgentWidgetAnimationKey>()));
	}

	virtual void Validate(UWidget& Widget, const FAgentWidgetAnimationTrackState& Track, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override
	{
		AgentWidgetAnimationTrackKindUtils::ValidatePropertyType(Widget, OpacityProperty, [](const FProperty& Property)
		{
			return Property.IsA<FFloatProperty>();
		}, FloatType, Where, OutDiagnostics);
	}

	virtual FString TrackIdentity(const FAgentWidgetAnimationTrackState& Track) const override
	{
		return OpacityProperty;
	}

	virtual UMovieSceneSection* Build(UMovieScene& MovieScene, const FGuid& Binding, const FAgentWidgetAnimationTrackState& Track) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		UMovieSceneSection& Section = AddPropertyTrackWithSection(MovieScene, Binding, UMovieSceneFloatTrack::StaticClass(), OpacityProperty);
		const FFrameRate TickResolution = MovieScene.GetTickResolution();
		WriteChannels(Track, KeysChannels, FString(), [&Section](int32) -> FMovieSceneFloatChannel&
		{
			return CastChecked<UMovieSceneFloatSection>(&Section)->GetChannel();
		}, TickResolution);
		return &Section;
	}

	virtual bool Recognizes(const UMovieSceneTrack& Track) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		return IsTrackOfExactClass(Track, UMovieSceneFloatTrack::StaticClass()) && PropertyOf(Track) == FName(OpacityProperty);
	}

	virtual void Read(const UMovieSceneTrack& Track, FAgentWidgetAnimationTrackState& OutTrack) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		const UMovieSceneFloatSection* Section = CastChecked<UMovieSceneFloatSection>(&SingleSection(Track));
		ReadChannels(KeysChannels, FString(), [Section](int32) -> const FMovieSceneFloatChannel&
		{
			return Section->GetChannel();
		}, TickResolutionOf(Track), OutTrack);
	}

	virtual FAgentWidgetAnimationTrackState MakeSample() const override
	{
		FAgentWidgetAnimationTrackState Track;
		Track.Kind = KindName;
		Track.Channels.Add(KeysChannel, AgentWidgetAnimationTrackKindUtils::MakeSampleKeys(SampleBaseValue));
		return Track;
	}
};

}

namespace AgentWidgetAnimationTrackKindRegistry
{

const FAgentWidgetAnimationTrackKind& OpacityTrackKind()
{
	static const AgentWidgetAnimationOpacityTrackKindLocal::FAgentWidgetAnimationOpacityTrackKind Instance;
	return Instance;
}

}

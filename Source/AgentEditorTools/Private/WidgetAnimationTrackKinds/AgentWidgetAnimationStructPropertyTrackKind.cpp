// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "WidgetAnimationTrackKinds/AgentWidgetAnimationStructPropertyTrackKind.h"

#include "AgentWidgetAnimationState.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "UObject/Class.h"
#include "UObject/UnrealType.h"

namespace AgentWidgetAnimationStructPropertyTrackKindLocal
{

static constexpr TCHAR PropertyKey[] = TEXT("property");
static constexpr TCHAR ChannelsKey[] = TEXT("channels");

}

void FAgentWidgetAnimationStructPropertyTrackKind::Parse(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const
{
	using namespace AgentWidgetAnimationStructPropertyTrackKindLocal;
	using namespace AgentWidgetAnimationTrackKindUtils;

	FString Property;
	if (ReadString(Json, PropertyKey, Where, true, Property, OutDiagnostics))
	{
		OutTrack.Property = FName(*Property);
	}
	if (const TSharedPtr<FJsonValue> Channels = FindTypedField(Json, ChannelsKey, EJson::Object, Where, true, OutDiagnostics))
	{
		ParseChannels(*Channels->AsObject(), Where, ChannelNames(), FString(), OutTrack, OutDiagnostics);
	}
}

void FAgentWidgetAnimationStructPropertyTrackKind::ToJson(const FAgentWidgetAnimationTrackState& Track, FJsonObject& OutJson) const
{
	using namespace AgentWidgetAnimationStructPropertyTrackKindLocal;

	OutJson.SetStringField(PropertyKey, Track.Property.ToString());
	OutJson.SetObjectField(ChannelsKey, AgentWidgetAnimationTrackKindUtils::ChannelsToJson(Track, ChannelNames(), FString()));
}

void FAgentWidgetAnimationStructPropertyTrackKind::Validate(UWidget& Widget, const FAgentWidgetAnimationTrackState& Track, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const
{
	AgentWidgetAnimationTrackKindUtils::ValidatePropertyType(Widget, Track.Property, [this](const FProperty& Property)
	{
		const FStructProperty* StructProperty = CastField<FStructProperty>(&Property);
		return StructProperty && StructProperty->Struct && IsExpectedStruct(*StructProperty->Struct);
	}, ExpectedType(), Where, OutDiagnostics);
}

FString FAgentWidgetAnimationStructPropertyTrackKind::TrackIdentity(const FAgentWidgetAnimationTrackState& Track) const
{
	return Track.Property.ToString();
}

UMovieSceneSection* FAgentWidgetAnimationStructPropertyTrackKind::Build(UMovieScene& MovieScene, const FGuid& Binding, const FAgentWidgetAnimationTrackState& Track) const
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	UMovieSceneSection& Section = AddPropertyTrackWithSection(MovieScene, Binding, TrackClass(), Track.Property);
	WriteChannels(Track, ChannelNames(), FString(), [this, &Section](int32 Index) -> FMovieSceneFloatChannel&
	{
		return ChannelAt(Section, Index);
	}, MovieScene.GetTickResolution());
	return &Section;
}

bool FAgentWidgetAnimationStructPropertyTrackKind::Recognizes(const UMovieSceneTrack& Track) const
{
	return AgentWidgetAnimationTrackKindUtils::IsTrackOfExactClass(Track, TrackClass());
}

void FAgentWidgetAnimationStructPropertyTrackKind::Read(const UMovieSceneTrack& Track, FAgentWidgetAnimationTrackState& OutTrack) const
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	const UMovieSceneSection& Section = SingleSection(Track);
	OutTrack.Property = PropertyOf(Track);
	ReadChannels(ChannelNames(), FString(), [this, &Section](int32 Index) -> const FMovieSceneFloatChannel&
	{
		return ChannelAt(Section, Index);
	}, TickResolutionOf(Track), OutTrack);
}

FAgentWidgetAnimationTrackState FAgentWidgetAnimationStructPropertyTrackKind::MakeSample() const
{
	FAgentWidgetAnimationTrackState Track;
	Track.Kind = Kind();
	Track.Property = SampleProperty();
	const TConstArrayView<const TCHAR*> Names = ChannelNames();
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		Track.Channels.Add(Names[Index], AgentWidgetAnimationTrackKindUtils::MakeSampleKeys(SampleBaseValue() + Index));
	}
	return Track;
}

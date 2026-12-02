// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationTrackKind.h"
#include "Animation/MovieScene2DTransformSection.h"
#include "Animation/MovieScene2DTransformTrack.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Slate/WidgetTransform.h"
#include "UObject/UnrealType.h"

namespace AgentWidgetAnimationRenderTransformTrackKindLocal
{

static constexpr TCHAR KindName[] = TEXT("renderTransform");
static constexpr TCHAR ChannelsKey[] = TEXT("channels");
static constexpr TCHAR TransformProperty[] = TEXT("RenderTransform");
static constexpr TCHAR TransformType[] = TEXT("FWidgetTransform");
static constexpr const TCHAR* ChannelNames[] =
{
	TEXT("translationX"),
	TEXT("translationY"),
	TEXT("rotation"),
	TEXT("scaleX"),
	TEXT("scaleY"),
	TEXT("shearX"),
	TEXT("shearY")
};
static constexpr EMovieScene2DTransformChannel ChannelMasks[] =
{
	EMovieScene2DTransformChannel::TranslationX,
	EMovieScene2DTransformChannel::TranslationY,
	EMovieScene2DTransformChannel::Rotation,
	EMovieScene2DTransformChannel::ScaleX,
	EMovieScene2DTransformChannel::ScaleY,
	EMovieScene2DTransformChannel::ShearX,
	EMovieScene2DTransformChannel::ShearY
};
static constexpr int32 ChannelCount = UE_ARRAY_COUNT(ChannelNames);
static_assert(ChannelCount == UE_ARRAY_COUNT(ChannelMasks));
static constexpr int32 SampleChannelIndices[] = { 0, 3, 4 };
static constexpr float SampleBaseValue = 1.0f;

template <typename SectionType>
static auto& ChannelAt(SectionType& Section, int32 Index)
{
	switch (Index)
	{
	case 0:
		return Section.Translation[0];
	case 1:
		return Section.Translation[1];
	case 2:
		return Section.Rotation;
	case 3:
		return Section.Scale[0];
	case 4:
		return Section.Scale[1];
	case 5:
		return Section.Shear[0];
	case 6:
		return Section.Shear[1];
	default:
		checkNoEntry();
		return Section.Rotation;
	}
}

class FAgentWidgetAnimationRenderTransformTrackKind final : public FAgentWidgetAnimationTrackKind
{
public:
	virtual const TCHAR* Kind() const override { return KindName; }

	virtual void Parse(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		if (const TSharedPtr<FJsonValue> Channels = FindTypedField(Json, ChannelsKey, EJson::Object, Where, true, OutDiagnostics))
		{
			ParseChannels(*Channels->AsObject(), Where, ChannelNames, FString(), OutTrack, OutDiagnostics);
		}
	}

	virtual void ToJson(const FAgentWidgetAnimationTrackState& Track, FJsonObject& OutJson) const override
	{
		OutJson.SetObjectField(ChannelsKey, AgentWidgetAnimationTrackKindUtils::ChannelsToJson(Track, ChannelNames, FString()));
	}

	virtual void Validate(UWidget& Widget, const FAgentWidgetAnimationTrackState& Track, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override
	{
		AgentWidgetAnimationTrackKindUtils::ValidatePropertyType(Widget, TransformProperty, [](const FProperty& Property)
		{
			const FStructProperty* StructProperty = CastField<FStructProperty>(&Property);
			return StructProperty && StructProperty->Struct == StaticStruct<FWidgetTransform>();
		}, TransformType, Where, OutDiagnostics);
	}

	virtual FString TrackIdentity(const FAgentWidgetAnimationTrackState& Track) const override
	{
		return TransformProperty;
	}

	virtual UMovieSceneSection* Build(UMovieScene& MovieScene, const FGuid& Binding, const FAgentWidgetAnimationTrackState& Track) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		UMovieScene2DTransformSection* Section = CastChecked<UMovieScene2DTransformSection>(&AddPropertyTrackWithSection(MovieScene, Binding, UMovieScene2DTransformTrack::StaticClass(), TransformProperty));
		EMovieScene2DTransformChannel Mask = EMovieScene2DTransformChannel::None;
		for (int32 Index = 0; Index < ChannelCount; ++Index)
		{
			if (Track.Channels.Contains(ChannelNames[Index]))
			{
				Mask |= ChannelMasks[Index];
			}
		}
		Section->SetMask(FMovieScene2DTransformMask(Mask));
		WriteChannels(Track, ChannelNames, FString(), [Section](int32 Index) -> FMovieSceneFloatChannel&
		{
			return ChannelAt(*Section, Index);
		}, MovieScene.GetTickResolution());
		return Section;
	}

	virtual bool Recognizes(const UMovieSceneTrack& Track) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		return IsTrackOfExactClass(Track, UMovieScene2DTransformTrack::StaticClass()) && PropertyOf(Track) == FName(TransformProperty);
	}

	virtual void Read(const UMovieSceneTrack& Track, FAgentWidgetAnimationTrackState& OutTrack) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		const UMovieScene2DTransformSection* Section = CastChecked<UMovieScene2DTransformSection>(&SingleSection(Track));
		const EMovieScene2DTransformChannel Mask = Section->GetMask().GetChannels();
		const FFrameRate TickResolution = TickResolutionOf(Track);
		for (int32 Index = 0; Index < ChannelCount; ++Index)
		{
			if (!EnumHasAllFlags(Mask, ChannelMasks[Index]))
			{
				continue;
			}
			ReadChannel(ChannelAt(*Section, Index), TickResolution, ChannelNames[Index], OutTrack);
			if (!OutTrack.Channels.Contains(ChannelNames[Index]))
			{
				OutTrack.Channels.Add(ChannelNames[Index]);
			}
		}
	}

	virtual FAgentWidgetAnimationTrackState MakeSample() const override
	{
		FAgentWidgetAnimationTrackState Track;
		Track.Kind = KindName;
		for (const int32 Index : SampleChannelIndices)
		{
			Track.Channels.Add(ChannelNames[Index], AgentWidgetAnimationTrackKindUtils::MakeSampleKeys(SampleBaseValue));
		}
		return Track;
	}
};

}

namespace AgentWidgetAnimationTrackKindRegistry
{

const FAgentWidgetAnimationTrackKind& RenderTransformTrackKind()
{
	static const AgentWidgetAnimationRenderTransformTrackKindLocal::FAgentWidgetAnimationRenderTransformTrackKind Instance;
	return Instance;
}

}

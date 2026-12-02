// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "Math/Color.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneColorSection.h"
#include "Styling/SlateColor.h"
#include "Tracks/MovieSceneColorTrack.h"
#include "UObject/Class.h"
#include "WidgetAnimationTrackKinds/AgentWidgetAnimationStructPropertyTrackKind.h"

namespace AgentWidgetAnimationColorTrackKindLocal
{

static constexpr TCHAR KindName[] = TEXT("color");
static constexpr TCHAR ExpectedTypeName[] = TEXT("FLinearColor or FSlateColor");
static constexpr TCHAR SampleColorProperty[] = TEXT("BrushColor");
static constexpr float SampleBase = 0.1f;
static constexpr const TCHAR* ColorChannelNames[] = { TEXT("r"), TEXT("g"), TEXT("b"), TEXT("a") };

template <typename SectionType>
static auto& ColorChannelAt(SectionType& Section, int32 Index)
{
	switch (Index)
	{
	case 0:
		return Section.GetRedChannel();
	case 1:
		return Section.GetGreenChannel();
	case 2:
		return Section.GetBlueChannel();
	case 3:
		return Section.GetAlphaChannel();
	default:
		checkNoEntry();
		return Section.GetAlphaChannel();
	}
}

class FAgentWidgetAnimationColorTrackKind final : public FAgentWidgetAnimationStructPropertyTrackKind
{
public:
	virtual const TCHAR* Kind() const override { return KindName; }

protected:
	virtual TConstArrayView<const TCHAR*> ChannelNames() const override { return ColorChannelNames; }
	virtual UClass* TrackClass() const override { return UMovieSceneColorTrack::StaticClass(); }
	virtual const TCHAR* ExpectedType() const override { return ExpectedTypeName; }
	virtual FName SampleProperty() const override { return SampleColorProperty; }
	virtual float SampleBaseValue() const override { return SampleBase; }

	virtual bool IsExpectedStruct(const UScriptStruct& Struct) const override
	{
		return &Struct == TBaseStructure<FLinearColor>::Get() || &Struct == StaticStruct<FSlateColor>();
	}

	virtual FMovieSceneFloatChannel& ChannelAt(UMovieSceneSection& Section, int32 Index) const override
	{
		return ColorChannelAt(*CastChecked<UMovieSceneColorSection>(&Section), Index);
	}

	virtual const FMovieSceneFloatChannel& ChannelAt(const UMovieSceneSection& Section, int32 Index) const override
	{
		return ColorChannelAt(*CastChecked<UMovieSceneColorSection>(&Section), Index);
	}
};

}

namespace AgentWidgetAnimationTrackKindRegistry
{

const FAgentWidgetAnimationTrackKind& ColorTrackKind()
{
	static const AgentWidgetAnimationColorTrackKindLocal::FAgentWidgetAnimationColorTrackKind Instance;
	return Instance;
}

}

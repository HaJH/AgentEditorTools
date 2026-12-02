// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "Animation/MovieSceneMarginSection.h"
#include "Animation/MovieSceneMarginTrack.h"
#include "Layout/Margin.h"
#include "MovieSceneSection.h"
#include "UObject/Class.h"
#include "WidgetAnimationTrackKinds/AgentWidgetAnimationStructPropertyTrackKind.h"

namespace AgentWidgetAnimationMarginTrackKindLocal
{

static constexpr TCHAR KindName[] = TEXT("margin");
static constexpr TCHAR ExpectedTypeName[] = TEXT("FMargin");
static constexpr TCHAR SampleMarginProperty[] = TEXT("Padding");
static constexpr float SampleBase = 2.0f;
static constexpr const TCHAR* MarginChannelNames[] = { TEXT("left"), TEXT("top"), TEXT("right"), TEXT("bottom") };

template <typename SectionType>
static auto& MarginChannelAt(SectionType& Section, int32 Index)
{
	switch (Index)
	{
	case 0:
		return Section.LeftCurve;
	case 1:
		return Section.TopCurve;
	case 2:
		return Section.RightCurve;
	case 3:
		return Section.BottomCurve;
	default:
		checkNoEntry();
		return Section.BottomCurve;
	}
}

class FAgentWidgetAnimationMarginTrackKind final : public FAgentWidgetAnimationStructPropertyTrackKind
{
public:
	virtual const TCHAR* Kind() const override { return KindName; }

protected:
	virtual TConstArrayView<const TCHAR*> ChannelNames() const override { return MarginChannelNames; }
	virtual UClass* TrackClass() const override { return UMovieSceneMarginTrack::StaticClass(); }
	virtual const TCHAR* ExpectedType() const override { return ExpectedTypeName; }
	virtual FName SampleProperty() const override { return SampleMarginProperty; }
	virtual float SampleBaseValue() const override { return SampleBase; }

	virtual bool IsExpectedStruct(const UScriptStruct& Struct) const override
	{
		return &Struct == StaticStruct<FMargin>();
	}

	virtual FMovieSceneFloatChannel& ChannelAt(UMovieSceneSection& Section, int32 Index) const override
	{
		return MarginChannelAt(*CastChecked<UMovieSceneMarginSection>(&Section), Index);
	}

	virtual const FMovieSceneFloatChannel& ChannelAt(const UMovieSceneSection& Section, int32 Index) const override
	{
		return MarginChannelAt(*CastChecked<UMovieSceneMarginSection>(&Section), Index);
	}
};

}

namespace AgentWidgetAnimationTrackKindRegistry
{

const FAgentWidgetAnimationTrackKind& MarginTrackKind()
{
	static const AgentWidgetAnimationMarginTrackKindLocal::FAgentWidgetAnimationMarginTrackKind Instance;
	return Instance;
}

}

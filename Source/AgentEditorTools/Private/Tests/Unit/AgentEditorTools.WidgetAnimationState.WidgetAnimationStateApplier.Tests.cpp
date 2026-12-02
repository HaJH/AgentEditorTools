// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "Tests/Support/AgentWidgetAnimationBoundTestWidget.h"

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateApplier.h"
#include "AgentWidgetAnimationStateResult.h"
#include "Animation/MovieScene2DTransformSection.h"
#include "Animation/MovieScene2DTransformTrack.h"
#include "Animation/MovieSceneMarginSection.h"
#include "Animation/MovieSceneMarginTrack.h"
#include "Animation/MovieSceneWidgetMaterialTrack.h"
#include "Animation/WidgetAnimation.h"
#include "CQTest.h"
#include "Curves/RichCurve.h"
#include "Math/Range.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Sections/MovieSceneParameterSection.h"
#include "Templates/UniquePtr.h"
#include "Tests/Support/AgentReadOnlyPackageFile.h"
#include "Tests/Support/AgentWidgetAnimationTestFixture.h"
#include "Tracks/MovieSceneColorTrack.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "UObject/UObjectGlobals.h"

namespace WidgetAnimationStateApplierTests
{

using namespace AgentWidgetAnimationTestFixture;

static constexpr TCHAR AnimationName[] = TEXT("Anim_Gain");
static constexpr TCHAR OpacityKind[] = TEXT("opacity");
static constexpr TCHAR RenderTransformKind[] = TEXT("renderTransform");
static constexpr TCHAR ColorKind[] = TEXT("color");
static constexpr TCHAR MarginKind[] = TEXT("margin");
static constexpr TCHAR MaterialKind[] = TEXT("materialParameter");
static constexpr TCHAR KeysChannel[] = TEXT("keys");
static constexpr TCHAR ScaleXChannel[] = TEXT("scaleX");
static constexpr TCHAR TranslationYChannel[] = TEXT("translationY");
static constexpr TCHAR RotationChannel[] = TEXT("rotation");
static constexpr TCHAR RedChannel[] = TEXT("r");
static constexpr TCHAR LeftChannel[] = TEXT("left");
static constexpr TCHAR IntensityChannel[] = TEXT("scalar:Intensity");
static constexpr TCHAR TintRedChannel[] = TEXT("color:Tint.r");
static constexpr TCHAR UnknownParameterChannel[] = TEXT("scalar:NoSuchParameter");
static constexpr TCHAR ColorProperty[] = TEXT("ColorAndOpacity");
static constexpr TCHAR MarginProperty[] = TEXT("Padding");
static constexpr TCHAR ImageBrush[] = TEXT("Brush");
static constexpr TCHAR MissingName[] = TEXT("NoSuchName");
static constexpr TCHAR MissingBlueprintSuffix[] = TEXT("/WBP_Missing.WBP_Missing");
static constexpr TCHAR RangeStateFormat[] = TEXT(R"({"label": "", "widgetBlueprint": "%s", "animation": "Anim_Gain", "create": true, "displayRate": 30, "length": 0.4,
	"tracks": [ { "widget": "Text_Amount", "kind": "opacity", "range": %s, "keys": [ { "time": 0, "value": 1 } ] } ] })");
static constexpr TCHAR EmptyRangeJson[] = TEXT(R"({ "start": 0.2, "end": 0.2 })");
static constexpr TCHAR FlagWithoutBoundJson[] = TEXT(R"({ "end": 0.2, "startExclusive": true })");
static constexpr double Length = 0.4;
static constexpr double SecondKeyTime = 0.2;
static constexpr double OutOfRangeTime = 0.5;
static constexpr double RangeStart = 0.1;
static constexpr double RangeEnd = 0.3;
static constexpr double QuarterTick = 0.25;
static constexpr float SecondKeyValue = 1.0f;
static constexpr int32 EveryKindTrackCount = 5;
static constexpr int32 EveryKindWidgetCount = 3;

static FAgentWidgetAnimationTrackState OpacityTrack(const TCHAR* Widget = TextName)
{
	return MakeTrack(Widget, OpacityKind, NAME_None, { { KeysChannel, MakeKeys({ { 0.0, 0.0f }, { SecondKeyTime, SecondKeyValue } }) } });
}

static FAgentWidgetAnimationTrackState OpacityTrackWithRange(const FAgentWidgetAnimationRange& Range)
{
	FAgentWidgetAnimationTrackState Track = OpacityTrack();
	Track.Range = Range;
	return Track;
}

static FAgentWidgetAnimationTrackState RenderTransformTrack(std::initializer_list<const TCHAR*> Channels)
{
	TMap<FString, TArray<FAgentWidgetAnimationKey>> ChannelKeys;
	for (const TCHAR* Channel : Channels)
	{
		ChannelKeys.Add(Channel, MakeKeys({ { 0.0, 1.0f }, { SecondKeyTime, SecondKeyValue } }));
	}
	return MakeTrack(TextName, RenderTransformKind, NAME_None, MoveTemp(ChannelKeys));
}

static FAgentWidgetAnimationTrackState ColorTrack(const TCHAR* Property = ColorProperty)
{
	return MakeTrack(TextName, ColorKind, Property, { { RedChannel, MakeKeys({ { 0.0, 0.5f } }) } });
}

static FAgentWidgetAnimationTrackState MarginTrack(const TCHAR* Widget = BorderName, const TCHAR* Property = MarginProperty)
{
	return MakeTrack(Widget, MarginKind, Property, { { LeftChannel, MakeKeys({ { 0.0, 0.0f }, { SecondKeyTime, SecondKeyValue } }) } });
}

static FAgentWidgetAnimationTrackState MaterialTrack(const TCHAR* Widget = ImageName, const TCHAR* Brush = ImageBrush, const TCHAR* Scalar = IntensityChannel)
{
	FAgentWidgetAnimationTrackState Track = MakeTrack(Widget, MaterialKind, NAME_None, { { Scalar, MakeKeys({ { 0.0, 2.0f } }) }, { TintRedChannel, MakeKeys({ { 0.0, 0.25f } }) } });
	Track.Brush.Add(Brush);
	return Track;
}

TEST_CLASS(WidgetAnimationStateApplier, "AgentEditorTools.Unit.WidgetAnimationState")
{
	TUniquePtr<FTestWidgetBlueprint> Fixture;

	BEFORE_EACH()
	{
		Fixture = MakeUnique<FTestWidgetBlueprint>();
	}

	AFTER_EACH()
	{
		Fixture.Reset();
	}

	FAgentWidgetAnimationState StateOf(TArray<FAgentWidgetAnimationTrackState> Tracks) const
	{
		return MakeState(*Fixture->Blueprint, AnimationName, Length, MoveTemp(Tracks));
	}

	void ExpectRejectedWithoutChange(const FAgentWidgetAnimationState& State, EAgentWidgetAnimationStateDiagnosticKind Kind)
	{
		const int32 AnimationCount = Fixture->Blueprint->Animations.Num();
		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, true);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result.Diagnostics, Kind)));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsFalse(Result.bSaved));
		ASSERT_THAT(AreEqual(AnimationCount, Fixture->Blueprint->Animations.Num()));
	}

	void ExpectJsonRejectedWithoutChange(const TCHAR* RangeJson)
	{
		const FString Json = FString::Printf(RangeStateFormat, *Fixture->Blueprint->GetPathName(), RangeJson);
		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::ApplyJson(Json, true);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::InvalidState)));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsNull(Fixture->FindAnimation(AnimationName)));
	}

	TRange<FFrameNumber> SectionRangeOf(const UWidgetAnimation& Animation, const TCHAR* Widget, const UClass* TrackClass) const
	{
		const UMovieSceneTrack* Track = FindWidgetTrack(Animation, Widget, TrackClass);
		check(Track && Track->GetAllSections().Num() == 1);
		return Track->GetAllSections()[0]->GetRange();
	}

	TEST_METHOD(WritesEveryKindWithKeysAndBindings)
	{
		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(StateOf({ OpacityTrack(), RenderTransformTrack({ ScaleXChannel }), ColorTrack(), MarginTrack(), MaterialTrack() }), true);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(Result.bCreated));
		ASSERT_THAT(IsTrue(Result.bWritten));
		ASSERT_THAT(IsTrue(Result.bSaved));
		ASSERT_THAT(AreEqual(EveryKindTrackCount, Result.Tracks));

		const UWidgetAnimation* Animation = Fixture->FindAnimation(AnimationName);
		ASSERT_THAT(IsNotNull(Animation));
		ASSERT_THAT(AreEqual(EveryKindWidgetCount, Animation->AnimationBindings.Num()));

		const UMovieSceneTrack* Opacity = FindWidgetTrack(*Animation, TextName, UMovieSceneFloatTrack::StaticClass());
		ASSERT_THAT(IsNotNull(Opacity));
		const FMovieSceneFloatChannel& OpacityChannel = CastChecked<UMovieSceneFloatSection>(Opacity->GetAllSections()[0])->GetChannel();
		ASSERT_THAT(AreEqual(2, OpacityChannel.GetNumKeys()));
		ASSERT_THAT(IsTrue(OpacityChannel.GetTimes()[1] == ExpectedTick(*Animation, SecondKeyTime)));
		ASSERT_THAT(IsNear(SecondKeyValue, OpacityChannel.GetValues()[1].Value, ValueTolerance));
		ASSERT_THAT(IsTrue(OpacityChannel.GetValues()[1].InterpMode == RCIM_Linear));

		ASSERT_THAT(IsNotNull(FindWidgetTrack(*Animation, TextName, UMovieScene2DTransformTrack::StaticClass())));
		ASSERT_THAT(IsNotNull(FindWidgetTrack(*Animation, TextName, UMovieSceneColorTrack::StaticClass())));

		const UMovieSceneTrack* Margin = FindWidgetTrack(*Animation, BorderName, UMovieSceneMarginTrack::StaticClass());
		ASSERT_THAT(IsNotNull(Margin));
		const UMovieSceneMarginSection* MarginSection = CastChecked<UMovieSceneMarginSection>(Margin->GetAllSections()[0]);
		ASSERT_THAT(AreEqual(2, MarginSection->LeftCurve.GetNumKeys()));
		ASSERT_THAT(AreEqual(0, MarginSection->TopCurve.GetNumKeys()));

		const UMovieSceneTrack* Material = FindWidgetTrack(*Animation, ImageName, UMovieSceneWidgetMaterialTrack::StaticClass());
		ASSERT_THAT(IsNotNull(Material));
		const UMovieSceneParameterSection* MaterialSection = CastChecked<UMovieSceneParameterSection>(Material->GetAllSections()[0]);
		ASSERT_THAT(AreEqual(1, MaterialSection->GetScalarParameterNamesAndCurves().Num()));
		ASSERT_THAT(AreEqual(FName(ScalarParameter), MaterialSection->GetScalarParameterNamesAndCurves()[0].ParameterName));
		ASSERT_THAT(AreEqual(1, MaterialSection->GetColorParameterNamesAndCurves().Num()));
		ASSERT_THAT(AreEqual(1, MaterialSection->GetColorParameterNamesAndCurves()[0].RedCurve.GetNumKeys()));
		ASSERT_THAT(AreEqual(0, MaterialSection->GetColorParameterNamesAndCurves()[0].GreenCurve.GetNumKeys()));
	}

	TEST_METHOD(RenderTransformMaskEnablesListedChannelsOnly)
	{
		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(StateOf({ RenderTransformTrack({ TranslationYChannel, RotationChannel }) }), true);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		const UMovieSceneTrack* Track = FindWidgetTrack(*Fixture->FindAnimation(AnimationName), TextName, UMovieScene2DTransformTrack::StaticClass());
		ASSERT_THAT(IsNotNull(Track));
		const EMovieScene2DTransformChannel Mask = CastChecked<UMovieScene2DTransformSection>(Track->GetAllSections()[0])->GetMask().GetChannels();
		ASSERT_THAT(IsTrue(Mask == (EMovieScene2DTransformChannel::TranslationY | EMovieScene2DTransformChannel::Rotation)));
	}

	TEST_METHOD(RewriteKeepsAnimationObjectAndDropsPreviousTracks)
	{
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(StateOf({ OpacityTrack(), MarginTrack() }), true).bSucceeded));
		const UWidgetAnimation* First = Fixture->FindAnimation(AnimationName);

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(StateOf({ ColorTrack() }), true);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsFalse(Result.bCreated));
		const UWidgetAnimation* Second = Fixture->FindAnimation(AnimationName);
		ASSERT_THAT(IsTrue(First == Second));
		ASSERT_THAT(AreEqual(1, Fixture->Blueprint->Animations.Num()));
		ASSERT_THAT(IsNull(FindWidgetTrack(*Second, TextName, UMovieSceneFloatTrack::StaticClass())));
		ASSERT_THAT(IsNull(FindWidgetTrack(*Second, BorderName, UMovieSceneMarginTrack::StaticClass())));
		ASSERT_THAT(IsNotNull(FindWidgetTrack(*Second, TextName, UMovieSceneColorTrack::StaticClass())));
		ASSERT_THAT(AreEqual(1, Second->AnimationBindings.Num()));
	}

	TEST_METHOD(CheckOnlyChangesNothing)
	{
		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(StateOf({ OpacityTrack() }), false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsFalse(Result.bCreated));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsFalse(Result.bSaved));
		ASSERT_THAT(AreEqual(0, Result.Tracks));
		ASSERT_THAT(IsNull(Fixture->FindAnimation(AnimationName)));
	}

	TEST_METHOD(MissingWidgetIsWidgetNotFound)
	{
		ExpectRejectedWithoutChange(StateOf({ OpacityTrack(MissingName) }), EAgentWidgetAnimationStateDiagnosticKind::WidgetNotFound);
	}

	TEST_METHOD(MissingPropertyIsPropertyNotFound)
	{
		ExpectRejectedWithoutChange(StateOf({ ColorTrack(MissingName) }), EAgentWidgetAnimationStateDiagnosticKind::PropertyNotFound);
	}

	TEST_METHOD(WrongPropertyTypeIsPropertyTypeMismatch)
	{
		ExpectRejectedWithoutChange(StateOf({ MarginTrack(TextName, ColorProperty) }), EAgentWidgetAnimationStateDiagnosticKind::PropertyTypeMismatch);
	}

	TEST_METHOD(BrushWithoutMaterialIsBrushMaterialNotFound)
	{
		ExpectRejectedWithoutChange(StateOf({ MaterialTrack(TextName, MissingName) }), EAgentWidgetAnimationStateDiagnosticKind::BrushMaterialNotFound);
	}

	TEST_METHOD(MissingParameterIsUnknownMaterialParameter)
	{
		ExpectRejectedWithoutChange(StateOf({ MaterialTrack(ImageName, ImageBrush, UnknownParameterChannel) }), EAgentWidgetAnimationStateDiagnosticKind::UnknownMaterialParameter);
	}

	TEST_METHOD(KeyAfterLengthIsKeyOutOfRange)
	{
		FAgentWidgetAnimationTrackState Track = OpacityTrack();
		Track.Channels.FindChecked(KeysChannel)[1].Time = OutOfRangeTime;
		ExpectRejectedWithoutChange(StateOf({ Track }), EAgentWidgetAnimationStateDiagnosticKind::KeyOutOfRange);
	}

	TEST_METHOD(SameTargetTwiceIsDuplicateTrack)
	{
		ExpectRejectedWithoutChange(StateOf({ OpacityTrack(), OpacityTrack() }), EAgentWidgetAnimationStateDiagnosticKind::DuplicateTrack);
	}

	TEST_METHOD(NonPositiveLengthIsInvalidState)
	{
		FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		State.Length = 0.0;
		ExpectRejectedWithoutChange(State, EAgentWidgetAnimationStateDiagnosticKind::InvalidState);
	}

	TEST_METHOD(NameOfWidgetIsInvalidAnimationName)
	{
		FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		State.Animation = TextName;
		ExpectRejectedWithoutChange(State, EAgentWidgetAnimationStateDiagnosticKind::InvalidAnimationName);
	}

	TEST_METHOD(MissingAnimationWithoutCreateIsAnimationNotFound)
	{
		FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		State.bCreate = false;
		ExpectRejectedWithoutChange(State, EAgentWidgetAnimationStateDiagnosticKind::AnimationNotFound);
	}

	TEST_METHOD(MaterialPathIsNotAWidgetBlueprint)
	{
		FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		State.WidgetBlueprint = Fixture->Material->GetPathName();
		ExpectRejectedWithoutChange(State, EAgentWidgetAnimationStateDiagnosticKind::NotAWidgetBlueprint);
	}

	TEST_METHOD(MissingAssetIsBlueprintNotFound)
	{
		FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		State.WidgetBlueprint = Fixture->PackageRoot + MissingBlueprintSuffix;
		ExpectRejectedWithoutChange(State, EAgentWidgetAnimationStateDiagnosticKind::BlueprintNotFound);
	}

	TEST_METHOD(ExistingUnsupportedTrackIsRejected)
	{
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(StateOf({ OpacityTrack() }), true).bSucceeded));
		UMovieSceneTrack* Track = FindWidgetTrack(*Fixture->FindAnimation(AnimationName), TextName, UMovieSceneFloatTrack::StaticClass());
		Track->AddSection(*Track->CreateNewSection());

		ExpectRejectedWithoutChange(StateOf({ OpacityTrack() }), EAgentWidgetAnimationStateDiagnosticKind::UnsupportedTrack);
		ASSERT_THAT(AreEqual(2, Track->GetAllSections().Num()));
	}

	TEST_METHOD(MissingBoundAnimationWarnsAndStillWrites)
	{
		const FTestWidgetBlueprint Bound(UAgentWidgetAnimationBoundTestWidget::StaticClass());

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(MakeState(*Bound.Blueprint, AnimationName, Length, { OpacityTrack() }), true);

		const int32 MissingCount = Result.Diagnostics.FilterByPredicate([](const FAgentWidgetAnimationStateDiagnostic& Diagnostic)
		{
			return Diagnostic.Kind == EAgentWidgetAnimationStateDiagnosticKind::MissingBoundAnimation;
		}).Num();
		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(Result.bWritten));
		ASSERT_THAT(AreEqual(1, MissingCount));
		ASSERT_THAT(IsNotNull(Bound.FindAnimation(AnimationName)));
	}

	TEST_METHOD(RangeSetsSectionRangeAndDefaultsToInfinite)
	{
		FAgentWidgetAnimationRange Closed;
		Closed.Start = RangeStart;
		Closed.End = RangeEnd;
		FAgentWidgetAnimationTrackState Color = ColorTrack();
		Color.Range.Emplace();
		Color.Range->Start = RangeStart;

		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(StateOf({ OpacityTrackWithRange(Closed), Color, MarginTrack() }), true).bSucceeded));

		const UWidgetAnimation& Animation = *Fixture->FindAnimation(AnimationName);
		const TRange<FFrameNumber> OpacityRange = SectionRangeOf(Animation, TextName, UMovieSceneFloatTrack::StaticClass());
		ASSERT_THAT(IsTrue(OpacityRange.GetLowerBound().IsInclusive()));
		ASSERT_THAT(IsTrue(OpacityRange.GetLowerBoundValue() == ExpectedTick(Animation, RangeStart)));
		ASSERT_THAT(IsTrue(OpacityRange.GetUpperBound().IsExclusive()));
		ASSERT_THAT(IsTrue(OpacityRange.GetUpperBoundValue() == ExpectedTick(Animation, RangeEnd)));

		const TRange<FFrameNumber> ColorRange = SectionRangeOf(Animation, TextName, UMovieSceneColorTrack::StaticClass());
		ASSERT_THAT(IsTrue(ColorRange.GetLowerBound().IsInclusive()));
		ASSERT_THAT(IsTrue(ColorRange.GetUpperBound().IsOpen()));

		const TRange<FFrameNumber> MarginRange = SectionRangeOf(Animation, BorderName, UMovieSceneMarginTrack::StaticClass());
		ASSERT_THAT(IsTrue(MarginRange.GetLowerBound().IsOpen()));
		ASSERT_THAT(IsTrue(MarginRange.GetUpperBound().IsOpen()));
	}

	TEST_METHOD(RangeFlagsFlipBoundaries)
	{
		FAgentWidgetAnimationRange Range;
		Range.Start = RangeStart;
		Range.End = RangeEnd;
		Range.bStartExclusive = true;
		Range.bEndInclusive = true;

		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(StateOf({ OpacityTrackWithRange(Range) }), true).bSucceeded));

		const TRange<FFrameNumber> SectionRange = SectionRangeOf(*Fixture->FindAnimation(AnimationName), TextName, UMovieSceneFloatTrack::StaticClass());
		ASSERT_THAT(IsTrue(SectionRange.GetLowerBound().IsExclusive()));
		ASSERT_THAT(IsTrue(SectionRange.GetUpperBound().IsInclusive()));
	}

	TEST_METHOD(EmptyRangeIsInvalidState)
	{
		ExpectJsonRejectedWithoutChange(EmptyRangeJson);
	}

	TEST_METHOD(FlagWithoutBoundIsInvalidState)
	{
		ExpectJsonRejectedWithoutChange(FlagWithoutBoundJson);
	}

	TEST_METHOD(RangeRoundingToOneTickIsInvalidState)
	{
		const double TickSeconds = 1.0 / GetDefault<UMovieScene>()->GetTickResolution().AsDecimal();
		FAgentWidgetAnimationRange Range;
		Range.Start = RangeStart;
		Range.End = RangeStart + QuarterTick * TickSeconds;

		ExpectRejectedWithoutChange(StateOf({ OpacityTrackWithRange(Range) }), EAgentWidgetAnimationStateDiagnosticKind::InvalidState);
	}

	UMovieScene* ApplyAndGetMovieScene(const FAgentWidgetAnimationState& State)
	{
		const FAgentWidgetAnimationStateResult First = FAgentWidgetAnimationStateApplier::Apply(State, true);
		const UWidgetAnimation* Animation = Fixture->FindAnimation(AnimationName);
		return First.bSaved && First.Diagnostics.IsEmpty() && Animation ? Animation->MovieScene.Get() : nullptr;
	}

	TEST_METHOD(SameInputTwiceIsUnchangedAndKeepsMovieScene)
	{
		const FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		const UMovieScene* Written = ApplyAndGetMovieScene(State);
		ASSERT_THAT(IsNotNull(Written));

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, true);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsFalse(Result.bSaved));
		ASSERT_THAT(IsTrue(Fixture->FindAnimation(AnimationName)->MovieScene == Written));
	}

	TEST_METHOD(ChangedInputRebuilds)
	{
		const UMovieScene* Written = ApplyAndGetMovieScene(StateOf({ OpacityTrack() }));
		ASSERT_THAT(IsNotNull(Written));

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(StateOf({ ColorTrack() }), true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsTrue(Result.bWritten));
		ASSERT_THAT(IsTrue(Result.bSaved));
		ASSERT_THAT(IsFalse(Fixture->FindAnimation(AnimationName)->MovieScene == Written));
	}

	TEST_METHOD(ForceRebuildsSameInput)
	{
		const FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		const UMovieScene* Written = ApplyAndGetMovieScene(State);
		ASSERT_THAT(IsNotNull(Written));

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, true, true);

		ASSERT_THAT(IsTrue(Result.bUnchanged));
		ASSERT_THAT(IsTrue(Result.bWritten));
		ASSERT_THAT(IsTrue(Result.bSaved));
		ASSERT_THAT(IsFalse(Fixture->FindAnimation(AnimationName)->MovieScene == Written));
	}

	TEST_METHOD(CheckOnlyReportsUnchangedAndKeepsMovieScene)
	{
		const FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		const UMovieScene* Written = ApplyAndGetMovieScene(State);
		ASSERT_THAT(IsNotNull(Written));

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, false);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(IsTrue(Result.bUnchanged));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsFalse(Result.bSaved));
		ASSERT_THAT(IsTrue(Fixture->FindAnimation(AnimationName)->MovieScene == Written));
	}

	TEST_METHOD(WriteWithWarningLeavesNoStamp)
	{
		const FTestWidgetBlueprint Bound(UAgentWidgetAnimationBoundTestWidget::StaticClass());
		const FAgentWidgetAnimationState State = MakeState(*Bound.Blueprint, AnimationName, Length, { OpacityTrack() });
		const FAgentWidgetAnimationStateResult First = FAgentWidgetAnimationStateApplier::Apply(State, true);
		ASSERT_THAT(IsTrue(First.bWritten));
		ASSERT_THAT(IsTrue(HasDiagnostic(First.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::MissingBoundAnimation)));

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsTrue(Result.bWritten));
	}

	TEST_METHOD(FailedSaveLeavesNoStamp)
	{
		const FAgentWidgetAnimationState State = StateOf({ OpacityTrack() });
		{
			const FAgentReadOnlyPackageFile ReadOnly(*TestRunner, *Fixture->Blueprint->GetPackage());
			const FAgentWidgetAnimationStateResult Failed = FAgentWidgetAnimationStateApplier::Apply(State, true);
			ASSERT_THAT(IsTrue(Failed.bWritten));
			ASSERT_THAT(IsFalse(Failed.bSaved));
			ASSERT_THAT(IsTrue(HasDiagnostic(Failed.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::SaveFailed)));
		}

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, true);

		ASSERT_THAT(IsFalse(Result.bUnchanged));
		ASSERT_THAT(IsTrue(Result.bWritten));
		ASSERT_THAT(IsTrue(Result.bSaved));
	}
};

}

#endif

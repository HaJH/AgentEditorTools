// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateApplier.h"
#include "AgentWidgetAnimationStateReader.h"
#include "AgentWidgetAnimationStateResult.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/WidgetAnimationBinding.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Components/Widget.h"
#include "CQTest.h"
#include "Curves/RichCurve.h"
#include "Evaluation/Blending/MovieSceneBlendType.h"
#include "Evaluation/MovieSceneCompletionMode.h"
#include "HAL/FileManager.h"
#include "Math/Range.h"
#include "Misc/Paths.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Templates/Function.h"
#include "Templates/UniquePtr.h"
#include "Tests/Support/AgentWidgetAnimationTestFixture.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "UObject/Class.h"

namespace WidgetAnimationStateUnsupportedValueTests
{

using namespace AgentWidgetAnimationTestFixture;

static constexpr TCHAR AnimationName[] = TEXT("Anim_UnsupportedValue");
static constexpr TCHAR OpacityKind[] = TEXT("opacity");
static constexpr TCHAR KeysChannel[] = TEXT("keys");
static constexpr TCHAR ReadFileName[] = TEXT("AgentWidgetAnimationUnsupportedValue");
static constexpr TCHAR ReadFileExtension[] = TEXT(".json");
static constexpr double Length = 0.4;
static constexpr double SecondKeyTime = 0.2;
static constexpr int32 ManualEaseTicks = 100;
static constexpr int32 ShiftedPlaybackStart = 1;

TEST_CLASS(WidgetAnimationStateUnsupportedValue, "AgentEditorTools.Unit.WidgetAnimationState")
{
	TUniquePtr<FTestWidgetBlueprint> Fixture;
	FString ReadFile;

	BEFORE_EACH()
	{
		Fixture = MakeUnique<FTestWidgetBlueprint>();
		ReadFile = FPaths::CreateTempFilename(*FPaths::ProjectIntermediateDir(), ReadFileName, ReadFileExtension);
	}

	AFTER_EACH()
	{
		IFileManager::Get().Delete(*ReadFile, false, false, true);
		Fixture.Reset();
	}

	FAgentWidgetAnimationState OpacityState() const
	{
		return MakeState(*Fixture->Blueprint, AnimationName, Length, { MakeTrack(TextName, OpacityKind, NAME_None, { { KeysChannel, MakeKeys({ { 0.0, 0.0f }, { SecondKeyTime, 1.0f } }) } }) });
	}

	static UMovieSceneFloatSection& OpacitySection(const UWidgetAnimation& Animation)
	{
		UMovieSceneTrack* Track = FindWidgetTrack(Animation, TextName, UMovieSceneFloatTrack::StaticClass());
		check(Track);
		return *CastChecked<UMovieSceneFloatSection>(Track->GetAllSections()[0]);
	}

	void ExpectRefusedAndWarned(TFunctionRef<void(UWidgetAnimation&)> Change)
	{
		const FAgentWidgetAnimationState State = OpacityState();
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(State, true).bSucceeded));
		UWidgetAnimation* Animation = Fixture->FindAnimation(AnimationName);
		ASSERT_THAT(IsNotNull(Animation));
		Change(*Animation);
		const UMovieScene* MovieSceneBefore = Animation->MovieScene;

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(State, true);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedValue)));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsFalse(Result.bSaved));
		ASSERT_THAT(IsTrue(Animation->MovieScene == MovieSceneBefore));

		const FAgentWidgetAnimationReadResult Read = FAgentWidgetAnimationStateReader::ReadToFile(Fixture->Blueprint->GetPathName(), AnimationName, ReadFile);

		ASSERT_THAT(IsTrue(Read.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Read.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedValue)));
	}

	TEST_METHOD(WeightedTangentIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			FMovieSceneFloatValue& Key = OpacitySection(Animation).GetChannel().GetData().GetValues()[0];
			Key.Tangent.TangentWeightMode = RCTWM_WeightedBoth;
		});
	}

	TEST_METHOD(InterpModeNoneIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			FMovieSceneFloatValue& Key = OpacitySection(Animation).GetChannel().GetData().GetValues()[0];
			Key.InterpMode = RCIM_None;
		});
	}

	TEST_METHOD(PreInfinityExtrapolationIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			OpacitySection(Animation).GetChannel().PreInfinityExtrap = RCCE_Cycle;
		});
	}

	TEST_METHOD(PostInfinityExtrapolationIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			OpacitySection(Animation).GetChannel().PostInfinityExtrap = RCCE_Linear;
		});
	}

	TEST_METHOD(BlendTypeIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			UMovieSceneFloatSection& Section = OpacitySection(Animation);
			const bool bAdditive = Section.GetBlendType().IsValid() && Section.GetBlendType().Get() == EMovieSceneBlendType::Additive;
			Section.SetBlendType(bAdditive ? EMovieSceneBlendType::Relative : EMovieSceneBlendType::Additive);
		});
	}

	TEST_METHOD(EaseInIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			UMovieSceneFloatSection& Section = OpacitySection(Animation);
			Section.Easing.bManualEaseIn = true;
			Section.Easing.ManualEaseInDuration = Section.Easing.GetEaseInDuration() + ManualEaseTicks;
		});
	}

	TEST_METHOD(EaseOutIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			UMovieSceneFloatSection& Section = OpacitySection(Animation);
			Section.Easing.bManualEaseOut = true;
			Section.Easing.ManualEaseOutDuration = Section.Easing.GetEaseOutDuration() + ManualEaseTicks;
		});
	}

	TEST_METHOD(CompletionModeIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			UMovieSceneFloatSection& Section = OpacitySection(Animation);
			const bool bKeepState = Section.EvalOptions.CompletionMode == EMovieSceneCompletionMode::KeepState;
			Section.EvalOptions.CompletionMode = bKeepState ? EMovieSceneCompletionMode::RestoreState : EMovieSceneCompletionMode::KeepState;
		});
	}

	TEST_METHOD(PlaybackStartAfterZeroIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			const TRange<FFrameNumber> Playback = Animation.MovieScene->GetPlaybackRange();
			Animation.MovieScene->SetPlaybackRange(TRange<FFrameNumber>(FFrameNumber(ShiftedPlaybackStart), Playback.GetUpperBoundValue()));
		});
	}

	TEST_METHOD(DynamicBindingIsUnsupportedValue)
	{
		ExpectRefusedAndWarned([](UWidgetAnimation& Animation)
		{
			UFunction* Function = UWidget::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UWidget, SetRenderOpacity));
			check(Function);
			Animation.AnimationBindings[0].DynamicBinding.Function = Function;
		});
	}
};

}

#endif

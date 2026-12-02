// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateApplier.h"
#include "AgentWidgetAnimationStateReader.h"
#include "AgentWidgetAnimationStateResult.h"
#include "Animation/MovieSceneMarginTrack.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/WidgetAnimationBinding.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "CQTest.h"
#include "HAL/FileManager.h"
#include "Math/Range.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Templates/UniquePtr.h"
#include "Tests/Support/AgentWidgetAnimationTestFixture.h"
#include "UObject/Package.h"

namespace WidgetAnimationStateRoundTripTests
{

using namespace AgentWidgetAnimationTestFixture;

static constexpr TCHAR AnimationName[] = TEXT("Anim_RoundTrip");
static constexpr TCHAR OpacityKind[] = TEXT("opacity");
static constexpr TCHAR RenderTransformKind[] = TEXT("renderTransform");
static constexpr TCHAR ColorKind[] = TEXT("color");
static constexpr TCHAR MarginKind[] = TEXT("margin");
static constexpr TCHAR MaterialKind[] = TEXT("materialParameter");
static constexpr TCHAR KeysChannel[] = TEXT("keys");
static constexpr TCHAR TranslationXChannel[] = TEXT("translationX");
static constexpr TCHAR ScaleYChannel[] = TEXT("scaleY");
static constexpr TCHAR RedChannel[] = TEXT("r");
static constexpr TCHAR GreenChannel[] = TEXT("g");
static constexpr TCHAR BlueChannel[] = TEXT("b");
static constexpr TCHAR AlphaChannel[] = TEXT("a");
static constexpr TCHAR LeftChannel[] = TEXT("left");
static constexpr TCHAR BottomChannel[] = TEXT("bottom");
static constexpr TCHAR IntensityChannel[] = TEXT("scalar:Intensity");
static constexpr TCHAR TintRedChannel[] = TEXT("color:Tint.r");
static constexpr TCHAR TintAlphaChannel[] = TEXT("color:Tint.a");
static constexpr TCHAR TextColorProperty[] = TEXT("ColorAndOpacity");
static constexpr TCHAR BorderColorProperty[] = TEXT("BrushColor");
static constexpr TCHAR MarginProperty[] = TEXT("Padding");
static constexpr TCHAR ImageBrush[] = TEXT("Brush");
static constexpr TCHAR ReadFileName[] = TEXT("AgentWidgetAnimationRoundTrip");
static constexpr TCHAR ReadFileExtension[] = TEXT(".json");
static constexpr TCHAR SnapshotKeyFormat[] = TEXT("%s/%s/%s");
static constexpr double Length = 0.4;
static constexpr double KeyTimes[] = { 0.0, 0.1, 0.2, 0.3 };
static constexpr double Tangent = 0.5;
static constexpr float ValueStep = 0.25f;
static constexpr double RangeStart = 0.1;
static constexpr double RangeEnd = 0.3;
static constexpr double OpenEndStart = 0.05;
static constexpr double OpenStartEnd = 0.35;
static constexpr double PointTime = 0.2;
static constexpr int32 RoundTripTrackCount = 7;

static TArray<FAgentWidgetAnimationKey> RoundTripKeys(float Base)
{
	TArray<FAgentWidgetAnimationKey> Keys;
	FAgentWidgetAnimationKey& User = Keys.AddDefaulted_GetRef();
	User.Time = KeyTimes[0];
	User.Value = Base;
	User.TangentMode = EAgentWidgetAnimationTangentMode::User;
	User.ArriveTangent = Tangent;
	User.LeaveTangent = Tangent;

	FAgentWidgetAnimationKey& Linear = Keys.AddDefaulted_GetRef();
	Linear.Time = KeyTimes[1];
	Linear.Value = Base + ValueStep;
	Linear.Interp = EAgentWidgetAnimationInterp::Linear;

	FAgentWidgetAnimationKey& Constant = Keys.AddDefaulted_GetRef();
	Constant.Time = KeyTimes[2];
	Constant.Value = Base - ValueStep;
	Constant.Interp = EAgentWidgetAnimationInterp::Constant;

	FAgentWidgetAnimationKey& Break = Keys.AddDefaulted_GetRef();
	Break.Time = KeyTimes[3];
	Break.Value = Base;
	Break.TangentMode = EAgentWidgetAnimationTangentMode::Break;
	Break.ArriveTangent = Tangent;
	Break.LeaveTangent = -Tangent;
	return Keys;
}

static FAgentWidgetAnimationRange MakeRange(TOptional<double> Start, TOptional<double> End, bool bStartExclusive, bool bEndInclusive)
{
	FAgentWidgetAnimationRange Range;
	Range.Start = Start;
	Range.End = End;
	Range.bStartExclusive = bStartExclusive;
	Range.bEndInclusive = bEndInclusive;
	return Range;
}

static FAgentWidgetAnimationTrackState WithRange(FAgentWidgetAnimationTrackState Track, const FAgentWidgetAnimationRange& Range)
{
	Track.Range = Range;
	return Track;
}

static TArray<FAgentWidgetAnimationTrackState> RoundTripTracks()
{
	FAgentWidgetAnimationTrackState Material = MakeTrack(ImageName, MaterialKind, NAME_None, { { IntensityChannel, RoundTripKeys(2.0f) }, { TintRedChannel, RoundTripKeys(0.5f) }, { TintAlphaChannel, RoundTripKeys(1.0f) } });
	Material.Brush.Add(ImageBrush);

	return {
		MakeTrack(BlueprintName, OpacityKind, NAME_None, { { KeysChannel, RoundTripKeys(1.0f) } }),
		WithRange(MakeTrack(TextName, OpacityKind, NAME_None, { { KeysChannel, RoundTripKeys(0.5f) } }), MakeRange(RangeStart, RangeEnd, false, false)),
		WithRange(MakeTrack(TextName, RenderTransformKind, NAME_None, { { TranslationXChannel, RoundTripKeys(10.0f) }, { ScaleYChannel, RoundTripKeys(1.0f) } }), MakeRange(RangeStart, RangeEnd, false, true)),
		WithRange(MakeTrack(TextName, ColorKind, TextColorProperty, { { RedChannel, RoundTripKeys(0.1f) }, { GreenChannel, RoundTripKeys(0.2f) }, { BlueChannel, RoundTripKeys(0.3f) }, { AlphaChannel, RoundTripKeys(1.0f) } }), MakeRange(RangeStart, RangeEnd, true, false)),
		WithRange(MakeTrack(BorderName, MarginKind, MarginProperty, { { LeftChannel, RoundTripKeys(4.0f) }, { BottomChannel, RoundTripKeys(8.0f) } }), MakeRange(OpenEndStart, {}, false, false)),
		WithRange(MakeTrack(BorderName, ColorKind, BorderColorProperty, { { AlphaChannel, RoundTripKeys(0.75f) } }), MakeRange({}, OpenStartEnd, false, false)),
		WithRange(MoveTemp(Material), MakeRange(PointTime, PointTime, false, true))
	};
}

struct FTrackSnapshot
{
	TRange<FFrameNumber> Range;
	TArray<TArray<FFrameNumber>> ChannelTimes;
};

static TMap<FString, FTrackSnapshot> SnapshotMovieScene(const UWidgetAnimation& Animation)
{
	TMap<FString, FTrackSnapshot> Snapshot;
	const UMovieScene* MovieScene = Animation.MovieScene;
	for (const FMovieSceneBinding& Binding : MovieScene->GetBindings())
	{
		const FWidgetAnimationBinding* WidgetBinding = Animation.AnimationBindings.FindByPredicate([&Binding](const FWidgetAnimationBinding& Candidate)
		{
			return Candidate.AnimationGuid == Binding.GetObjectGuid();
		});
		check(WidgetBinding);
		for (const UMovieSceneTrack* Track : Binding.GetTracks())
		{
			const UMovieSceneSection* Section = Track->GetAllSections()[0];
			FTrackSnapshot& Entry = Snapshot.Add(FString::Printf(SnapshotKeyFormat, *WidgetBinding->WidgetName.ToString(), *Track->GetClass()->GetName(), *Track->GetTrackName().ToString()));
			Entry.Range = Section->GetRange();
			for (const FMovieSceneFloatChannel* Channel : Section->GetChannelProxy().GetChannels<FMovieSceneFloatChannel>())
			{
				Entry.ChannelTimes.Emplace(Channel->GetTimes());
			}
		}
	}
	return Snapshot;
}

static bool SnapshotsMatch(const TMap<FString, FTrackSnapshot>& A, const TMap<FString, FTrackSnapshot>& B)
{
	if (A.Num() != B.Num())
	{
		return false;
	}
	for (const auto& Entry : A)
	{
		const FTrackSnapshot* Other = B.Find(Entry.Key);
		if (!Other || Other->Range != Entry.Value.Range || Other->ChannelTimes != Entry.Value.ChannelTimes)
		{
			return false;
		}
	}
	return true;
}

TEST_CLASS(WidgetAnimationStateRoundTrip, "AgentEditorTools.Unit.WidgetAnimationState")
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

	FAgentWidgetAnimationState WrittenState() const
	{
		return MakeState(*Fixture->Blueprint, AnimationName, Length, RoundTripTracks());
	}

	TEST_METHOD(WriteThenReadGivesWrittenState)
	{
		const FAgentWidgetAnimationState Written = WrittenState();
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(Written, true).bSucceeded));

		FAgentWidgetAnimationState Read;
		TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;
		FAgentWidgetAnimationStateReader::Read(*Fixture->Blueprint, *Fixture->FindAnimation(AnimationName), Read, Diagnostics);

		ASSERT_THAT(IsTrue(Diagnostics.IsEmpty()));
		ASSERT_THAT(IsFalse(Read.bCreate));
		ASSERT_THAT(IsTrue(Read.Label.IsEmpty()));
		ASSERT_THAT(AreEqual(RoundTripTrackCount, Read.Tracks.Num()));
		ASSERT_THAT(IsTrue(StatesMatch(Written, Read)));
	}

	TEST_METHOD(RewritingReadFileKeepsTicksAndRanges)
	{
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(WrittenState(), true).bSucceeded));
		const UWidgetAnimation* Animation = Fixture->FindAnimation(AnimationName);
		const TMap<FString, FTrackSnapshot> Before = SnapshotMovieScene(*Animation);

		const FAgentWidgetAnimationReadResult ReadResult = FAgentWidgetAnimationStateReader::ReadToFile(Fixture->Blueprint->GetPathName(), AnimationName, ReadFile);
		ASSERT_THAT(IsTrue(ReadResult.bSucceeded));
		const FAgentWidgetAnimationStateResult Rewrite = FAgentWidgetAnimationStateApplier::ApplyFile(ReadFile, true);

		ASSERT_THAT(IsTrue(Rewrite.bSucceeded));
		ASSERT_THAT(IsTrue(Rewrite.bWritten));
		ASSERT_THAT(IsTrue(SnapshotsMatch(Before, SnapshotMovieScene(*Animation))));
	}

	TEST_METHOD(ReadLeavesPackageUnmodified)
	{
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(WrittenState(), true).bSaved));
		UPackage* Package = Fixture->Blueprint->GetPackage();
		Package->SetDirtyFlag(false);

		const FAgentWidgetAnimationReadResult Result = FAgentWidgetAnimationStateReader::ReadToFile(Fixture->Blueprint->GetPathName(), AnimationName, ReadFile);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(AreEqual(RoundTripTrackCount, Result.Tracks));
		ASSERT_THAT(IsTrue(IFileManager::Get().FileExists(*ReadFile)));
		ASSERT_THAT(IsFalse(Package->IsDirty()));
	}

	TEST_METHOD(ReadWarnsOfUnsupportedTrackAndRewriteRefuses)
	{
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(WrittenState(), true).bSucceeded));
		UMovieSceneTrack* Margin = FindWidgetTrack(*Fixture->FindAnimation(AnimationName), BorderName, UMovieSceneMarginTrack::StaticClass());
		Margin->AddSection(*Margin->CreateNewSection());

		const FAgentWidgetAnimationReadResult ReadResult = FAgentWidgetAnimationStateReader::ReadToFile(Fixture->Blueprint->GetPathName(), AnimationName, ReadFile);
		ASSERT_THAT(IsTrue(ReadResult.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(ReadResult.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedTrack)));
		ASSERT_THAT(AreEqual(RoundTripTrackCount - 1, ReadResult.Tracks));

		const FAgentWidgetAnimationStateResult Rewrite = FAgentWidgetAnimationStateApplier::ApplyFile(ReadFile, true);
		ASSERT_THAT(IsFalse(Rewrite.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Rewrite.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedTrack)));
		ASSERT_THAT(IsFalse(Rewrite.bWritten));
	}
};

}

#endif

// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateApplier.h"
#include "AgentWidgetAnimationStateReader.h"
#include "AgentWidgetAnimationStateResult.h"
#include "AgentWidgetAnimationTrackKind.h"
#include "Animation/WidgetAnimation.h"
#include "CQTest.h"
#include "Templates/UniquePtr.h"
#include "Tests/Support/AgentWidgetAnimationTestFixture.h"

namespace WidgetAnimationTrackKindContractTests
{

using namespace AgentWidgetAnimationTestFixture;

static constexpr TCHAR AnimationName[] = TEXT("Anim_Contract");
static constexpr double Length = 0.4;

TEST_CLASS(WidgetAnimationTrackKindContract, "AgentEditorTools.Unit.WidgetAnimationState")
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

	TEST_METHOD(KindNamesAreUnique)
	{
		TSet<FString> Names;
		for (const FAgentWidgetAnimationTrackKind* Kind : AgentWidgetAnimationTrackKinds::All())
		{
			bool bAlreadyListed = false;
			Names.Add(Kind->Kind(), &bAlreadyListed);
			ASSERT_THAT(IsFalse(bAlreadyListed));
		}
	}

	TEST_METHOD(EverySampleRoundTripsAndIsRecognizedByItsKindOnly)
	{
		for (const FAgentWidgetAnimationTrackKind* Kind : AgentWidgetAnimationTrackKinds::All())
		{
			FAgentWidgetAnimationTrackState Sample = Kind->MakeSample();
			Sample.Widget = BorderName;
			const FAgentWidgetAnimationState Written = MakeState(*Fixture->Blueprint, AnimationName, Length, { Sample });

			const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(Written, true);
			ASSERT_THAT(IsTrue(Result.bSucceeded));
			ASSERT_THAT(IsTrue(Result.bWritten));

			const UWidgetAnimation* Animation = Fixture->FindAnimation(AnimationName);
			const TArray<FAgentWidgetAnimationTrackEntry> Entries = AgentWidgetAnimationTrackKindUtils::CollectAnimationTracks(*Fixture->Blueprint, *Animation);
			ASSERT_THAT(AreEqual(1, Entries.Num()));
			for (const FAgentWidgetAnimationTrackKind* Other : AgentWidgetAnimationTrackKinds::All())
			{
				ASSERT_THAT(AreEqual(Other == Kind, Other->Recognizes(*Entries[0].Track)));
			}

			FAgentWidgetAnimationState Read;
			TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;
			FAgentWidgetAnimationStateReader::Read(*Fixture->Blueprint, *Animation, Read, Diagnostics);
			ASSERT_THAT(IsTrue(Diagnostics.IsEmpty()));
			ASSERT_THAT(IsTrue(StatesMatch(Written, Read)));
		}
	}
};

}

#endif

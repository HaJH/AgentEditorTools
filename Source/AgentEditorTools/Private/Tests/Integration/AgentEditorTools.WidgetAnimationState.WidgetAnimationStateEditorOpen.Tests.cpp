// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateApplier.h"
#include "AgentWidgetAnimationStateReader.h"
#include "AgentWidgetAnimationStateResult.h"
#include "CQTest.h"
#include "Editor.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Templates/UniquePtr.h"
#include "Tests/Support/AgentFakeAssetEditor.h"
#include "Tests/Support/AgentWidgetAnimationTestFixture.h"

namespace WidgetAnimationStateEditorOpenTests
{

using AgentFakeAssetEditor::FFakeAssetEditor;
using namespace AgentWidgetAnimationTestFixture;

static constexpr TCHAR AnimationName[] = TEXT("Anim_EditorOpen");
static constexpr TCHAR OpacityKind[] = TEXT("opacity");
static constexpr TCHAR KeysChannel[] = TEXT("keys");
static constexpr TCHAR ReadFileName[] = TEXT("AgentWidgetAnimationEditorOpen");
static constexpr TCHAR ReadFileExtension[] = TEXT(".json");
static constexpr double Length = 0.4;

TEST_CLASS(WidgetAnimationStateEditorOpen, "AgentEditorTools.Integration.WidgetAnimationState")
{
	TUniquePtr<FTestWidgetBlueprint> Fixture;
	UAssetEditorSubsystem* AssetEditors = nullptr;
	FFakeAssetEditor FakeEditor;
	bool bFakeEditorOpen = false;
	FString ReadFile;

	BEFORE_EACH()
	{
		ASSERT_THAT(IsNotNull(GEditor));
		AssetEditors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
		ASSERT_THAT(IsNotNull(AssetEditors));
		Fixture = MakeUnique<FTestWidgetBlueprint>();
		ReadFile = FPaths::CreateTempFilename(*FPaths::ProjectIntermediateDir(), ReadFileName, ReadFileExtension);
	}

	AFTER_EACH()
	{
		if (bFakeEditorOpen)
		{
			AssetEditors->NotifyEditorClosed(&FakeEditor);
			bFakeEditorOpen = false;
		}
		IFileManager::Get().Delete(*ReadFile, false, false, true);
		Fixture.Reset();
	}

	FAgentWidgetAnimationState OpacityState() const
	{
		return MakeState(*Fixture->Blueprint, AnimationName, Length, { MakeTrack(TextName, OpacityKind, NAME_None, { { KeysChannel, MakeKeys({ { 0.0, 1.0f } }) } }) });
	}

	void OpenFakeEditor()
	{
		AssetEditors->NotifyAssetOpened(Fixture->Blueprint, &FakeEditor);
		bFakeEditorOpen = true;
	}

	TEST_METHOD(OpenEditorRejectsStateWithoutChange)
	{
		OpenFakeEditor();

		const FAgentWidgetAnimationStateResult Result = FAgentWidgetAnimationStateApplier::Apply(OpacityState(), true);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(HasDiagnostic(Result.Diagnostics, EAgentWidgetAnimationStateDiagnosticKind::EditorOpen)));
		ASSERT_THAT(IsFalse(Result.bWritten));
		ASSERT_THAT(IsNull(Fixture->FindAnimation(AnimationName)));
	}

	TEST_METHOD(OpenEditorStillReads)
	{
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationStateApplier::Apply(OpacityState(), true).bSucceeded));
		OpenFakeEditor();

		const FAgentWidgetAnimationReadResult Result = FAgentWidgetAnimationStateReader::ReadToFile(Fixture->Blueprint->GetPathName(), AnimationName, ReadFile);

		ASSERT_THAT(IsTrue(Result.bSucceeded));
		ASSERT_THAT(AreEqual(1, Result.Tracks));
	}
};

}

#endif

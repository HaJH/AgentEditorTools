// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentGraphImporter.h"
#include "AgentGraphImportResult.h"
#include "CQTest.h"
#include "EdGraph/EdGraphNode.h"
#include "Editor.h"
#include "NiagaraScript.h"
#include "NiagaraSystem.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Tests/Support/AgentFakeAssetEditor.h"
#include "Tests/Support/AgentGraphImportT3D.h"
#include "Tests/Support/AgentNiagaraGraphImportFixture.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace AgentNiagaraGraphImportEditorOpenTests
{

using AgentFakeAssetEditor::FFakeAssetEditor;

TEST_CLASS(AgentNiagaraGraphImporterEditorOpen, "AgentEditorTools.Integration.GraphImport")
{
	TStrongObjectPtr<UNiagaraSystem> System;
	UAssetEditorSubsystem* AssetEditors = nullptr;
	FFakeAssetEditor FakeEditor;
	bool bFakeEditorOpen = false;

	BEFORE_EACH()
	{
		ASSERT_THAT(IsNotNull(GEditor));
		AssetEditors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
		ASSERT_THAT(IsNotNull(AssetEditors));
		System.Reset(AgentNiagaraGraphImportFixture::DuplicateEngineObject<UNiagaraSystem>(AgentNiagaraGraphImportFixture::TemplateSystemPath, GetTransientPackage()));
		ASSERT_THAT(IsNotNull(System.Get()));
	}

	AFTER_EACH()
	{
		if (bFakeEditorOpen)
		{
			AssetEditors->NotifyEditorClosed(&FakeEditor);
			bFakeEditorOpen = false;
		}
		AgentNiagaraGraphImportFixture::Discard(System.Get());
		System.Reset();
	}

	TEST_METHOD(OpenSystemEditorRejectsScratchPadImportWithoutChange)
	{
		using namespace AgentNiagaraGraphImportFixture;
		UNiagaraScript* ScratchModule = AddScratchModule(*System);
		ASSERT_THAT(IsNotNull(ScratchModule));
		const FString Text = ModuleValueText(*ScratchModule);
		const TSet<UEdGraphNode*> PreviousNodes = NodesOf(*ScratchModule);
		AssetEditors->NotifyAssetOpened(System.Get(), &FakeEditor);
		bFakeEditorOpen = true;

		const FAgentGraphImportResult Result = FAgentGraphImporter::Import(ScratchModule, Text, true, false);

		ASSERT_THAT(IsFalse(Result.bSucceeded));
		ASSERT_THAT(IsTrue(AgentGraphImportT3D::HasDiagnostic(Result, EAgentGraphImportDiagnosticKind::EditorOpen)));
		ASSERT_THAT(IsTrue(HoldsExactly(*ScratchModule, PreviousNodes)));
	}
};

}

#endif

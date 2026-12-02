// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateResult.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/WidgetAnimationBinding.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "CoreMinimal.h"
#include "Engine/Blueprint.h"
#include "HAL/FileManager.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/Guid.h"
#include "Misc/PackageName.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieSceneTrack.h"
#include "Templates/SubclassOf.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectHash.h"
#include "WidgetBlueprint.h"

namespace AgentWidgetAnimationTestFixture
{

static constexpr TCHAR TestPackageRoot[] = TEXT("/Temp/AgentWidgetAnimationStateTests");
static constexpr TCHAR PackagePathSeparator[] = TEXT("/");
static constexpr TCHAR BlueprintName[] = TEXT("WBP_AnimationStateTest");
static constexpr TCHAR MaterialName[] = TEXT("M_AnimationStateTest");
static constexpr TCHAR RootPanelName[] = TEXT("Root");
static constexpr TCHAR TextName[] = TEXT("Text_Amount");
static constexpr TCHAR ImageName[] = TEXT("Image_Glow");
static constexpr TCHAR BorderName[] = TEXT("Border_Frame");
static constexpr TCHAR ScalarParameter[] = TEXT("Intensity");
static constexpr TCHAR VectorParameter[] = TEXT("Tint");
static constexpr double TimeTolerance = 1.0e-6;
static constexpr double TangentTolerance = 1.0e-4;
static constexpr float ValueTolerance = 1.0e-5f;

class FTestWidgetBlueprint
{
public:
	explicit FTestWidgetBlueprint(TSubclassOf<UUserWidget> ParentClass = UUserWidget::StaticClass())
		: PackageRoot(FString(TestPackageRoot) + PackagePathSeparator + FGuid::NewGuid().ToString())
	{
		UPackage* MaterialPackage = CreatePackage(*(PackageRoot + PackagePathSeparator + MaterialName));
		Material = NewObject<UMaterial>(MaterialPackage, MaterialName, RF_Public | RF_Standalone);
		UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionScalarParameter::StaticClass())->SetParameterName(ScalarParameter);
		UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass())->SetParameterName(VectorParameter);
		Material->UpdateCachedExpressionData();

		UPackage* BlueprintPackage = CreatePackage(*(PackageRoot + PackagePathSeparator + BlueprintName));
		Blueprint = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(ParentClass, BlueprintPackage, BlueprintName, BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));

		UWidgetTree* Tree = Blueprint->WidgetTree;
		UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), RootPanelName);
		Tree->RootWidget = Root;
		Root->AddChild(Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TextName));
		UImage* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass(), ImageName);
		Image->SetBrushFromMaterial(Material);
		Root->AddChild(Image);
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), BorderName);
		Border->SetBrushFromMaterial(Material);
		Root->AddChild(Border);

		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection);
	}

	~FTestWidgetBlueprint()
	{
		for (UObject* Asset : TArray<UObject*>{ Blueprint, Material })
		{
			ForEachObjectWithPackage(Asset->GetPackage(), [](UObject* Object)
			{
				Object->ClearFlags(RF_Public | RF_Standalone);
				return true;
			});
			Asset->MarkAsGarbage();
		}

		FString Directory;
		if (FPackageName::TryConvertLongPackageNameToFilename(PackageRoot, Directory))
		{
			IFileManager::Get().DeleteDirectory(*Directory, false, true);
		}
	}

	FTestWidgetBlueprint(const FTestWidgetBlueprint&) = delete;
	FTestWidgetBlueprint& operator=(const FTestWidgetBlueprint&) = delete;
	FTestWidgetBlueprint(FTestWidgetBlueprint&&) = delete;
	FTestWidgetBlueprint& operator=(FTestWidgetBlueprint&&) = delete;

	UWidgetAnimation* FindAnimation(const TCHAR* Name) const
	{
		for (UWidgetAnimation* Animation : Blueprint->Animations)
		{
			if (Animation && Animation->GetFName() == FName(Name))
			{
				return Animation;
			}
		}
		return nullptr;
	}

	FString PackageRoot;
	UWidgetBlueprint* Blueprint = nullptr;
	UMaterial* Material = nullptr;
};

struct FTimeValue
{
	double Time = 0.0;
	float Value = 0.0f;
};

inline TArray<FAgentWidgetAnimationKey> MakeKeys(std::initializer_list<FTimeValue> TimesAndValues, EAgentWidgetAnimationInterp Interp = EAgentWidgetAnimationInterp::Linear)
{
	TArray<FAgentWidgetAnimationKey> Keys;
	for (const FTimeValue& TimeAndValue : TimesAndValues)
	{
		FAgentWidgetAnimationKey& Key = Keys.AddDefaulted_GetRef();
		Key.Time = TimeAndValue.Time;
		Key.Value = TimeAndValue.Value;
		Key.Interp = Interp;
	}
	return Keys;
}

inline FAgentWidgetAnimationTrackState MakeTrack(const TCHAR* Widget, const TCHAR* Kind, FName Property, TMap<FString, TArray<FAgentWidgetAnimationKey>> Channels)
{
	FAgentWidgetAnimationTrackState Track;
	Track.Widget = Widget;
	Track.Kind = Kind;
	Track.Property = Property;
	Track.Channels = MoveTemp(Channels);
	return Track;
}

inline FAgentWidgetAnimationState MakeState(const UWidgetBlueprint& Blueprint, const TCHAR* Animation, double Length, TArray<FAgentWidgetAnimationTrackState> Tracks)
{
	static constexpr double DisplayRate = 30.0;

	FAgentWidgetAnimationState State;
	State.WidgetBlueprint = Blueprint.GetPathName();
	State.Animation = Animation;
	State.bCreate = true;
	State.DisplayRate = DisplayRate;
	State.Length = Length;
	State.Tracks = MoveTemp(Tracks);
	return State;
}

inline bool HasDiagnostic(const TArray<FAgentWidgetAnimationStateDiagnostic>& Diagnostics, EAgentWidgetAnimationStateDiagnosticKind Kind)
{
	return Diagnostics.ContainsByPredicate([Kind](const FAgentWidgetAnimationStateDiagnostic& Diagnostic)
	{
		return Diagnostic.Kind == Kind;
	});
}

inline UMovieSceneTrack* FindWidgetTrack(const UWidgetAnimation& Animation, FName Widget, const UClass* TrackClass)
{
	const UMovieScene* MovieScene = Animation.MovieScene;
	for (const FWidgetAnimationBinding& WidgetBinding : Animation.AnimationBindings)
	{
		if (WidgetBinding.WidgetName != Widget)
		{
			continue;
		}
		for (const FMovieSceneBinding& Binding : MovieScene->GetBindings())
		{
			if (Binding.GetObjectGuid() != WidgetBinding.AnimationGuid)
			{
				continue;
			}
			for (UMovieSceneTrack* Track : Binding.GetTracks())
			{
				if (Track->GetClass() == TrackClass)
				{
					return Track;
				}
			}
		}
	}
	return nullptr;
}

inline FFrameNumber ExpectedTick(const UWidgetAnimation& Animation, double Seconds)
{
	return FFrameNumber(FMath::RoundToInt32(Seconds * Animation.MovieScene->GetTickResolution().AsDecimal()));
}

inline bool KeysMatch(const TArray<FAgentWidgetAnimationKey>& Expected, const TArray<FAgentWidgetAnimationKey>& Actual)
{
	if (Expected.Num() != Actual.Num())
	{
		return false;
	}
	for (int32 Index = 0; Index < Expected.Num(); ++Index)
	{
		const FAgentWidgetAnimationKey& A = Expected[Index];
		const FAgentWidgetAnimationKey& B = Actual[Index];
		const bool bCubic = A.Interp == EAgentWidgetAnimationInterp::Cubic;
		if (!FMath::IsNearlyEqual(A.Time, B.Time, TimeTolerance)
			|| !FMath::IsNearlyEqual(A.Value, B.Value, ValueTolerance)
			|| A.Interp != B.Interp
			|| (bCubic && A.TangentMode != B.TangentMode)
			|| (bCubic && !FMath::IsNearlyEqual(A.ArriveTangent, B.ArriveTangent, TangentTolerance))
			|| (bCubic && !FMath::IsNearlyEqual(A.LeaveTangent, B.LeaveTangent, TangentTolerance)))
		{
			return false;
		}
	}
	return true;
}

inline bool OptionalTimesMatch(const TOptional<double>& A, const TOptional<double>& B)
{
	return A.IsSet() == B.IsSet() && (!A.IsSet() || FMath::IsNearlyEqual(*A, *B, TimeTolerance));
}

inline bool RangesMatch(const TOptional<FAgentWidgetAnimationRange>& A, const TOptional<FAgentWidgetAnimationRange>& B)
{
	if (A.IsSet() != B.IsSet())
	{
		return false;
	}
	return !A.IsSet()
		|| (OptionalTimesMatch(A->Start, B->Start) && OptionalTimesMatch(A->End, B->End)
			&& A->bStartExclusive == B->bStartExclusive && A->bEndInclusive == B->bEndInclusive);
}

inline bool TracksMatch(const FAgentWidgetAnimationTrackState& A, const FAgentWidgetAnimationTrackState& B)
{
	if (A.Widget != B.Widget || A.Kind != B.Kind || A.Property != B.Property || A.Brush != B.Brush || !RangesMatch(A.Range, B.Range) || A.Channels.Num() != B.Channels.Num())
	{
		return false;
	}
	for (const auto& Channel : A.Channels)
	{
		const TArray<FAgentWidgetAnimationKey>* Other = B.Channels.Find(Channel.Key);
		if (!Other || !KeysMatch(Channel.Value, *Other))
		{
			return false;
		}
	}
	return true;
}

inline bool StatesMatch(const FAgentWidgetAnimationState& A, const FAgentWidgetAnimationState& B)
{
	if (A.WidgetBlueprint != B.WidgetBlueprint || A.Animation != B.Animation
		|| !FMath::IsNearlyEqual(A.DisplayRate, B.DisplayRate) || !FMath::IsNearlyEqual(A.Length, B.Length, TimeTolerance)
		|| A.Tracks.Num() != B.Tracks.Num())
	{
		return false;
	}
	for (const FAgentWidgetAnimationTrackState& Track : A.Tracks)
	{
		const bool bMatched = B.Tracks.ContainsByPredicate([&Track](const FAgentWidgetAnimationTrackState& Candidate)
		{
			return TracksMatch(Track, Candidate);
		});
		if (!bMatched)
		{
			return false;
		}
	}
	return true;
}

}

#endif

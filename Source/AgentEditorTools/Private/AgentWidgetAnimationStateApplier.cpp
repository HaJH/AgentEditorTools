// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationStateApplier.h"

#include "AgentEditorAssetUtils.h"
#include "AgentInputStamp.h"
#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationTrackKind.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/WidgetAnimationBinding.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Engine/Blueprint.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/Kismet2NameValidators.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Logging/TokenizedMessage.h"
#include "Misc/FileHelper.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "UObject/Class.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorUtils.h"

namespace AgentWidgetAnimationStateApplierLocal
{

static constexpr TCHAR FileReadFailedFormat[] = TEXT("Reading the state file '%s' failed");
static constexpr TCHAR BlueprintNotFoundFormat[] = TEXT("No asset was found at '%s'");
static constexpr TCHAR NotAWidgetBlueprintFormat[] = TEXT("%s is a %s, not a widget blueprint");
static constexpr TCHAR EditorOpenFormat[] = TEXT("An asset editor for %s is open");
static constexpr TCHAR AnimationNotFoundFormat[] = TEXT("%s has no animation named '%s' and the state does not allow creating it");
static constexpr TCHAR InvalidCharactersFormat[] = TEXT("Animation name '%s' contains characters an object name may not contain");
static constexpr TCHAR NameInUseByAnimationFormat[] = TEXT("An animation named '%s' already exists in %s");
static constexpr TCHAR NameInUseByWidgetFormat[] = TEXT("A widget named '%s' already exists in %s");
static constexpr TCHAR NameInUseByFunctionFormat[] = TEXT("A function named '%s' already exists in %s");
static constexpr TCHAR NameRejectedFormat[] = TEXT("Animation name '%s' is not valid: %s");
static constexpr TCHAR InvalidDisplayRateFormat[] = TEXT("displayRate %g must be a positive whole number");
static constexpr TCHAR InvalidLengthFormat[] = TEXT("length %g must be positive");
static constexpr TCHAR TrackWhereFormat[] = TEXT("tracks[%d]");
static constexpr TCHAR WidgetNotFoundFormat[] = TEXT("%s: %s has no widget named '%s'");
static constexpr TCHAR KeyOutOfRangeFormat[] = TEXT("%s: channel %s has a key at %g s, outside [0, %g]");
static constexpr TCHAR DuplicateTrackFormat[] = TEXT("%s animates the same target of %s as %s");
static constexpr TCHAR EmptyTickRangeFormat[] = TEXT("%s: range is empty once rounded to the movie scene's ticks");
static constexpr TCHAR IdentitySeparator[] = TEXT("/");
static constexpr TCHAR MissingBoundAnimationFormat[] = TEXT("%s declares the required BindWidgetAnim animation '%s', which %s does not have");
static constexpr TCHAR CompileErrorFormat[] = TEXT("%s failed to compile: %s");
static constexpr TCHAR CompileMessageSeparator[] = TEXT(" | ");
static constexpr TCHAR SaveFailedFormat[] = TEXT("Saving package %s failed");
static constexpr TCHAR UnknownKindFormat[] = TEXT("Track kind '%s' has no registered kind");
static constexpr TCHAR StampToolKind[] = TEXT("WidgetAnimationState");
static constexpr int32 StampFormatVersion = 1;
static constexpr TCHAR TickResolutionChangedFormat[] = TEXT("The new movie scene of %s ticks at %s, not at the %s it was checked against");

struct FResolvedWidget
{
	UWidget* Widget = nullptr;
	bool bIsRoot = false;
};

struct FPlannedTrack
{
	const FAgentWidgetAnimationTrackState* Track = nullptr;
	const FAgentWidgetAnimationTrackKind* Kind = nullptr;
	UClass* WidgetClass = nullptr;
	bool bIsRoot = false;
	TRange<FFrameNumber> Range = TRange<FFrameNumber>::All();
};

static void AddDiagnostic(FAgentWidgetAnimationStateResult& Result, EAgentWidgetAnimationStateDiagnosticKind Kind, const FString& Detail)
{
	AgentWidgetAnimationTrackKindUtils::AddDiagnostic(Result.Diagnostics, Kind, Detail);
}

static bool IsWarning(EAgentWidgetAnimationStateDiagnosticKind Kind)
{
	return Kind == EAgentWidgetAnimationStateDiagnosticKind::CompileError || Kind == EAgentWidgetAnimationStateDiagnosticKind::MissingBoundAnimation;
}

static bool HasError(const FAgentWidgetAnimationStateResult& Result)
{
	return Result.Diagnostics.ContainsByPredicate([](const FAgentWidgetAnimationStateDiagnostic& Diagnostic)
	{
		return !IsWarning(Diagnostic.Kind);
	});
}

static FAgentWidgetAnimationStateResult Finish(FAgentWidgetAnimationStateResult& Result)
{
	Result.bSucceeded = !HasError(Result);
	return MoveTemp(Result);
}

static FFrameRate PlannedTickResolution()
{
	return GetDefault<UMovieScene>()->GetTickResolution();
}

static UWidgetAnimation* FindAnimation(const UWidgetBlueprint& Blueprint, FName Name)
{
	for (UWidgetAnimation* Animation : Blueprint.Animations)
	{
		if (Animation && Animation->GetFName() == Name)
		{
			return Animation;
		}
	}
	return nullptr;
}

static void CheckNewAnimationName(UWidgetBlueprint& Blueprint, const FString& Name, FAgentWidgetAnimationStateResult& Result)
{
	const FString BlueprintPath = Blueprint.GetPathName();
	const FName AsName(*Name);
	FString Problem;
	if (Name != SlugStringForValidName(Name))
	{
		Problem = FString::Printf(InvalidCharactersFormat, *Name);
	}
	else if (FindObject<UWidgetAnimation>(&Blueprint, *Name, EFindObjectFlags::ExactClass))
	{
		Problem = FString::Printf(NameInUseByAnimationFormat, *Name, *BlueprintPath);
	}
	else if (Blueprint.WidgetTree && Blueprint.WidgetTree->FindWidget(AsName))
	{
		Problem = FString::Printf(NameInUseByWidgetFormat, *Name, *BlueprintPath);
	}
	else if (Blueprint.GeneratedClass && Blueprint.GeneratedClass->FindFunctionByName(AsName))
	{
		Problem = FString::Printf(NameInUseByFunctionFormat, *Name, *BlueprintPath);
	}
	else
	{
		const FProperty* ParentProperty = Blueprint.ParentClass ? Blueprint.ParentClass->FindPropertyByName(AsName) : nullptr;
		if (ParentProperty && FWidgetBlueprintEditorUtils::IsBindWidgetAnimProperty(ParentProperty))
		{
			return;
		}
		FKismetNameValidator Validator(&Blueprint);
		const EValidatorResult ValidatorResult = Validator.IsValid(Name);
		if (ValidatorResult != EValidatorResult::Ok)
		{
			Problem = FString::Printf(NameRejectedFormat, *Name, *FKismetNameValidator::GetErrorString(Name, ValidatorResult));
		}
	}

	if (!Problem.IsEmpty())
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::InvalidAnimationName, Problem);
	}
}

static FResolvedWidget ResolveWidget(const UWidgetBlueprint& Blueprint, FName Name)
{
	FResolvedWidget Resolved;
	if (Blueprint.WidgetTree)
	{
		Resolved.Widget = Blueprint.WidgetTree->FindWidget(Name);
	}
	if (!Resolved.Widget && Name == AgentWidgetAnimationTrackKindUtils::RootWidgetName(Blueprint) && Blueprint.GeneratedClass)
	{
		Resolved.Widget = Cast<UUserWidget>(Blueprint.GeneratedClass->GetDefaultObject());
		Resolved.bIsRoot = Resolved.Widget != nullptr;
	}
	return Resolved;
}

static bool CheckTiming(const FAgentWidgetAnimationState& State, FAgentWidgetAnimationStateResult& Result)
{
	bool bValid = true;
	if (State.DisplayRate <= 0.0 || FMath::Frac(State.DisplayRate) != 0.0 || State.DisplayRate > static_cast<double>(MAX_int32))
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::InvalidState, FString::Printf(InvalidDisplayRateFormat, State.DisplayRate));
		bValid = false;
	}
	if (State.Length <= 0.0)
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::InvalidState, FString::Printf(InvalidLengthFormat, State.Length));
		bValid = false;
	}
	return bValid;
}

static void CheckKeyTimes(const FAgentWidgetAnimationTrackState& Track, const FString& Where, double Length, FFrameRate TickResolution, FAgentWidgetAnimationStateResult& Result)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	const FFrameNumber LengthTick = SecondsToTick(Length, TickResolution);
	for (const auto& Channel : Track.Channels)
	{
		for (const FAgentWidgetAnimationKey& Key : Channel.Value)
		{
			const FFrameNumber KeyTick = SecondsToTick(Key.Time, TickResolution);
			if (KeyTick < FFrameNumber(0) || KeyTick > LengthTick)
			{
				AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::KeyOutOfRange, FString::Printf(KeyOutOfRangeFormat, *Where, *Channel.Key, Key.Time, Length));
			}
		}
	}
}

static TArray<FPlannedTrack> CheckTracks(const UWidgetBlueprint& Blueprint, const FAgentWidgetAnimationState& State, bool bTimingValid, FFrameRate TickResolution, FAgentWidgetAnimationStateResult& Result)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	TArray<FPlannedTrack> Planned;
	TMap<FString, FString> WhereByIdentity;
	for (int32 Index = 0; Index < State.Tracks.Num(); ++Index)
	{
		const FAgentWidgetAnimationTrackState& Track = State.Tracks[Index];
		const FString Where = FString::Printf(TrackWhereFormat, Index);
		const FAgentWidgetAnimationTrackKind* Kind = AgentWidgetAnimationTrackKinds::FindByKind(Track.Kind);
		checkf(Kind, UnknownKindFormat, *Track.Kind);

		FPlannedTrack& Plan = Planned.AddDefaulted_GetRef();
		Plan.Track = &Track;
		Plan.Kind = Kind;

		const FResolvedWidget Resolved = ResolveWidget(Blueprint, Track.Widget);
		if (Resolved.Widget)
		{
			Plan.WidgetClass = Resolved.Widget->GetClass();
			Plan.bIsRoot = Resolved.bIsRoot;
			Kind->Validate(*Resolved.Widget, Track, Where, Result.Diagnostics);
		}
		else
		{
			AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::WidgetNotFound, FString::Printf(WidgetNotFoundFormat, *Where, *Blueprint.GetPathName(), *Track.Widget.ToString()));
		}

		if (bTimingValid)
		{
			CheckKeyTimes(Track, Where, State.Length, TickResolution, Result);
		}

		const FString Identity = Track.Widget.ToString() + IdentitySeparator + Kind->TrackIdentity(Track);
		if (const FString* FirstWhere = WhereByIdentity.Find(Identity))
		{
			AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::DuplicateTrack, FString::Printf(DuplicateTrackFormat, *Where, *Track.Widget.ToString(), **FirstWhere));
		}
		else
		{
			WhereByIdentity.Add(Identity, Where);
		}

		Plan.Range = ToTickRange(Track.Range, TickResolution);
		if (IsTickRangeEmpty(Plan.Range))
		{
			AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::InvalidState, FString::Printf(EmptyTickRangeFormat, *Where));
		}
	}
	return Planned;
}

static void CheckExistingTracks(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation, FAgentWidgetAnimationStateResult& Result)
{
	const TArray<FAgentWidgetAnimationTrackEntry> Entries = AgentWidgetAnimationTrackKindUtils::CollectAnimationTracks(Blueprint, Animation);
	for (const FAgentWidgetAnimationTrackEntry& Entry : Entries)
	{
		if (!Entry.Unsupported.IsEmpty())
		{
			AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedTrack, Entry.Unsupported);
		}
	}
	for (const FString& Problem : AgentWidgetAnimationTrackKindUtils::CollectUnsupportedValues(Blueprint, Animation, Entries))
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::UnsupportedValue, Problem);
	}
}

static UClass* FindNativeParent(const UWidgetBlueprint& Blueprint)
{
	UClass* Class = Blueprint.ParentClass;
	while (Class && !Class->HasAnyClassFlags(CLASS_Native))
	{
		Class = Class->GetSuperClass();
	}
	return Class;
}

static void CheckBoundAnimations(const UWidgetBlueprint& Blueprint, FName PlannedAnimation, FAgentWidgetAnimationStateResult& Result)
{
	const UClass* NativeParent = FindNativeParent(Blueprint);
	if (!NativeParent)
	{
		return;
	}

	TSet<FName> Names;
	Names.Add(PlannedAnimation);
	for (const UWidgetAnimation* Animation : Blueprint.Animations)
	{
		if (Animation)
		{
			Names.Add(Animation->GetFName());
		}
	}

	for (TFieldIterator<FObjectPropertyBase> It(NativeParent); It; ++It)
	{
		bool bOptional = false;
		const bool bAnimationProperty = It->PropertyClass && It->PropertyClass->IsChildOf(UWidgetAnimation::StaticClass());
		if (bAnimationProperty && FWidgetBlueprintEditorUtils::IsBindWidgetAnimProperty(*It, bOptional) && !bOptional && !Names.Contains(It->GetFName()))
		{
			AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::MissingBoundAnimation, FString::Printf(MissingBoundAnimationFormat, *NativeParent->GetName(), *It->GetName(), *Blueprint.GetPathName()));
		}
	}
}

static UWidgetAnimation* CreateAnimation(UWidgetBlueprint& Blueprint, const FString& Name)
{
	const FName AnimationName(*Name);
	UWidgetAnimation* Animation = NewObject<UWidgetAnimation>(&Blueprint, AnimationName, RF_Transactional);
	Animation->SetDisplayLabel(Name);
	Animation->MovieScene = NewObject<UMovieScene>(Animation, AnimationName, RF_Transactional);

	Blueprint.Modify();
	Blueprint.Animations.Add(Animation);
	Blueprint.OnVariableAdded(AnimationName);
	return Animation;
}

static void ResetAnimation(UWidgetAnimation& Animation)
{
	Animation.Modify();
	if (UMovieScene* Previous = Animation.MovieScene)
	{
		UPackage* TransientPackage = GetTransientPackage();
		const FName RetiredName = MakeUniqueObjectName(TransientPackage, UMovieScene::StaticClass(), Previous->GetFName());
		Previous->Rename(*RetiredName.ToString(), TransientPackage, REN_DontCreateRedirectors | REN_NonTransactional);
	}
	Animation.MovieScene = NewObject<UMovieScene>(&Animation, Animation.GetFName(), RF_Transactional);
	Animation.AnimationBindings.Reset();
}

static void BuildMovieScene(UWidgetAnimation& Animation, const FAgentWidgetAnimationState& State, const TArray<FPlannedTrack>& Planned, FFrameRate PlannedResolution)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	UMovieScene& MovieScene = *Animation.MovieScene;
	MovieScene.SetDisplayRate(FFrameRate(static_cast<int32>(State.DisplayRate), 1));
	const FFrameRate TickResolution = MovieScene.GetTickResolution();
	checkf(TickResolution == PlannedResolution, TickResolutionChangedFormat, *Animation.GetPathName(), *TickResolution.ToPrettyText().ToString(), *PlannedResolution.ToPrettyText().ToString());

	const FFrameNumber LengthTick = SecondsToTick(State.Length, TickResolution);
	MovieScene.SetPlaybackRange(TRange<FFrameNumber>(FFrameNumber(0), LengthTick + 1));
	MovieScene.SetWorkingRange(0.0, State.Length);

	TMap<FName, FGuid> BindingByWidget;
	for (const FPlannedTrack& Plan : Planned)
	{
		const FName Widget = Plan.Track->Widget;
		FGuid* Binding = BindingByWidget.Find(Widget);
		if (!Binding)
		{
			const FGuid Guid = MovieScene.AddPossessable(Widget.ToString(), Plan.WidgetClass);
			FWidgetAnimationBinding& WidgetBinding = Animation.AnimationBindings.AddDefaulted_GetRef();
			WidgetBinding.WidgetName = Widget;
			WidgetBinding.AnimationGuid = Guid;
			WidgetBinding.bIsRootWidget = Plan.bIsRoot;
			Binding = &BindingByWidget.Add(Widget, Guid);
		}

		UMovieSceneSection* Section = Plan.Kind->Build(MovieScene, *Binding, *Plan.Track);
		Section->SetRange(Plan.Range);
	}
}

static void Compile(UWidgetBlueprint& Blueprint, FAgentWidgetAnimationStateResult& Result)
{
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(&Blueprint);
	FCompilerResultsLog Log;
	FKismetEditorUtilities::CompileBlueprint(&Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, &Log);
	if (Log.NumErrors == 0 && Blueprint.Status != BS_Error)
	{
		return;
	}

	TArray<FString> Messages;
	for (const TSharedRef<FTokenizedMessage>& Message : Log.Messages)
	{
		if (Message->GetSeverity() == EMessageSeverity::Error)
		{
			Messages.Add(Message->ToText().ToString());
		}
	}
	AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::CompileError, FString::Printf(CompileErrorFormat, *Blueprint.GetPathName(), *FString::Join(Messages, CompileMessageSeparator)));
}

}

FAgentWidgetAnimationStateResult FAgentWidgetAnimationStateApplier::ApplyFile(const FString& StateFilePath, bool bWrite, bool bForce)
{
	using namespace AgentWidgetAnimationStateApplierLocal;

	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *StateFilePath))
	{
		FAgentWidgetAnimationStateResult Result;
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::FileReadFailed, FString::Printf(FileReadFailedFormat, *StateFilePath));
		return Finish(Result);
	}
	return ApplyJson(Text, bWrite, bForce);
}

FAgentWidgetAnimationStateResult FAgentWidgetAnimationStateApplier::ApplyJson(const FString& StateJson, bool bWrite, bool bForce)
{
	using namespace AgentWidgetAnimationStateApplierLocal;

	FAgentWidgetAnimationStateResult Result;
	FAgentWidgetAnimationState State;
	if (!FAgentWidgetAnimationState::ParseJson(StateJson, State, Result.Diagnostics))
	{
		Result.Label = State.Label;
		Result.WidgetBlueprint = State.WidgetBlueprint;
		Result.Animation = State.Animation;
		return Finish(Result);
	}
	return Apply(State, bWrite, bForce);
}

FAgentWidgetAnimationStateResult FAgentWidgetAnimationStateApplier::Apply(const FAgentWidgetAnimationState& State, bool bWrite, bool bForce)
{
	using namespace AgentWidgetAnimationStateApplierLocal;

	FAgentWidgetAnimationStateResult Result;
	Result.Label = State.Label;
	Result.WidgetBlueprint = State.WidgetBlueprint;
	Result.Animation = State.Animation;

	UObject* Asset = AgentEditorAssetUtils::LoadAssetAtPath(State.WidgetBlueprint);
	if (!Asset)
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::BlueprintNotFound, FString::Printf(BlueprintNotFoundFormat, *State.WidgetBlueprint));
		return Finish(Result);
	}
	UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(Asset);
	if (!Blueprint)
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::NotAWidgetBlueprint, FString::Printf(NotAWidgetBlueprintFormat, *Asset->GetPathName(), *Asset->GetClass()->GetName()));
		return Finish(Result);
	}
	if (AgentEditorAssetUtils::IsAssetEditorOpen(*Blueprint))
	{
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::EditorOpen, FString::Printf(EditorOpenFormat, *Blueprint->GetPathName()));
	}

	const FName AnimationName(*State.Animation);
	UWidgetAnimation* Animation = FindAnimation(*Blueprint, AnimationName);
	if (!Animation)
	{
		if (!State.bCreate)
		{
			AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::AnimationNotFound, FString::Printf(AnimationNotFoundFormat, *Blueprint->GetPathName(), *State.Animation));
			return Finish(Result);
		}
		CheckNewAnimationName(*Blueprint, State.Animation, Result);
	}

	const FFrameRate TickResolution = PlannedTickResolution();
	const bool bTimingValid = CheckTiming(State, Result);
	const TArray<FPlannedTrack> Planned = CheckTracks(*Blueprint, State, bTimingValid, TickResolution, Result);
	if (Animation)
	{
		CheckExistingTracks(*Blueprint, *Animation, Result);
	}
	CheckBoundAnimations(*Blueprint, AnimationName, Result);

	if (HasError(Result))
	{
		return Finish(Result);
	}

	const FString Stamp = AgentInputStamp::Make(StampToolKind, StampFormatVersion, State.ToJson());
	Result.bUnchanged = Animation && AgentInputStamp::Matches(*Animation, Stamp);
	if (!bWrite || (Result.bUnchanged && !bForce))
	{
		return Finish(Result);
	}

	if (Animation)
	{
		ResetAnimation(*Animation);
	}
	else
	{
		Animation = CreateAnimation(*Blueprint, State.Animation);
		Result.bCreated = true;
	}
	BuildMovieScene(*Animation, State, Planned, TickResolution);
	Result.bWritten = true;
	Result.Tracks = State.Tracks.Num();

	Compile(*Blueprint, Result);

	if (Result.Diagnostics.IsEmpty())
	{
		AgentInputStamp::Write(*Animation, Stamp);
	}
	else
	{
		AgentInputStamp::Clear(*Animation);
	}
	Result.bSaved = AgentEditorAssetUtils::SaveAssetPackage(*Blueprint);
	if (!Result.bSaved)
	{
		AgentInputStamp::Clear(*Animation);
		AddDiagnostic(Result, EAgentWidgetAnimationStateDiagnosticKind::SaveFailed, FString::Printf(SaveFailedFormat, *Blueprint->GetPackage()->GetName()));
	}
	return Finish(Result);
}

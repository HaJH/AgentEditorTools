// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationTrackKind.h"

#include "Animation/WidgetAnimation.h"
#include "Animation/WidgetAnimationBinding.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Components/Widget.h"
#include "Curves/RichCurve.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Evaluation/Blending/MovieSceneBlendType.h"
#include "Evaluation/MovieSceneCompletionMode.h"
#include "Generators/MovieSceneEasingFunction.h"
#include "Misc/FrameTime.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieSceneSection.h"
#include "MovieSceneTimeHelpers.h"
#include "MovieSceneTrack.h"
#include "Tracks/MovieScenePropertyTrack.h"
#include "UObject/Class.h"
#include "UObject/Package.h"
#include "UObject/ScriptInterface.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

namespace AgentWidgetAnimationTrackKindRegistry
{

const FAgentWidgetAnimationTrackKind& OpacityTrackKind();
const FAgentWidgetAnimationTrackKind& RenderTransformTrackKind();
const FAgentWidgetAnimationTrackKind& ColorTrackKind();
const FAgentWidgetAnimationTrackKind& MarginTrackKind();
const FAgentWidgetAnimationTrackKind& MaterialParameterTrackKind();

}

namespace AgentWidgetAnimationTrackKindLocal
{

static constexpr TCHAR TimeKey[] = TEXT("time");
static constexpr TCHAR ValueKey[] = TEXT("value");
static constexpr TCHAR InterpKey[] = TEXT("interp");
static constexpr TCHAR TangentModeKey[] = TEXT("tangentMode");
static constexpr TCHAR ArriveTangentKey[] = TEXT("arriveTangent");
static constexpr TCHAR LeaveTangentKey[] = TEXT("leaveTangent");
static constexpr TCHAR KeyWhereFormat[] = TEXT("%s[%d]");
static constexpr TCHAR ChannelWhereFormat[] = TEXT("%s.%s");
static constexpr TCHAR MissingKeyFormat[] = TEXT("%s has no '%s'");
static constexpr TCHAR WrongTypeFormat[] = TEXT("'%s' in %s must be %s");
static constexpr TCHAR KeysNotArrayFormat[] = TEXT("%s must be an array of keys");
static constexpr TCHAR EmptyChannelsFormat[] = TEXT("%s must name at least one channel");
static constexpr TCHAR KeyNotObjectFormat[] = TEXT("%s must be an object");
static constexpr TCHAR UnknownInterpFormat[] = TEXT("%s has interp '%s', which is not one of constant, linear, cubic");
static constexpr TCHAR UnknownTangentModeFormat[] = TEXT("%s has tangentMode '%s', which is not one of auto, smartAuto, user, break");
static constexpr TCHAR TangentOnNonCubicFormat[] = TEXT("%s has '%s' but its interp is not cubic");
static constexpr TCHAR UnknownChannelFormat[] = TEXT("%s has channel '%s', which is not one of %s");
static constexpr TCHAR ChannelListSeparator[] = TEXT(", ");
static constexpr TCHAR PropertyNotFoundFormat[] = TEXT("%s: widget class %s has no property '%s'");
static constexpr TCHAR PropertyTypeMismatchFormat[] = TEXT("%s: property '%s' of %s is %s, not %s");
static constexpr TCHAR MasterTrackFormat[] = TEXT("Track %s (%s) is not bound to a widget");
static constexpr TCHAR UnboundBindingFormat[] = TEXT("Track %s (%s) belongs to binding %s, which names no widget");
static constexpr TCHAR SlotBindingFormat[] = TEXT("Track %s (%s) animates the slot of %s");
static constexpr TCHAR UnknownTrackFormat[] = TEXT("Track %s (%s) on %s is not a supported track kind");
static constexpr TCHAR SectionCountFormat[] = TEXT("Track %s (%s) on %s has %d sections; only one is supported");
static constexpr TCHAR EmptySectionFormat[] = TEXT("Track %s (%s) on %s has a section with an empty range");

struct FInterpName
{
	EAgentWidgetAnimationInterp Interp;
	const TCHAR* Name;
};

struct FTangentModeName
{
	EAgentWidgetAnimationTangentMode TangentMode;
	const TCHAR* Name;
};

static constexpr FInterpName InterpNames[] =
{
	{ EAgentWidgetAnimationInterp::Constant, TEXT("constant") },
	{ EAgentWidgetAnimationInterp::Linear, TEXT("linear") },
	{ EAgentWidgetAnimationInterp::Cubic, TEXT("cubic") }
};

static constexpr FTangentModeName TangentModeNames[] =
{
	{ EAgentWidgetAnimationTangentMode::Auto, TEXT("auto") },
	{ EAgentWidgetAnimationTangentMode::SmartAuto, TEXT("smartAuto") },
	{ EAgentWidgetAnimationTangentMode::User, TEXT("user") },
	{ EAgentWidgetAnimationTangentMode::Break, TEXT("break") }
};

static constexpr TCHAR StringType[] = TEXT("a string");
static constexpr TCHAR NumberType[] = TEXT("a number");
static constexpr TCHAR BooleanType[] = TEXT("a boolean");
static constexpr TCHAR ArrayType[] = TEXT("an array");
static constexpr TCHAR ObjectType[] = TEXT("an object");
static constexpr TCHAR NotInMovieSceneFormat[] = TEXT("Track %s is not inside a movie scene");
static constexpr TCHAR NotSingleSectionFormat[] = TEXT("Track %s must have exactly one section to be read");
static constexpr TCHAR NoMovieSceneFormat[] = TEXT("Animation %s has no movie scene");
static constexpr TCHAR AddTrackFailedFormat[] = TEXT("Adding a %s to %s failed");
static constexpr TCHAR PreExtrapolationFormat[] = TEXT("pre-infinity extrapolation is %s, not %s");
static constexpr TCHAR PostExtrapolationFormat[] = TEXT("post-infinity extrapolation is %s, not %s");
static constexpr TCHAR TangentWeightFormat[] = TEXT("the key at tick %d has weighted tangents");
static constexpr TCHAR InterpModeFormat[] = TEXT("the key at tick %d has interpolation %s");
static constexpr TCHAR BlendTypeFormat[] = TEXT("blend type is %s, not %s");
static constexpr TCHAR EasingFormat[] = TEXT("%s is %d ticks with %s, not %d ticks with %s");
static constexpr TCHAR EaseInName[] = TEXT("ease in");
static constexpr TCHAR EaseOutName[] = TEXT("ease out");
static constexpr TCHAR CompletionModeFormat[] = TEXT("completion mode is %s, not %s");
static constexpr TCHAR TrackValueFormat[] = TEXT("%s / %s (%s): %s");
static constexpr TCHAR PlaybackStartFormat[] = TEXT("%s: the playback range starts at %g s, not 0");
static constexpr TCHAR DynamicBindingFormat[] = TEXT("%s: the binding of %s calls the dynamic binding function %s");
static constexpr TCHAR UnsetBlendTypeName[] = TEXT("unset");
static constexpr TCHAR NoEasingFunctionName[] = TEXT("no easing function");
static constexpr TCHAR CreateSectionFailedFormat[] = TEXT("Track %s created no section");
static constexpr double SampleTimes[] = { 0.0, 0.1, 0.2, 0.3 };
static constexpr double SampleTangent = 0.5;
static constexpr float SampleValueStep = 0.25f;

static const TCHAR* TypeName(EJson Type)
{
	switch (Type)
	{
	case EJson::String:
		return StringType;
	case EJson::Number:
		return NumberType;
	case EJson::Boolean:
		return BooleanType;
	case EJson::Array:
		return ArrayType;
	case EJson::Object:
		return ObjectType;
	default:
		checkNoEntry();
		return StringType;
	}
}

template <typename EntryType, typename ValueType>
static bool ParseName(TConstArrayView<EntryType> Entries, const FString& Name, ValueType EntryType::* Field, ValueType& OutValue)
{
	for (const EntryType& Entry : Entries)
	{
		if (Name.Equals(Entry.Name, ESearchCase::CaseSensitive))
		{
			OutValue = Entry.*Field;
			return true;
		}
	}
	return false;
}

template <typename EntryType, typename ValueType>
static const TCHAR* NameOf(TConstArrayView<EntryType> Entries, ValueType EntryType::* Field, ValueType Value)
{
	for (const EntryType& Entry : Entries)
	{
		if (Entry.*Field == Value)
		{
			return Entry.Name;
		}
	}
	checkNoEntry();
	return TEXT("");
}

static ERichCurveInterpMode ToEngineInterp(EAgentWidgetAnimationInterp Interp)
{
	switch (Interp)
	{
	case EAgentWidgetAnimationInterp::Constant:
		return RCIM_Constant;
	case EAgentWidgetAnimationInterp::Linear:
		return RCIM_Linear;
	case EAgentWidgetAnimationInterp::Cubic:
		return RCIM_Cubic;
	}
	checkNoEntry();
	return RCIM_Cubic;
}

static EAgentWidgetAnimationInterp FromEngineInterp(ERichCurveInterpMode Interp)
{
	switch (Interp)
	{
	case RCIM_Linear:
		return EAgentWidgetAnimationInterp::Linear;
	case RCIM_Cubic:
		return EAgentWidgetAnimationInterp::Cubic;
	default:
		return EAgentWidgetAnimationInterp::Constant;
	}
}

static ERichCurveTangentMode ToEngineTangentMode(EAgentWidgetAnimationTangentMode TangentMode)
{
	switch (TangentMode)
	{
	case EAgentWidgetAnimationTangentMode::Auto:
		return RCTM_Auto;
	case EAgentWidgetAnimationTangentMode::SmartAuto:
		return RCTM_SmartAuto;
	case EAgentWidgetAnimationTangentMode::User:
		return RCTM_User;
	case EAgentWidgetAnimationTangentMode::Break:
		return RCTM_Break;
	}
	checkNoEntry();
	return RCTM_Auto;
}

/** RCTM_None keeps the stored tangents like RCTM_User does, so it reads as user. */
static EAgentWidgetAnimationTangentMode FromEngineTangentMode(ERichCurveTangentMode TangentMode)
{
	switch (TangentMode)
	{
	case RCTM_Auto:
		return EAgentWidgetAnimationTangentMode::Auto;
	case RCTM_SmartAuto:
		return EAgentWidgetAnimationTangentMode::SmartAuto;
	case RCTM_Break:
		return EAgentWidgetAnimationTangentMode::Break;
	default:
		return EAgentWidgetAnimationTangentMode::User;
	}
}

static void ParseKey(const FJsonValue& KeyValue, const FString& Where, TArray<FAgentWidgetAnimationKey>& OutKeys, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	if (KeyValue.Type != EJson::Object)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(KeyNotObjectFormat, *Where));
		return;
	}
	const FJsonObject& Object = *KeyValue.AsObject();

	FAgentWidgetAnimationKey Key;
	ReadNumber(Object, TimeKey, Where, true, Key.Time, OutDiagnostics);
	double Value = 0.0;
	if (ReadNumber(Object, ValueKey, Where, true, Value, OutDiagnostics))
	{
		Key.Value = static_cast<float>(Value);
	}

	FString InterpName;
	if (ReadString(Object, InterpKey, Where, false, InterpName, OutDiagnostics)
		&& !ParseName<FInterpName, EAgentWidgetAnimationInterp>(InterpNames, InterpName, &FInterpName::Interp, Key.Interp))
	{
		AddInvalidState(OutDiagnostics, FString::Printf(UnknownInterpFormat, *Where, *InterpName));
	}

	for (const TCHAR* TangentKey : { TangentModeKey, ArriveTangentKey, LeaveTangentKey })
	{
		if (Key.Interp != EAgentWidgetAnimationInterp::Cubic && Object.HasField(TangentKey))
		{
			AddInvalidState(OutDiagnostics, FString::Printf(TangentOnNonCubicFormat, *Where, TangentKey));
		}
	}

	FString TangentModeName;
	if (ReadString(Object, TangentModeKey, Where, false, TangentModeName, OutDiagnostics)
		&& !ParseName<FTangentModeName, EAgentWidgetAnimationTangentMode>(TangentModeNames, TangentModeName, &FTangentModeName::TangentMode, Key.TangentMode))
	{
		AddInvalidState(OutDiagnostics, FString::Printf(UnknownTangentModeFormat, *Where, *TangentModeName));
	}
	ReadNumber(Object, ArriveTangentKey, Where, false, Key.ArriveTangent, OutDiagnostics);
	ReadNumber(Object, LeaveTangentKey, Where, false, Key.LeaveTangent, OutDiagnostics);

	OutKeys.Add(Key);
}

static FString TrackLabel(const UMovieSceneTrack& Track)
{
	return Track.GetTrackName().ToString();
}

template <typename EnumType>
static FString EnumName(EnumType Value)
{
	return StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value));
}

static FString BlendTypeName(const FOptionalMovieSceneBlendType& BlendType)
{
	return BlendType.IsValid() ? EnumName(BlendType.Get()) : FString(UnsetBlendTypeName);
}

static bool SameBlendType(const FOptionalMovieSceneBlendType& A, const FOptionalMovieSceneBlendType& B)
{
	return A.IsValid() == B.IsValid() && (!A.IsValid() || A.Get() == B.Get());
}

static const UClass* EasingClass(const TScriptInterface<IMovieSceneEasingFunction>& Easing)
{
	const UObject* Function = Easing.GetObject();
	return Function ? Function->GetClass() : nullptr;
}

static FString EasingName(const UClass* EasingFunctionClass)
{
	return EasingFunctionClass ? EasingFunctionClass->GetName() : FString(NoEasingFunctionName);
}

static void CompareEasing(int32 Duration, const UClass* FunctionClass, int32 ReferenceDuration, const UClass* ReferenceClass, const TCHAR* EdgeName, TArray<FString>& OutDifferences)
{
	const bool bClassMatters = Duration > 0 || ReferenceDuration > 0;
	if (Duration != ReferenceDuration || (bClassMatters && FunctionClass != ReferenceClass))
	{
		OutDifferences.Add(FString::Printf(EasingFormat, EdgeName, Duration, *EasingName(FunctionClass), ReferenceDuration, *EasingName(ReferenceClass)));
	}
}

static TArray<FString> FindUnsupportedSectionValues(const UMovieSceneTrack& Track, const UMovieSceneSection& Section)
{
	UMovieSceneTrack* ReferenceTrack = NewObject<UMovieSceneTrack>(GetTransientPackage(), Track.GetClass(), NAME_None, RF_Transient);
	const UMovieSceneSection* Reference = ReferenceTrack->CreateNewSection();
	checkf(Reference, CreateSectionFailedFormat, *ReferenceTrack->GetPathName());

	TArray<FString> Differences;
	if (!SameBlendType(Section.GetBlendType(), Reference->GetBlendType()))
	{
		Differences.Add(FString::Printf(BlendTypeFormat, *BlendTypeName(Section.GetBlendType()), *BlendTypeName(Reference->GetBlendType())));
	}
	CompareEasing(Section.Easing.GetEaseInDuration(), EasingClass(Section.Easing.EaseIn), Reference->Easing.GetEaseInDuration(), EasingClass(Reference->Easing.EaseIn), EaseInName, Differences);
	CompareEasing(Section.Easing.GetEaseOutDuration(), EasingClass(Section.Easing.EaseOut), Reference->Easing.GetEaseOutDuration(), EasingClass(Reference->Easing.EaseOut), EaseOutName, Differences);
	if (Section.GetCompletionMode() != Reference->GetCompletionMode())
	{
		Differences.Add(FString::Printf(CompletionModeFormat, *EnumName(Section.GetCompletionMode()), *EnumName(Reference->GetCompletionMode())));
	}

	for (const FMovieSceneFloatChannel* Channel : Section.GetChannelProxy().GetChannels<FMovieSceneFloatChannel>())
	{
		Differences.Append(AgentWidgetAnimationTrackKindUtils::FindUnsupportedChannelValues(*Channel));
	}
	ReferenceTrack->MarkAsGarbage();
	return Differences;
}

}

TConstArrayView<const FAgentWidgetAnimationTrackKind*> AgentWidgetAnimationTrackKinds::All()
{
	using namespace AgentWidgetAnimationTrackKindRegistry;

	static const FAgentWidgetAnimationTrackKind* const Kinds[] =
	{
		&OpacityTrackKind(),
		&RenderTransformTrackKind(),
		&ColorTrackKind(),
		&MarginTrackKind(),
		&MaterialParameterTrackKind()
	};
	return Kinds;
}

const FAgentWidgetAnimationTrackKind* AgentWidgetAnimationTrackKinds::FindByKind(const FString& Kind)
{
	for (const FAgentWidgetAnimationTrackKind* Entry : All())
	{
		if (Kind.Equals(Entry->Kind(), ESearchCase::CaseSensitive))
		{
			return Entry;
		}
	}
	return nullptr;
}

const FAgentWidgetAnimationTrackKind* AgentWidgetAnimationTrackKinds::FindRecognizing(const UMovieSceneTrack& Track)
{
	for (const FAgentWidgetAnimationTrackKind* Entry : All())
	{
		if (Entry->Recognizes(Track))
		{
			return Entry;
		}
	}
	return nullptr;
}

void AgentWidgetAnimationTrackKindUtils::AddDiagnostic(TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind Kind, const FString& Detail)
{
	FAgentWidgetAnimationStateDiagnostic& Diagnostic = OutDiagnostics.AddDefaulted_GetRef();
	Diagnostic.Kind = Kind;
	Diagnostic.Detail = Detail;
}

void AgentWidgetAnimationTrackKindUtils::AddInvalidState(TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics, const FString& Detail)
{
	AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::InvalidState, Detail);
}

TSharedPtr<FJsonValue> AgentWidgetAnimationTrackKindUtils::FindTypedField(const FJsonObject& Object, const TCHAR* Key, EJson Type, const FString& Where, bool bRequired, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	TSharedPtr<FJsonValue> Value = Object.TryGetField(Key);
	if (!Value)
	{
		if (bRequired)
		{
			AddInvalidState(OutDiagnostics, FString::Printf(MissingKeyFormat, *Where, Key));
		}
		return nullptr;
	}
	if (Value->Type != Type)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(WrongTypeFormat, Key, *Where, TypeName(Type)));
		return nullptr;
	}
	return Value;
}

bool AgentWidgetAnimationTrackKindUtils::ReadString(const FJsonObject& Object, const TCHAR* Key, const FString& Where, bool bRequired, FString& OutValue, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	const TSharedPtr<FJsonValue> Value = FindTypedField(Object, Key, EJson::String, Where, bRequired, OutDiagnostics);
	return Value && Value->TryGetString(OutValue);
}

bool AgentWidgetAnimationTrackKindUtils::ReadNumber(const FJsonObject& Object, const TCHAR* Key, const FString& Where, bool bRequired, double& OutValue, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	const TSharedPtr<FJsonValue> Value = FindTypedField(Object, Key, EJson::Number, Where, bRequired, OutDiagnostics);
	if (!Value)
	{
		return false;
	}
	OutValue = Value->AsNumber();
	return true;
}

FString AgentWidgetAnimationTrackKindUtils::MakeChannelName(const FString& Prefix, const TCHAR* Name)
{
	return Prefix + Name;
}

void AgentWidgetAnimationTrackKindUtils::ParseKeys(const FJsonValue& Value, const FString& Where, TArray<FAgentWidgetAnimationKey>& OutKeys, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	if (Value.Type != EJson::Array)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(KeysNotArrayFormat, *Where));
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>& KeyValues = Value.AsArray();
	for (int32 Index = 0; Index < KeyValues.Num(); ++Index)
	{
		ParseKey(*KeyValues[Index], FString::Printf(KeyWhereFormat, *Where, Index), OutKeys, OutDiagnostics);
	}
}

TSharedRef<FJsonValue> AgentWidgetAnimationTrackKindUtils::KeysToJson(const TArray<FAgentWidgetAnimationKey>& Keys)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	TArray<TSharedPtr<FJsonValue>> KeyValues;
	for (const FAgentWidgetAnimationKey& Key : Keys)
	{
		const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
		Object->SetNumberField(TimeKey, Key.Time);
		Object->SetNumberField(ValueKey, Key.Value);
		Object->SetStringField(InterpKey, NameOf<FInterpName, EAgentWidgetAnimationInterp>(InterpNames, &FInterpName::Interp, Key.Interp));
		if (Key.Interp == EAgentWidgetAnimationInterp::Cubic)
		{
			Object->SetStringField(TangentModeKey, NameOf<FTangentModeName, EAgentWidgetAnimationTangentMode>(TangentModeNames, &FTangentModeName::TangentMode, Key.TangentMode));
			Object->SetNumberField(ArriveTangentKey, Key.ArriveTangent);
			Object->SetNumberField(LeaveTangentKey, Key.LeaveTangent);
		}
		KeyValues.Add(MakeShared<FJsonValueObject>(Object));
	}
	return MakeShared<FJsonValueArray>(KeyValues);
}

void AgentWidgetAnimationTrackKindUtils::ParseChannels(const FJsonObject& Object, const FString& Where, TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	if (Object.Values.IsEmpty())
	{
		AddInvalidState(OutDiagnostics, FString::Printf(EmptyChannelsFormat, *Where));
		return;
	}
	for (const auto& Entry : Object.Values)
	{
		const FString ChannelName(*Entry.Key);
		const bool bKnown = ChannelNames.ContainsByPredicate([&ChannelName](const TCHAR* Name)
		{
			return ChannelName.Equals(Name, ESearchCase::CaseSensitive);
		});
		if (!bKnown)
		{
			AddInvalidState(OutDiagnostics, FString::Printf(UnknownChannelFormat, *Where, *ChannelName, *FString::Join(ChannelNames, ChannelListSeparator)));
			continue;
		}

		TArray<FAgentWidgetAnimationKey> Keys;
		ParseKeys(*Entry.Value, FString::Printf(ChannelWhereFormat, *Where, *ChannelName), Keys, OutDiagnostics);
		OutTrack.Channels.Add(Prefix + ChannelName, MoveTemp(Keys));
	}
}

TSharedRef<FJsonObject> AgentWidgetAnimationTrackKindUtils::ChannelsToJson(const FAgentWidgetAnimationTrackState& Track, TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix)
{
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	for (const TCHAR* Name : ChannelNames)
	{
		if (const TArray<FAgentWidgetAnimationKey>* Keys = Track.Channels.Find(MakeChannelName(Prefix, Name)))
		{
			Object->SetField(Name, KeysToJson(*Keys));
		}
	}
	return Object;
}

FFrameNumber AgentWidgetAnimationTrackKindUtils::SecondsToTick(double Seconds, FFrameRate TickResolution)
{
	return TickResolution.AsFrameTime(Seconds).RoundToFrame();
}

double AgentWidgetAnimationTrackKindUtils::TickToSeconds(FFrameNumber Tick, FFrameRate TickResolution)
{
	return TickResolution.AsSeconds(FFrameTime(Tick));
}

TRange<FFrameNumber> AgentWidgetAnimationTrackKindUtils::ToTickRange(const TOptional<FAgentWidgetAnimationRange>& Range, FFrameRate TickResolution)
{
	if (!Range)
	{
		return TRange<FFrameNumber>::All();
	}

	TRangeBound<FFrameNumber> Lower = TRangeBound<FFrameNumber>::Open();
	if (Range->Start)
	{
		const FFrameNumber Start = SecondsToTick(*Range->Start, TickResolution);
		Lower = Range->bStartExclusive ? TRangeBound<FFrameNumber>::Exclusive(Start) : TRangeBound<FFrameNumber>::Inclusive(Start);
	}
	TRangeBound<FFrameNumber> Upper = TRangeBound<FFrameNumber>::Open();
	if (Range->End)
	{
		const FFrameNumber End = SecondsToTick(*Range->End, TickResolution);
		Upper = Range->bEndInclusive ? TRangeBound<FFrameNumber>::Inclusive(End) : TRangeBound<FFrameNumber>::Exclusive(End);
	}
	return TRange<FFrameNumber>(Lower, Upper);
}

TOptional<FAgentWidgetAnimationRange> AgentWidgetAnimationTrackKindUtils::FromTickRange(const TRange<FFrameNumber>& Range, FFrameRate TickResolution)
{
	const TRangeBound<FFrameNumber> Lower = Range.GetLowerBound();
	const TRangeBound<FFrameNumber> Upper = Range.GetUpperBound();
	if (Lower.IsOpen() && Upper.IsOpen())
	{
		return {};
	}

	FAgentWidgetAnimationRange Result;
	if (Lower.IsClosed())
	{
		Result.Start = TickToSeconds(Lower.GetValue(), TickResolution);
		Result.bStartExclusive = Lower.IsExclusive();
	}
	if (Upper.IsClosed())
	{
		Result.End = TickToSeconds(Upper.GetValue(), TickResolution);
		Result.bEndInclusive = Upper.IsInclusive();
	}
	return Result;
}

bool AgentWidgetAnimationTrackKindUtils::IsTickRangeEmpty(const TRange<FFrameNumber>& Range)
{
	const TRangeBound<FFrameNumber> Lower = Range.GetLowerBound();
	const TRangeBound<FFrameNumber> Upper = Range.GetUpperBound();
	if (Lower.IsOpen() || Upper.IsOpen())
	{
		return false;
	}
	const int32 FirstTick = Lower.GetValue().Value + (Lower.IsExclusive() ? 1 : 0);
	const int32 LastTick = Upper.GetValue().Value - (Upper.IsInclusive() ? 0 : 1);
	return FirstTick > LastTick;
}

FFrameRate AgentWidgetAnimationTrackKindUtils::TickResolutionOf(const UMovieSceneTrack& Track)
{
	const UMovieScene* MovieScene = Track.GetTypedOuter<UMovieScene>();
	checkf(MovieScene, AgentWidgetAnimationTrackKindLocal::NotInMovieSceneFormat, *Track.GetPathName());
	return MovieScene->GetTickResolution();
}

const UMovieSceneSection& AgentWidgetAnimationTrackKindUtils::SingleSection(const UMovieSceneTrack& Track)
{
	const TArray<UMovieSceneSection*>& Sections = Track.GetAllSections();
	checkf(Sections.Num() == 1 && Sections[0], AgentWidgetAnimationTrackKindLocal::NotSingleSectionFormat, *Track.GetPathName());
	return *Sections[0];
}

void AgentWidgetAnimationTrackKindUtils::WriteChannel(FMovieSceneFloatChannel& Channel, const TArray<FAgentWidgetAnimationKey>& Keys, FFrameRate TickResolution)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	TArray<FAgentWidgetAnimationKey> SortedKeys = Keys;
	SortedKeys.StableSort([](const FAgentWidgetAnimationKey& A, const FAgentWidgetAnimationKey& B)
	{
		return A.Time < B.Time;
	});

	const double TicksPerSecond = TickResolution.AsDecimal();
	TArray<FFrameNumber> Times;
	TArray<FMovieSceneFloatValue> Values;
	for (const FAgentWidgetAnimationKey& Key : SortedKeys)
	{
		FMovieSceneFloatValue Value(Key.Value);
		Value.InterpMode = ToEngineInterp(Key.Interp);
		Value.TangentMode = ToEngineTangentMode(Key.TangentMode);
		Value.Tangent.ArriveTangent = static_cast<float>(Key.ArriveTangent / TicksPerSecond);
		Value.Tangent.LeaveTangent = static_cast<float>(Key.LeaveTangent / TicksPerSecond);
		Times.Add(SecondsToTick(Key.Time, TickResolution));
		Values.Add(Value);
	}
	Channel.Set(MoveTemp(Times), MoveTemp(Values));
	Channel.AutoSetTangents();
}

void AgentWidgetAnimationTrackKindUtils::ReadChannel(const FMovieSceneFloatChannel& Channel, FFrameRate TickResolution, const FString& Name, FAgentWidgetAnimationTrackState& OutTrack)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	const TArrayView<const FFrameNumber> Times = Channel.GetTimes();
	const TArrayView<const FMovieSceneFloatValue> Values = Channel.GetValues();
	TArray<FAgentWidgetAnimationKey> Keys;
	if (Times.IsEmpty())
	{
		const TOptional<float> Default = Channel.GetDefault();
		if (!Default)
		{
			return;
		}
		FAgentWidgetAnimationKey& Key = Keys.AddDefaulted_GetRef();
		Key.Value = *Default;
		Key.Interp = EAgentWidgetAnimationInterp::Constant;
		OutTrack.Channels.Add(Name, MoveTemp(Keys));
		return;
	}

	const double TicksPerSecond = TickResolution.AsDecimal();
	for (int32 Index = 0; Index < Times.Num(); ++Index)
	{
		const FMovieSceneFloatValue& Value = Values[Index];
		FAgentWidgetAnimationKey& Key = Keys.AddDefaulted_GetRef();
		Key.Time = TickToSeconds(Times[Index], TickResolution);
		Key.Value = Value.Value;
		Key.Interp = FromEngineInterp(Value.InterpMode);
		if (Key.Interp == EAgentWidgetAnimationInterp::Cubic)
		{
			Key.TangentMode = FromEngineTangentMode(Value.TangentMode);
			Key.ArriveTangent = static_cast<double>(Value.Tangent.ArriveTangent) * TicksPerSecond;
			Key.LeaveTangent = static_cast<double>(Value.Tangent.LeaveTangent) * TicksPerSecond;
		}
	}
	OutTrack.Channels.Add(Name, MoveTemp(Keys));
}

void AgentWidgetAnimationTrackKindUtils::WriteChannels(const FAgentWidgetAnimationTrackState& Track, TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix, TFunctionRef<FMovieSceneFloatChannel&(int32)> ChannelAt, FFrameRate TickResolution)
{
	for (int32 Index = 0; Index < ChannelNames.Num(); ++Index)
	{
		if (const TArray<FAgentWidgetAnimationKey>* Keys = Track.Channels.Find(MakeChannelName(Prefix, ChannelNames[Index])))
		{
			WriteChannel(ChannelAt(Index), *Keys, TickResolution);
		}
	}
}

void AgentWidgetAnimationTrackKindUtils::ReadChannels(TConstArrayView<const TCHAR*> ChannelNames, const FString& Prefix, TFunctionRef<const FMovieSceneFloatChannel&(int32)> ChannelAt, FFrameRate TickResolution, FAgentWidgetAnimationTrackState& OutTrack)
{
	for (int32 Index = 0; Index < ChannelNames.Num(); ++Index)
	{
		ReadChannel(ChannelAt(Index), TickResolution, MakeChannelName(Prefix, ChannelNames[Index]), OutTrack);
	}
}

UMovieSceneSection& AgentWidgetAnimationTrackKindUtils::AddTrackWithSection(UMovieScene& MovieScene, const FGuid& Binding, UClass* TrackClass, TFunctionRef<void(UMovieSceneTrack&)> SetupTrack)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	UMovieSceneTrack* Track = MovieScene.AddTrack(TrackClass, Binding);
	checkf(Track, AddTrackFailedFormat, *TrackClass->GetName(), *MovieScene.GetPathName());
	SetupTrack(*Track);
	UMovieSceneSection* Section = Track->CreateNewSection();
	checkf(Section, CreateSectionFailedFormat, *Track->GetPathName());
	Track->AddSection(*Section);
	return *Section;
}

UMovieSceneSection& AgentWidgetAnimationTrackKindUtils::AddPropertyTrackWithSection(UMovieScene& MovieScene, const FGuid& Binding, UClass* TrackClass, FName Property)
{
	return AddTrackWithSection(MovieScene, Binding, TrackClass, [Property](UMovieSceneTrack& Track)
	{
		CastChecked<UMovieScenePropertyTrack>(&Track)->SetPropertyNameAndPath(Property, Property.ToString());
	});
}

bool AgentWidgetAnimationTrackKindUtils::IsTrackOfExactClass(const UMovieSceneTrack& Track, const UClass* TrackClass)
{
	return Track.GetClass() == TrackClass;
}

FName AgentWidgetAnimationTrackKindUtils::PropertyOf(const UMovieSceneTrack& Track)
{
	const UMovieScenePropertyTrack* PropertyTrack = Cast<UMovieScenePropertyTrack>(&Track);
	return PropertyTrack ? PropertyTrack->GetPropertyName() : NAME_None;
}

TArray<FAgentWidgetAnimationKey> AgentWidgetAnimationTrackKindUtils::MakeSampleKeys(float BaseValue)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	TArray<FAgentWidgetAnimationKey> Keys;

	FAgentWidgetAnimationKey& UserKey = Keys.AddDefaulted_GetRef();
	UserKey.Time = SampleTimes[0];
	UserKey.Value = BaseValue;
	UserKey.TangentMode = EAgentWidgetAnimationTangentMode::User;
	UserKey.ArriveTangent = SampleTangent;
	UserKey.LeaveTangent = SampleTangent;

	FAgentWidgetAnimationKey& LinearKey = Keys.AddDefaulted_GetRef();
	LinearKey.Time = SampleTimes[1];
	LinearKey.Value = BaseValue + SampleValueStep;
	LinearKey.Interp = EAgentWidgetAnimationInterp::Linear;

	FAgentWidgetAnimationKey& ConstantKey = Keys.AddDefaulted_GetRef();
	ConstantKey.Time = SampleTimes[2];
	ConstantKey.Value = BaseValue - SampleValueStep;
	ConstantKey.Interp = EAgentWidgetAnimationInterp::Constant;

	FAgentWidgetAnimationKey& BreakKey = Keys.AddDefaulted_GetRef();
	BreakKey.Time = SampleTimes[3];
	BreakKey.Value = BaseValue;
	BreakKey.TangentMode = EAgentWidgetAnimationTangentMode::Break;
	BreakKey.ArriveTangent = SampleTangent;
	BreakKey.LeaveTangent = -SampleTangent;
	return Keys;
}

void AgentWidgetAnimationTrackKindUtils::ValidatePropertyType(UWidget& Widget, FName Property, TFunctionRef<bool(const FProperty&)> IsExpectedType, const TCHAR* ExpectedType, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	const FProperty* Found = FindFProperty<FProperty>(Widget.GetClass(), Property);
	if (!Found)
	{
		AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::PropertyNotFound, FString::Printf(PropertyNotFoundFormat, *Where, *Widget.GetClass()->GetName(), *Property.ToString()));
		return;
	}
	if (!IsExpectedType(*Found))
	{
		AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::PropertyTypeMismatch, FString::Printf(PropertyTypeMismatchFormat, *Where, *Property.ToString(), *Widget.GetClass()->GetName(), *Found->GetCPPType(), ExpectedType));
	}
}

FName AgentWidgetAnimationTrackKindUtils::RootWidgetName(const UWidgetBlueprint& Blueprint)
{
	return Blueprint.GetFName();
}

TArray<FAgentWidgetAnimationTrackEntry> AgentWidgetAnimationTrackKindUtils::CollectAnimationTracks(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	const UMovieScene* MovieScene = Animation.MovieScene;
	checkf(MovieScene, NoMovieSceneFormat, *Animation.GetPathName());

	TArray<FAgentWidgetAnimationTrackEntry> Entries;
	for (const UMovieSceneTrack* Track : MovieScene->GetTracks())
	{
		FAgentWidgetAnimationTrackEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Track = Track;
		Entry.Unsupported = FString::Printf(MasterTrackFormat, *TrackLabel(*Track), *Track->GetClass()->GetName());
	}

	for (const FMovieSceneBinding& Binding : MovieScene->GetBindings())
	{
		const FGuid Guid = Binding.GetObjectGuid();
		const FWidgetAnimationBinding* WidgetBinding = Animation.AnimationBindings.FindByPredicate([&Guid](const FWidgetAnimationBinding& Candidate)
		{
			return Candidate.AnimationGuid == Guid;
		});

		for (const UMovieSceneTrack* Track : Binding.GetTracks())
		{
			FAgentWidgetAnimationTrackEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Track = Track;
			const FString Label = TrackLabel(*Track);
			const FString ClassName = Track->GetClass()->GetName();
			if (!WidgetBinding)
			{
				Entry.Unsupported = FString::Printf(UnboundBindingFormat, *Label, *ClassName, *Guid.ToString());
				continue;
			}

			Entry.Widget = WidgetBinding->bIsRootWidget ? RootWidgetName(Blueprint) : WidgetBinding->WidgetName;
			const FString WidgetName = Entry.Widget.ToString();
			if (WidgetBinding->SlotWidgetName != NAME_None)
			{
				Entry.Unsupported = FString::Printf(SlotBindingFormat, *Label, *ClassName, *WidgetName);
				continue;
			}

			Entry.Kind = AgentWidgetAnimationTrackKinds::FindRecognizing(*Track);
			const TArray<UMovieSceneSection*>& Sections = Track->GetAllSections();
			if (!Entry.Kind)
			{
				Entry.Unsupported = FString::Printf(UnknownTrackFormat, *Label, *ClassName, *WidgetName);
			}
			else if (Sections.Num() != 1)
			{
				Entry.Unsupported = FString::Printf(SectionCountFormat, *Label, *ClassName, *WidgetName, Sections.Num());
			}
			else if (IsTickRangeEmpty(Sections[0]->GetRange()))
			{
				Entry.Unsupported = FString::Printf(EmptySectionFormat, *Label, *ClassName, *WidgetName);
			}
		}
	}
	return Entries;
}

TArray<FString> AgentWidgetAnimationTrackKindUtils::FindUnsupportedChannelValues(const FMovieSceneFloatChannel& Channel)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	static const FMovieSceneFloatChannel Reference;
	TArray<FString> Differences;
	if (Channel.PreInfinityExtrap.GetValue() != Reference.PreInfinityExtrap.GetValue())
	{
		Differences.Add(FString::Printf(PreExtrapolationFormat, *EnumName(Channel.PreInfinityExtrap.GetValue()), *EnumName(Reference.PreInfinityExtrap.GetValue())));
	}
	if (Channel.PostInfinityExtrap.GetValue() != Reference.PostInfinityExtrap.GetValue())
	{
		Differences.Add(FString::Printf(PostExtrapolationFormat, *EnumName(Channel.PostInfinityExtrap.GetValue()), *EnumName(Reference.PostInfinityExtrap.GetValue())));
	}

	const TArrayView<const FFrameNumber> Times = Channel.GetTimes();
	const TArrayView<const FMovieSceneFloatValue> Values = Channel.GetValues();
	for (int32 Index = 0; Index < Values.Num(); ++Index)
	{
		const ERichCurveInterpMode InterpMode = Values[Index].InterpMode.GetValue();
		if (InterpMode != RCIM_Constant && InterpMode != RCIM_Linear && InterpMode != RCIM_Cubic)
		{
			Differences.Add(FString::Printf(InterpModeFormat, Times[Index].Value, *EnumName(InterpMode)));
			break;
		}
	}
	const FMovieSceneTangentData UnweightedTangent;
	for (int32 Index = 0; Index < Values.Num(); ++Index)
	{
		const FMovieSceneTangentData& Tangent = Values[Index].Tangent;
		if (Tangent.TangentWeightMode.GetValue() != UnweightedTangent.TangentWeightMode.GetValue()
			|| Tangent.ArriveTangentWeight != UnweightedTangent.ArriveTangentWeight
			|| Tangent.LeaveTangentWeight != UnweightedTangent.LeaveTangentWeight)
		{
			Differences.Add(FString::Printf(TangentWeightFormat, Times[Index].Value));
			break;
		}
	}
	return Differences;
}

TArray<FString> AgentWidgetAnimationTrackKindUtils::CollectUnsupportedValues(const UWidgetBlueprint& Blueprint, const UWidgetAnimation& Animation, TConstArrayView<FAgentWidgetAnimationTrackEntry> Tracks)
{
	using namespace AgentWidgetAnimationTrackKindLocal;

	const UMovieScene* MovieScene = Animation.MovieScene;
	checkf(MovieScene, NoMovieSceneFormat, *Animation.GetPathName());
	const FString AnimationName = Animation.GetName();

	TArray<FString> Problems;
	const FFrameNumber PlaybackStart = UE::MovieScene::DiscreteInclusiveLower(MovieScene->GetPlaybackRange());
	if (PlaybackStart != FFrameNumber(0))
	{
		Problems.Add(FString::Printf(PlaybackStartFormat, *AnimationName, TickToSeconds(PlaybackStart, MovieScene->GetTickResolution())));
	}

	for (const FWidgetAnimationBinding& WidgetBinding : Animation.AnimationBindings)
	{
		if (const UFunction* Function = WidgetBinding.DynamicBinding.Function)
		{
			const FName Widget = WidgetBinding.bIsRootWidget ? RootWidgetName(Blueprint) : WidgetBinding.WidgetName;
			Problems.Add(FString::Printf(DynamicBindingFormat, *AnimationName, *Widget.ToString(), *Function->GetName()));
		}
	}

	for (const FAgentWidgetAnimationTrackEntry& Entry : Tracks)
	{
		if (!Entry.Unsupported.IsEmpty())
		{
			continue;
		}
		for (const FString& Difference : FindUnsupportedSectionValues(*Entry.Track, SingleSection(*Entry.Track)))
		{
			Problems.Add(FString::Printf(TrackValueFormat, *Entry.Widget.ToString(), *TrackLabel(*Entry.Track), *Entry.Track->GetClass()->GetName(), *Difference));
		}
	}
	return Problems;
}

// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentWidgetAnimationState.h"

#include "AgentWidgetAnimationTrackKind.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonTypes.h"
#include "Serialization/JsonWriter.h"

namespace AgentWidgetAnimationStateLocal
{

static constexpr TCHAR LabelKey[] = TEXT("label");
static constexpr TCHAR WidgetBlueprintKey[] = TEXT("widgetBlueprint");
static constexpr TCHAR AnimationKey[] = TEXT("animation");
static constexpr TCHAR CreateKey[] = TEXT("create");
static constexpr TCHAR DisplayRateKey[] = TEXT("displayRate");
static constexpr TCHAR LengthKey[] = TEXT("length");
static constexpr TCHAR TracksKey[] = TEXT("tracks");
static constexpr TCHAR WidgetKey[] = TEXT("widget");
static constexpr TCHAR KindKey[] = TEXT("kind");
static constexpr TCHAR RangeKey[] = TEXT("range");
static constexpr TCHAR StartKey[] = TEXT("start");
static constexpr TCHAR EndKey[] = TEXT("end");
static constexpr TCHAR StartExclusiveKey[] = TEXT("startExclusive");
static constexpr TCHAR EndInclusiveKey[] = TEXT("endInclusive");
static constexpr TCHAR StateWhere[] = TEXT("the state");
static constexpr TCHAR TrackWhereFormat[] = TEXT("tracks[%d]");
static constexpr TCHAR RangeWhereFormat[] = TEXT("%s.range");
static constexpr TCHAR NotAnObjectFormat[] = TEXT("The state is not a JSON object: %s");
static constexpr TCHAR TrackNotObjectFormat[] = TEXT("%s must be an object");
static constexpr TCHAR InvalidBlueprintPathFormat[] = TEXT("widgetBlueprint '%s' is not an asset path");
static constexpr TCHAR UnknownKindFormat[] = TEXT("%s has kind '%s', which is not one of %s");
static constexpr TCHAR KindListSeparator[] = TEXT(", ");
static constexpr TCHAR FlagWithoutBoundFormat[] = TEXT("%s has '%s' without '%s'");
static constexpr TCHAR EmptyRangeFormat[] = TEXT("%s is empty");

static bool ReadFlag(const FJsonObject& Object, const TCHAR* Key, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	const TSharedPtr<FJsonValue> Value = AgentWidgetAnimationTrackKindUtils::FindTypedField(Object, Key, EJson::Boolean, Where, false, OutDiagnostics);
	return Value && Value->AsBool();
}

static void ParseRange(const FJsonObject& Object, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	FAgentWidgetAnimationRange Range;
	double Value = 0.0;
	if (ReadNumber(Object, StartKey, Where, false, Value, OutDiagnostics))
	{
		Range.Start = Value;
	}
	if (ReadNumber(Object, EndKey, Where, false, Value, OutDiagnostics))
	{
		Range.End = Value;
	}
	Range.bStartExclusive = ReadFlag(Object, StartExclusiveKey, Where, OutDiagnostics);
	Range.bEndInclusive = ReadFlag(Object, EndInclusiveKey, Where, OutDiagnostics);

	if (Object.HasField(StartExclusiveKey) && !Range.Start)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(FlagWithoutBoundFormat, *Where, StartExclusiveKey, StartKey));
	}
	if (Object.HasField(EndInclusiveKey) && !Range.End)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(FlagWithoutBoundFormat, *Where, EndInclusiveKey, EndKey));
	}
	if (Range.Start && Range.End)
	{
		const bool bReversed = *Range.Start > *Range.End;
		const bool bEmptyPoint = *Range.Start == *Range.End && (Range.bStartExclusive || !Range.bEndInclusive);
		if (bReversed || bEmptyPoint)
		{
			AddInvalidState(OutDiagnostics, FString::Printf(EmptyRangeFormat, *Where));
		}
	}
	OutTrack.Range = Range;
}

static FString KindList()
{
	TArray<FString> Names;
	for (const FAgentWidgetAnimationTrackKind* Kind : AgentWidgetAnimationTrackKinds::All())
	{
		Names.Add(Kind->Kind());
	}
	return FString::Join(Names, KindListSeparator);
}

static void ParseTrack(const FJsonValue& TrackValue, const FString& Where, FAgentWidgetAnimationState& OutState, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	if (TrackValue.Type != EJson::Object)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(TrackNotObjectFormat, *Where));
		return;
	}
	const FJsonObject& Object = *TrackValue.AsObject();

	FAgentWidgetAnimationTrackState Track;
	FString Widget;
	if (ReadString(Object, WidgetKey, Where, true, Widget, OutDiagnostics))
	{
		Track.Widget = FName(*Widget);
	}
	if (const TSharedPtr<FJsonValue> RangeValue = FindTypedField(Object, RangeKey, EJson::Object, Where, false, OutDiagnostics))
	{
		ParseRange(*RangeValue->AsObject(), FString::Printf(RangeWhereFormat, *Where), Track, OutDiagnostics);
	}

	if (!ReadString(Object, KindKey, Where, true, Track.Kind, OutDiagnostics))
	{
		return;
	}
	const FAgentWidgetAnimationTrackKind* Kind = AgentWidgetAnimationTrackKinds::FindByKind(Track.Kind);
	if (!Kind)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(UnknownKindFormat, *Where, *Track.Kind, *KindList()));
		return;
	}
	Kind->Parse(Object, Where, Track, OutDiagnostics);
	OutState.Tracks.Add(MoveTemp(Track));
}

static TSharedRef<FJsonObject> RangeToJson(const FAgentWidgetAnimationRange& Range)
{
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	if (Range.Start)
	{
		Object->SetNumberField(StartKey, *Range.Start);
		if (Range.bStartExclusive)
		{
			Object->SetBoolField(StartExclusiveKey, true);
		}
	}
	if (Range.End)
	{
		Object->SetNumberField(EndKey, *Range.End);
		if (Range.bEndInclusive)
		{
			Object->SetBoolField(EndInclusiveKey, true);
		}
	}
	return Object;
}

static TSharedRef<FJsonValue> TrackToJson(const FAgentWidgetAnimationTrackState& Track)
{
	const FAgentWidgetAnimationTrackKind* Kind = AgentWidgetAnimationTrackKinds::FindByKind(Track.Kind);
	checkf(Kind, UnknownKindFormat, *Track.Widget.ToString(), *Track.Kind, *KindList());

	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetStringField(WidgetKey, Track.Widget.ToString());
	Object->SetStringField(KindKey, Track.Kind);
	if (Track.Range)
	{
		Object->SetObjectField(RangeKey, RangeToJson(*Track.Range));
	}
	Kind->ToJson(Track, *Object);
	return MakeShared<FJsonValueObject>(Object);
}

}

bool FAgentWidgetAnimationState::ParseJson(const FString& JsonText, FAgentWidgetAnimationState& OutState, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationStateLocal;
	using namespace AgentWidgetAnimationTrackKindUtils;

	const int32 InitialDiagnostics = OutDiagnostics.Num();
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root)
	{
		AddInvalidState(OutDiagnostics, FString::Printf(NotAnObjectFormat, *Reader->GetErrorMessage()));
		return false;
	}

	const FString Where(StateWhere);
	ReadString(*Root, LabelKey, Where, true, OutState.Label, OutDiagnostics);
	if (ReadString(*Root, WidgetBlueprintKey, Where, true, OutState.WidgetBlueprint, OutDiagnostics)
		&& !FPackageName::IsValidLongPackageName(FPackageName::ObjectPathToPackageName(OutState.WidgetBlueprint)))
	{
		AddInvalidState(OutDiagnostics, FString::Printf(InvalidBlueprintPathFormat, *OutState.WidgetBlueprint));
	}
	ReadString(*Root, AnimationKey, Where, true, OutState.Animation, OutDiagnostics);
	if (const TSharedPtr<FJsonValue> Create = FindTypedField(*Root, CreateKey, EJson::Boolean, Where, true, OutDiagnostics))
	{
		OutState.bCreate = Create->AsBool();
	}
	ReadNumber(*Root, DisplayRateKey, Where, true, OutState.DisplayRate, OutDiagnostics);
	ReadNumber(*Root, LengthKey, Where, true, OutState.Length, OutDiagnostics);

	if (const TSharedPtr<FJsonValue> Tracks = FindTypedField(*Root, TracksKey, EJson::Array, Where, true, OutDiagnostics))
	{
		const TArray<TSharedPtr<FJsonValue>>& TrackValues = Tracks->AsArray();
		for (int32 Index = 0; Index < TrackValues.Num(); ++Index)
		{
			ParseTrack(*TrackValues[Index], FString::Printf(TrackWhereFormat, Index), OutState, OutDiagnostics);
		}
	}

	return OutDiagnostics.Num() == InitialDiagnostics;
}

FString FAgentWidgetAnimationState::ToJson() const
{
	using namespace AgentWidgetAnimationStateLocal;

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(LabelKey, Label);
	Root->SetStringField(WidgetBlueprintKey, WidgetBlueprint);
	Root->SetStringField(AnimationKey, Animation);
	Root->SetBoolField(CreateKey, bCreate);
	Root->SetNumberField(DisplayRateKey, DisplayRate);
	Root->SetNumberField(LengthKey, Length);

	TArray<TSharedPtr<FJsonValue>> TrackValues;
	for (const FAgentWidgetAnimationTrackState& Track : Tracks)
	{
		TrackValues.Add(TrackToJson(Track));
	}
	Root->SetArrayField(TracksKey, TrackValues);

	FString Json;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
	verify(FJsonSerializer::Serialize(Root, Writer));
	return Json;
}

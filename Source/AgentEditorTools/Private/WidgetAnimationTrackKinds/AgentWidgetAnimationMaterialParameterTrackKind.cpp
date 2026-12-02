// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentMaterialParameterNames.h"
#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationTrackKind.h"
#include "Animation/MovieSceneWidgetMaterialTrack.h"
#include "Animation/WidgetMaterialTrackUtilities.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Components/Widget.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameters.h"
#include "Math/Color.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneParameterSection.h"

namespace AgentWidgetAnimationMaterialParameterTrackKindLocal
{

static constexpr TCHAR KindName[] = TEXT("materialParameter");
static constexpr TCHAR BrushKey[] = TEXT("brush");
static constexpr TCHAR ScalarsKey[] = TEXT("scalars");
static constexpr TCHAR ColorsKey[] = TEXT("colors");
static constexpr TCHAR ScalarPrefix[] = TEXT("scalar:");
static constexpr TCHAR ColorPrefix[] = TEXT("color:");
static constexpr TCHAR ColorChannelSeparator[] = TEXT(".");
static constexpr TCHAR BrushPathSeparator[] = TEXT(".");
static constexpr TCHAR IdentityPrefix[] = TEXT("brush:");
static constexpr TCHAR MemberWhereFormat[] = TEXT("%s.%s.%s");
static constexpr TCHAR BrushNotStringsFormat[] = TEXT("'brush' in %s must be an array of property names");
static constexpr TCHAR EmptyBrushFormat[] = TEXT("'brush' in %s must name at least one property");
static constexpr TCHAR ColorNotObjectFormat[] = TEXT("%s must be an object of r, g, b, a channels");
static constexpr TCHAR NoParametersFormat[] = TEXT("%s must animate at least one parameter in 'scalars' or 'colors'");
static constexpr TCHAR BrushMaterialNotFoundFormat[] = TEXT("%s: brush %s of %s does not resolve to a material");
static constexpr TCHAR UnknownParameterFormat[] = TEXT("%s: %s is not a global %s parameter of %s");
static constexpr TCHAR ScalarTypeName[] = TEXT("scalar");
static constexpr TCHAR VectorTypeName[] = TEXT("vector");
static constexpr TCHAR SampleBrushProperty[] = TEXT("Background");
static constexpr TCHAR SampleScalar[] = TEXT("Intensity");
static constexpr TCHAR SampleColor[] = TEXT("Tint");
static constexpr float SampleScalarBase = 1.0f;
static constexpr float SampleColorBase = 0.5f;
static constexpr const TCHAR* ColorChannelNames[] = { TEXT("r"), TEXT("g"), TEXT("b"), TEXT("a") };
static constexpr int32 ColorChannelCount = UE_ARRAY_COUNT(ColorChannelNames);

static FString ScalarChannel(const FString& Parameter)
{
	return ScalarPrefix + Parameter;
}

static FString ColorChannelPrefix(const FString& Parameter)
{
	return ColorPrefix + Parameter + ColorChannelSeparator;
}

template <typename CurvesType>
static auto& ColorChannelAt(CurvesType& Curves, int32 Index)
{
	switch (Index)
	{
	case 0:
		return Curves.RedCurve;
	case 1:
		return Curves.GreenCurve;
	case 2:
		return Curves.BlueCurve;
	case 3:
		return Curves.AlphaCurve;
	default:
		checkNoEntry();
		return Curves.AlphaCurve;
	}
}

static TArray<FString> ScalarParameters(const FAgentWidgetAnimationTrackState& Track)
{
	TArray<FString> Names;
	for (const auto& Entry : Track.Channels)
	{
		if (Entry.Key.StartsWith(ScalarPrefix, ESearchCase::CaseSensitive))
		{
			Names.Add(Entry.Key.RightChop(FCString::Strlen(ScalarPrefix)));
		}
	}
	return Names;
}

static TArray<FString> ColorParameters(const FAgentWidgetAnimationTrackState& Track)
{
	TArray<FString> Names;
	for (const auto& Entry : Track.Channels)
	{
		if (!Entry.Key.StartsWith(ColorPrefix, ESearchCase::CaseSensitive))
		{
			continue;
		}
		FString Parameter = Entry.Key.RightChop(FCString::Strlen(ColorPrefix));
		int32 SeparatorIndex = INDEX_NONE;
		verify(Parameter.FindLastChar(ColorChannelSeparator[0], SeparatorIndex));
		Names.AddUnique(Parameter.Left(SeparatorIndex));
	}
	return Names;
}

static void ParseBrush(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	const TSharedPtr<FJsonValue> Brush = FindTypedField(Json, BrushKey, EJson::Array, Where, true, OutDiagnostics);
	if (!Brush)
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>& Names = Brush->AsArray();
	if (Names.IsEmpty())
	{
		AddInvalidState(OutDiagnostics, FString::Printf(EmptyBrushFormat, *Where));
		return;
	}
	for (const TSharedPtr<FJsonValue>& Name : Names)
	{
		if (!Name || Name->Type != EJson::String)
		{
			AddInvalidState(OutDiagnostics, FString::Printf(BrushNotStringsFormat, *Where));
			return;
		}
		OutTrack.Brush.Add(FName(*Name->AsString()));
	}
}

static void ParseScalars(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	const TSharedPtr<FJsonValue> Scalars = FindTypedField(Json, ScalarsKey, EJson::Object, Where, false, OutDiagnostics);
	if (!Scalars)
	{
		return;
	}
	for (const auto& Entry : Scalars->AsObject()->Values)
	{
		TArray<FAgentWidgetAnimationKey> Keys;
		ParseKeys(*Entry.Value, FString::Printf(MemberWhereFormat, *Where, ScalarsKey, *Entry.Key), Keys, OutDiagnostics);
		OutTrack.Channels.Add(ScalarChannel(FString(*Entry.Key)), MoveTemp(Keys));
	}
}

static void ParseColors(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	using namespace AgentWidgetAnimationTrackKindUtils;

	const TSharedPtr<FJsonValue> Colors = FindTypedField(Json, ColorsKey, EJson::Object, Where, false, OutDiagnostics);
	if (!Colors)
	{
		return;
	}
	for (const auto& Entry : Colors->AsObject()->Values)
	{
		const FString ColorWhere = FString::Printf(MemberWhereFormat, *Where, ColorsKey, *Entry.Key);
		if (!Entry.Value || Entry.Value->Type != EJson::Object)
		{
			AddInvalidState(OutDiagnostics, FString::Printf(ColorNotObjectFormat, *ColorWhere));
			continue;
		}
		ParseChannels(*Entry.Value->AsObject(), ColorWhere, ColorChannelNames, ColorChannelPrefix(FString(*Entry.Key)), OutTrack, OutDiagnostics);
	}
}

static void CheckParameters(const TArray<FString>& Names, const TSet<FName>& Known, const TCHAR* TypeName, const UMaterialInterface& Material, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics)
{
	for (const FString& Name : Names)
	{
		if (!Known.Contains(FName(*Name)))
		{
			AgentWidgetAnimationTrackKindUtils::AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::UnknownMaterialParameter, FString::Printf(UnknownParameterFormat, *Where, *Name, TypeName, *Material.GetPathName()));
		}
	}
}

static bool HasOnlyScalarAndColorParameters(const UMovieSceneParameterSection& Section)
{
	return Section.GetBoolParameterNamesAndCurves().IsEmpty()
		&& Section.GetVector2DParameterNamesAndCurves().IsEmpty()
		&& Section.GetVectorParameterNamesAndCurves().IsEmpty()
		&& Section.GetTransformParameterNamesAndCurves().IsEmpty();
}

class FAgentWidgetAnimationMaterialParameterTrackKind final : public FAgentWidgetAnimationTrackKind
{
public:
	virtual const TCHAR* Kind() const override { return KindName; }

	virtual void Parse(const FJsonObject& Json, const FString& Where, FAgentWidgetAnimationTrackState& OutTrack, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override
	{
		ParseBrush(Json, Where, OutTrack, OutDiagnostics);
		ParseScalars(Json, Where, OutTrack, OutDiagnostics);
		ParseColors(Json, Where, OutTrack, OutDiagnostics);
		if (OutTrack.Channels.IsEmpty())
		{
			AgentWidgetAnimationTrackKindUtils::AddInvalidState(OutDiagnostics, FString::Printf(NoParametersFormat, *Where));
		}
	}

	virtual void ToJson(const FAgentWidgetAnimationTrackState& Track, FJsonObject& OutJson) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		TArray<TSharedPtr<FJsonValue>> Brush;
		for (const FName& Name : Track.Brush)
		{
			Brush.Add(MakeShared<FJsonValueString>(Name.ToString()));
		}
		OutJson.SetArrayField(BrushKey, Brush);

		const TSharedRef<FJsonObject> Scalars = MakeShared<FJsonObject>();
		for (const FString& Name : ScalarParameters(Track))
		{
			Scalars->SetField(Name, KeysToJson(Track.Channels.FindChecked(ScalarChannel(Name))));
		}
		OutJson.SetObjectField(ScalarsKey, Scalars);

		const TSharedRef<FJsonObject> Colors = MakeShared<FJsonObject>();
		for (const FString& Name : ColorParameters(Track))
		{
			Colors->SetObjectField(Name, ChannelsToJson(Track, ColorChannelNames, ColorChannelPrefix(Name)));
		}
		OutJson.SetObjectField(ColorsKey, Colors);
	}

	virtual void Validate(UWidget& Widget, const FAgentWidgetAnimationTrackState& Track, const FString& Where, TArray<FAgentWidgetAnimationStateDiagnostic>& OutDiagnostics) const override
	{
		const UMaterialInterface* Material = WidgetMaterialTrackUtilities::GetMaterialHandle(&Widget, Track.Brush).GetMaterial();
		if (!Material)
		{
			AgentWidgetAnimationTrackKindUtils::AddDiagnostic(OutDiagnostics, EAgentWidgetAnimationStateDiagnosticKind::BrushMaterialNotFound, FString::Printf(BrushMaterialNotFoundFormat, *Where, *FString::JoinBy(Track.Brush, BrushPathSeparator, [](const FName& Name) { return Name.ToString(); }), *Widget.GetName()));
			return;
		}
		CheckParameters(ScalarParameters(Track), AgentMaterialParameterNames::CollectGlobal(*Material, EMaterialParameterType::Scalar), ScalarTypeName, *Material, Where, OutDiagnostics);
		CheckParameters(ColorParameters(Track), AgentMaterialParameterNames::CollectGlobal(*Material, EMaterialParameterType::Vector), VectorTypeName, *Material, Where, OutDiagnostics);
	}

	virtual FString TrackIdentity(const FAgentWidgetAnimationTrackState& Track) const override
	{
		return IdentityPrefix + FString::JoinBy(Track.Brush, BrushPathSeparator, [](const FName& Name) { return Name.ToString(); });
	}

	virtual UMovieSceneSection* Build(UMovieScene& MovieScene, const FGuid& Binding, const FAgentWidgetAnimationTrackState& Track) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		UMovieSceneSection& Section = AddTrackWithSection(MovieScene, Binding, UMovieSceneWidgetMaterialTrack::StaticClass(), [&Track](UMovieSceneTrack& NewTrack)
		{
			CastChecked<UMovieSceneWidgetMaterialTrack>(&NewTrack)->SetBrushPropertyNamePath(Track.Brush);
		});
		UMovieSceneParameterSection* ParameterSection = CastChecked<UMovieSceneParameterSection>(&Section);
		const FFrameRate TickResolution = MovieScene.GetTickResolution();

		for (const FString& Name : ScalarParameters(Track))
		{
			const FName Parameter(*Name);
			ParameterSection->AddScalarParameterKey(Parameter, FFrameNumber(0), 0.0f);
			FScalarParameterNameAndCurve* Curve = ParameterSection->GetScalarParameterNamesAndCurves().FindByPredicate([Parameter](const FScalarParameterNameAndCurve& Candidate)
			{
				return Candidate.ParameterName == Parameter;
			});
			check(Curve);
			WriteChannel(Curve->ParameterCurve, Track.Channels.FindChecked(ScalarChannel(Name)), TickResolution);
		}

		for (const FString& Name : ColorParameters(Track))
		{
			const FName Parameter(*Name);
			ParameterSection->AddColorParameterKey(Parameter, FFrameNumber(0), FLinearColor::Black);
			FColorParameterNameAndCurves* Curves = ParameterSection->GetColorParameterNamesAndCurves().FindByPredicate([Parameter](const FColorParameterNameAndCurves& Candidate)
			{
				return Candidate.ParameterName == Parameter;
			});
			check(Curves);
			for (int32 Index = 0; Index < ColorChannelCount; ++Index)
			{
				const TArray<FAgentWidgetAnimationKey>* Keys = Track.Channels.Find(MakeChannelName(ColorChannelPrefix(Name), ColorChannelNames[Index]));
				WriteChannel(ColorChannelAt(*Curves, Index), Keys ? *Keys : TArray<FAgentWidgetAnimationKey>(), TickResolution);
			}
		}
		return &Section;
	}

	virtual bool Recognizes(const UMovieSceneTrack& Track) const override
	{
		if (!AgentWidgetAnimationTrackKindUtils::IsTrackOfExactClass(Track, UMovieSceneWidgetMaterialTrack::StaticClass()))
		{
			return false;
		}
		for (const UMovieSceneSection* Section : Track.GetAllSections())
		{
			const UMovieSceneParameterSection* ParameterSection = Cast<UMovieSceneParameterSection>(Section);
			if (!ParameterSection || !HasOnlyScalarAndColorParameters(*ParameterSection))
			{
				return false;
			}
		}
		return true;
	}

	virtual void Read(const UMovieSceneTrack& Track, FAgentWidgetAnimationTrackState& OutTrack) const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		const UMovieSceneParameterSection* Section = CastChecked<UMovieSceneParameterSection>(&SingleSection(Track));
		const FFrameRate TickResolution = TickResolutionOf(Track);
		OutTrack.Brush = CastChecked<UMovieSceneWidgetMaterialTrack>(&Track)->GetBrushPropertyNamePath();

		for (const FScalarParameterNameAndCurve& Curve : Section->GetScalarParameterNamesAndCurves())
		{
			ReadChannel(Curve.ParameterCurve, TickResolution, ScalarChannel(Curve.ParameterName.ToString()), OutTrack);
		}
		for (const FColorParameterNameAndCurves& Curves : Section->GetColorParameterNamesAndCurves())
		{
			ReadChannels(ColorChannelNames, ColorChannelPrefix(Curves.ParameterName.ToString()), [&Curves](int32 Index) -> const FMovieSceneFloatChannel&
			{
				return ColorChannelAt(Curves, Index);
			}, TickResolution, OutTrack);
		}
	}

	virtual FAgentWidgetAnimationTrackState MakeSample() const override
	{
		using namespace AgentWidgetAnimationTrackKindUtils;

		FAgentWidgetAnimationTrackState Track;
		Track.Kind = KindName;
		Track.Brush.Add(SampleBrushProperty);
		Track.Channels.Add(ScalarChannel(SampleScalar), MakeSampleKeys(SampleScalarBase));
		for (int32 Index = 0; Index < ColorChannelCount; ++Index)
		{
			Track.Channels.Add(MakeChannelName(ColorChannelPrefix(SampleColor), ColorChannelNames[Index]), MakeSampleKeys(SampleColorBase + Index));
		}
		return Track;
	}
};

}

namespace AgentWidgetAnimationTrackKindRegistry
{

const FAgentWidgetAnimationTrackKind& MaterialParameterTrackKind()
{
	static const AgentWidgetAnimationMaterialParameterTrackKindLocal::FAgentWidgetAnimationMaterialParameterTrackKind Instance;
	return Instance;
}

}

// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentWidgetAnimationState.h"
#include "AgentWidgetAnimationStateResult.h"
#include "CQTest.h"

namespace WidgetAnimationStateParserTests
{

static constexpr TCHAR ValidState[] = TEXT(R"({
	"label": "Parser test",
	"widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X",
	"animation": "Anim_Gain",
	"create": true,
	"displayRate": 30,
	"length": 0.4,
	"tracks": [
		{ "widget": "Text_Amount", "kind": "opacity",
			"keys": [ { "time": 0, "value": 0, "interp": "cubic", "tangentMode": "user", "arriveTangent": 1.5, "leaveTangent": 2 }, { "time": 0.2, "value": 1 } ] },
		{ "widget": "Text_Amount", "kind": "renderTransform", "range": { "start": 0.1, "end": 0.3, "endInclusive": true },
			"channels": { "scaleX": [ { "time": 0.1, "value": 1, "interp": "linear" } ], "scaleY": [] } },
		{ "widget": "Text_Amount", "kind": "color", "property": "ColorAndOpacity", "range": { "start": 0.05, "startExclusive": true },
			"channels": { "r": [ { "time": 0, "value": 1, "interp": "constant" } ], "a": [ { "time": 0, "value": 0.5 } ] } },
		{ "widget": "Border_Frame", "kind": "margin", "property": "Padding",
			"channels": { "left": [ { "time": 0, "value": 4 } ] } },
		{ "widget": "Image_Glow", "kind": "materialParameter", "brush": ["Brush"],
			"scalars": { "Intensity": [ { "time": 0, "value": 2 } ] }, "colors": { "Tint": { "g": [ { "time": 0.1, "value": 0.25 } ] } } }
	]
})");

static constexpr TCHAR UnknownKindState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "visibility", "keys": [] } ]
})");

static constexpr TCHAR UnknownInterpState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "opacity", "keys": [ { "time": 0, "value": 1, "interp": "bezier" } ] } ]
})");

static constexpr TCHAR UnknownChannelState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "renderTransform", "channels": { "skew": [] } } ]
})");

static constexpr TCHAR MissingPropertyState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "color", "channels": { "r": [] } } ]
})");

static constexpr TCHAR MissingBrushState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Image_Glow", "kind": "materialParameter", "scalars": {} } ]
})");

static constexpr TCHAR ValueTypeMismatchState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "opacity", "keys": [ { "time": 0, "value": "1" } ] } ]
})");

static constexpr TCHAR MissingKeyState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30,
	"tracks": []
})");

static constexpr TCHAR TangentOnLinearKeyState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "opacity", "keys": [ { "time": 0, "value": 1, "interp": "linear", "arriveTangent": 1 } ] } ]
})");

static constexpr TCHAR EmptyChannelsState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Text_Amount", "kind": "renderTransform", "channels": {} } ]
})");

static constexpr TCHAR EmptyColorParameterState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Image_Glow", "kind": "materialParameter", "brush": ["Brush"],
		"scalars": { "Intensity": [ { "time": 0, "value": 2 } ] }, "colors": { "Tint": {} } } ]
})");

static constexpr TCHAR NoMaterialParametersState[] = TEXT(R"({
	"label": "", "widgetBlueprint": "/Temp/ParserTest/WBP_X.WBP_X", "animation": "Anim", "create": false, "displayRate": 30, "length": 1,
	"tracks": [ { "widget": "Image_Glow", "kind": "materialParameter", "brush": ["Brush"], "scalars": {}, "colors": {} } ]
})");

static constexpr TCHAR KeysChannel[] = TEXT("keys");
static constexpr TCHAR ScaleXChannel[] = TEXT("scaleX");
static constexpr TCHAR ScaleYChannel[] = TEXT("scaleY");
static constexpr TCHAR RedChannel[] = TEXT("r");
static constexpr TCHAR ColorProperty[] = TEXT("ColorAndOpacity");
static constexpr TCHAR MarginProperty[] = TEXT("Padding");
static constexpr TCHAR IntensityChannel[] = TEXT("scalar:Intensity");
static constexpr TCHAR TintGreenChannel[] = TEXT("color:Tint.g");
static constexpr int32 TrackCount = 5;
static constexpr double Length = 0.4;
static constexpr double DisplayRate = 30.0;
static constexpr double SecondKeyTime = 0.2;
static constexpr double ArriveTangent = 1.5;
static constexpr double LeaveTangent = 2.0;
static constexpr double RangeStart = 0.1;
static constexpr double RangeEnd = 0.3;
static constexpr double ColorRangeStart = 0.05;

static bool HasOnlyInvalidState(const TArray<FAgentWidgetAnimationStateDiagnostic>& Diagnostics)
{
	return !Diagnostics.IsEmpty() && !Diagnostics.ContainsByPredicate([](const FAgentWidgetAnimationStateDiagnostic& Diagnostic)
	{
		return Diagnostic.Kind != EAgentWidgetAnimationStateDiagnosticKind::InvalidState;
	});
}

static bool RejectsAsInvalidState(const TCHAR* Json)
{
	FAgentWidgetAnimationState State;
	TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;
	return !FAgentWidgetAnimationState::ParseJson(Json, State, Diagnostics) && HasOnlyInvalidState(Diagnostics);
}

TEST_CLASS(WidgetAnimationStateParser, "AgentEditorTools.Unit.WidgetAnimationState")
{
	TEST_METHOD(ValidStateParsesEveryTrack)
	{
		FAgentWidgetAnimationState State;
		TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;

		ASSERT_THAT(IsTrue(FAgentWidgetAnimationState::ParseJson(ValidState, State, Diagnostics)));
		ASSERT_THAT(IsTrue(Diagnostics.IsEmpty()));
		ASSERT_THAT(IsTrue(State.bCreate));
		ASSERT_THAT(IsNear(DisplayRate, State.DisplayRate, KINDA_SMALL_NUMBER));
		ASSERT_THAT(IsNear(Length, State.Length, KINDA_SMALL_NUMBER));
		ASSERT_THAT(AreEqual(TrackCount, State.Tracks.Num()));

		const TArray<FAgentWidgetAnimationKey>& OpacityKeys = State.Tracks[0].Channels.FindChecked(KeysChannel);
		ASSERT_THAT(AreEqual(2, OpacityKeys.Num()));
		ASSERT_THAT(IsTrue(OpacityKeys[0].TangentMode == EAgentWidgetAnimationTangentMode::User));
		ASSERT_THAT(IsNear(ArriveTangent, OpacityKeys[0].ArriveTangent, KINDA_SMALL_NUMBER));
		ASSERT_THAT(IsNear(LeaveTangent, OpacityKeys[0].LeaveTangent, KINDA_SMALL_NUMBER));
		ASSERT_THAT(IsTrue(OpacityKeys[1].Interp == EAgentWidgetAnimationInterp::Cubic));
		ASSERT_THAT(IsTrue(OpacityKeys[1].TangentMode == EAgentWidgetAnimationTangentMode::Auto));
		ASSERT_THAT(IsNear(SecondKeyTime, OpacityKeys[1].Time, KINDA_SMALL_NUMBER));

		const FAgentWidgetAnimationTrackState& Transform = State.Tracks[1];
		ASSERT_THAT(IsTrue(Transform.Range.IsSet()));
		ASSERT_THAT(IsNear(RangeStart, *Transform.Range->Start, KINDA_SMALL_NUMBER));
		ASSERT_THAT(IsNear(RangeEnd, *Transform.Range->End, KINDA_SMALL_NUMBER));
		ASSERT_THAT(IsTrue(Transform.Range->bEndInclusive));
		ASSERT_THAT(IsFalse(Transform.Range->bStartExclusive));
		ASSERT_THAT(IsTrue(Transform.Channels.Contains(ScaleYChannel)));
		ASSERT_THAT(IsTrue(Transform.Channels.FindChecked(ScaleXChannel)[0].Interp == EAgentWidgetAnimationInterp::Linear));

		const FAgentWidgetAnimationTrackState& Color = State.Tracks[2];
		ASSERT_THAT(AreEqual(FName(ColorProperty), Color.Property));
		ASSERT_THAT(IsNear(ColorRangeStart, *Color.Range->Start, KINDA_SMALL_NUMBER));
		ASSERT_THAT(IsTrue(Color.Range->bStartExclusive));
		ASSERT_THAT(IsFalse(Color.Range->End.IsSet()));
		ASSERT_THAT(IsTrue(Color.Channels.FindChecked(RedChannel)[0].Interp == EAgentWidgetAnimationInterp::Constant));

		ASSERT_THAT(AreEqual(FName(MarginProperty), State.Tracks[3].Property));
		ASSERT_THAT(IsFalse(State.Tracks[3].Range.IsSet()));

		const FAgentWidgetAnimationTrackState& Material = State.Tracks[4];
		ASSERT_THAT(AreEqual(1, Material.Brush.Num()));
		ASSERT_THAT(IsTrue(Material.Channels.Contains(IntensityChannel)));
		ASSERT_THAT(IsTrue(Material.Channels.Contains(TintGreenChannel)));
	}

	TEST_METHOD(UnknownKindIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(UnknownKindState)));
	}

	TEST_METHOD(UnknownInterpIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(UnknownInterpState)));
	}

	TEST_METHOD(UnknownChannelIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(UnknownChannelState)));
	}

	TEST_METHOD(MissingPropertyIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(MissingPropertyState)));
	}

	TEST_METHOD(MissingBrushIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(MissingBrushState)));
	}

	TEST_METHOD(ValueTypeMismatchIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(ValueTypeMismatchState)));
	}

	TEST_METHOD(MissingKeyIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(MissingKeyState)));
	}

	TEST_METHOD(TangentOnNonCubicKeyIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(TangentOnLinearKeyState)));
	}

	TEST_METHOD(EmptyChannelsIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(EmptyChannelsState)));
	}

	TEST_METHOD(EmptyColorParameterIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(EmptyColorParameterState)));
	}

	TEST_METHOD(NoMaterialParametersIsInvalidState)
	{
		ASSERT_THAT(IsTrue(RejectsAsInvalidState(NoMaterialParametersState)));
	}

	TEST_METHOD(SerializedStateParsesBackToSameState)
	{
		FAgentWidgetAnimationState State;
		FAgentWidgetAnimationState Reparsed;
		TArray<FAgentWidgetAnimationStateDiagnostic> Diagnostics;

		ASSERT_THAT(IsTrue(FAgentWidgetAnimationState::ParseJson(ValidState, State, Diagnostics)));
		ASSERT_THAT(IsTrue(FAgentWidgetAnimationState::ParseJson(State.ToJson(), Reparsed, Diagnostics)));
		ASSERT_THAT(IsTrue(Diagnostics.IsEmpty()));
		ASSERT_THAT(AreEqual(State.Tracks.Num(), Reparsed.Tracks.Num()));
		for (int32 Index = 0; Index < State.Tracks.Num(); ++Index)
		{
			ASSERT_THAT(AreEqual(State.Tracks[Index].Channels.Num(), Reparsed.Tracks[Index].Channels.Num()));
			ASSERT_THAT(AreEqual(State.Tracks[Index].Range.IsSet(), Reparsed.Tracks[Index].Range.IsSet()));
		}
	}
};

}

#endif

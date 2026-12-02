// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#if WITH_AUTOMATION_TESTS

#include "AgentInputStamp.h"
#include "CQTest.h"
#include "Materials/MaterialFunction.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace AgentInputStampContractTests
{

static constexpr TCHAR TestPackageRoot[] = TEXT("/Temp/AgentInputStampTests/");
static constexpr TCHAR ToolKind[] = TEXT("TestTool");
static constexpr TCHAR OtherToolKind[] = TEXT("OtherTestTool");
static constexpr TCHAR Input[] = TEXT("{\"value\": 1}");
static constexpr TCHAR OtherInput[] = TEXT("{\"value\": 2}");
static constexpr int32 FormatVersion = 1;
static constexpr int32 OtherFormatVersion = 2;
static constexpr TCHAR FirstObjectName[] = TEXT("MF_First");
static constexpr TCHAR SecondObjectName[] = TEXT("MF_Second");

TEST_CLASS(AgentInputStampContract, "AgentEditorTools.Unit.InputStamp")
{
	UMaterialFunction* First = nullptr;
	UMaterialFunction* Second = nullptr;

	BEFORE_EACH()
	{
		UPackage* Package = CreatePackage(*(FString(TestPackageRoot) + FGuid::NewGuid().ToString()));
		First = NewObject<UMaterialFunction>(Package, FirstObjectName, RF_Public | RF_Standalone);
		Second = NewObject<UMaterialFunction>(Package, SecondObjectName, RF_Public | RF_Standalone);
	}

	AFTER_EACH()
	{
		for (UObject* Object : TArray<UObject*>{ First, Second })
		{
			Object->ClearFlags(RF_Public | RF_Standalone);
			Object->MarkAsGarbage();
		}
	}

	TEST_METHOD(SameInputMakesSameStamp)
	{
		ASSERT_THAT(AreEqual(AgentInputStamp::Make(ToolKind, FormatVersion, Input), AgentInputStamp::Make(ToolKind, FormatVersion, Input)));
	}

	TEST_METHOD(ChangingAnyPartMakesOtherStamp)
	{
		const FString Stamp = AgentInputStamp::Make(ToolKind, FormatVersion, Input);

		ASSERT_THAT(AreNotEqual(Stamp, AgentInputStamp::Make(ToolKind, FormatVersion, OtherInput)));
		ASSERT_THAT(AreNotEqual(Stamp, AgentInputStamp::Make(OtherToolKind, FormatVersion, Input)));
		ASSERT_THAT(AreNotEqual(Stamp, AgentInputStamp::Make(ToolKind, OtherFormatVersion, Input)));
	}

	TEST_METHOD(WrittenStampMatchesUntilCleared)
	{
		const FString Stamp = AgentInputStamp::Make(ToolKind, FormatVersion, Input);
		ASSERT_THAT(IsFalse(AgentInputStamp::Matches(*First, Stamp)));

		AgentInputStamp::Write(*First, Stamp);
		ASSERT_THAT(IsTrue(AgentInputStamp::Matches(*First, Stamp)));
		ASSERT_THAT(IsFalse(AgentInputStamp::Matches(*First, AgentInputStamp::Make(ToolKind, FormatVersion, OtherInput))));

		AgentInputStamp::Clear(*First);
		ASSERT_THAT(IsFalse(AgentInputStamp::Matches(*First, Stamp)));
	}

	TEST_METHOD(ObjectsInOnePackageKeepTheirOwnStamps)
	{
		const FString FirstStamp = AgentInputStamp::Make(ToolKind, FormatVersion, Input);
		const FString SecondStamp = AgentInputStamp::Make(ToolKind, FormatVersion, OtherInput);

		AgentInputStamp::Write(*First, FirstStamp);
		AgentInputStamp::Write(*Second, SecondStamp);
		ASSERT_THAT(IsTrue(AgentInputStamp::Matches(*First, FirstStamp)));
		ASSERT_THAT(IsTrue(AgentInputStamp::Matches(*Second, SecondStamp)));
		ASSERT_THAT(IsFalse(AgentInputStamp::Matches(*First, SecondStamp)));

		AgentInputStamp::Clear(*First);
		ASSERT_THAT(IsFalse(AgentInputStamp::Matches(*First, FirstStamp)));
		ASSERT_THAT(IsTrue(AgentInputStamp::Matches(*Second, SecondStamp)));
	}
};

}

#endif

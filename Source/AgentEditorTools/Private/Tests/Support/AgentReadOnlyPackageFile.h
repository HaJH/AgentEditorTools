// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

class FAgentReadOnlyPackageFile
{
public:
	FAgentReadOnlyPackageFile(FAutomationTestBase& Test, const UPackage& Package)
		: Filename(FPackageName::LongPackageNameToFilename(Package.GetName(), FPackageName::GetAssetPackageExtension()))
	{
		static constexpr TCHAR Placeholder[] = TEXT("read-only placeholder");
		static constexpr TCHAR ReadOnlyError[] = TEXT("as it is read only");

		Test.AddExpectedError(ReadOnlyError, EAutomationExpectedErrorFlags::Contains, 1);
		verify(FFileHelper::SaveStringToFile(Placeholder, *Filename));
		verify(FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*Filename, true));
	}

	~FAgentReadOnlyPackageFile()
	{
		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		PlatformFile.SetReadOnly(*Filename, false);
		PlatformFile.DeleteFile(*Filename);
	}

	FAgentReadOnlyPackageFile(const FAgentReadOnlyPackageFile&) = delete;
	FAgentReadOnlyPackageFile& operator=(const FAgentReadOnlyPackageFile&) = delete;
	FAgentReadOnlyPackageFile(FAgentReadOnlyPackageFile&&) = delete;
	FAgentReadOnlyPackageFile& operator=(FAgentReadOnlyPackageFile&&) = delete;

private:
	FString Filename;
};

#endif

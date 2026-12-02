// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentInputStamp.h"

#include "AgentEditorAssetUtils.h"
#include "Containers/StringConv.h"
#include "Misc/SecureHash.h"
#include "UObject/MetaData.h"
#include "UObject/Object.h"
#include "UObject/Package.h"

namespace AgentInputStampLocal
{

static constexpr TCHAR MetaDataKey[] = TEXT("AgentEditorTools.InputStamp");
static constexpr TCHAR StampFormat[] = TEXT("%.*s/%d/%s");

static FMetaData& MetaDataOf(const UObject& Target)
{
	return Target.GetPackage()->GetMetaData();
}

}

FString AgentInputStamp::Make(FStringView ToolKind, int32 FormatVersion, FStringView CanonicalInput)
{
	const auto Utf8Input = StringCast<UTF8CHAR>(CanonicalInput.GetData(), CanonicalInput.Len());
	const FSHAHash Hash = FSHA1::HashBuffer(Utf8Input.Get(), Utf8Input.Length());
	return FString::Printf(AgentInputStampLocal::StampFormat, ToolKind.Len(), ToolKind.GetData(), FormatVersion, *Hash.ToString());
}

bool AgentInputStamp::Matches(const UObject& Target, const FString& Stamp)
{
	const FString* Stored = AgentInputStampLocal::MetaDataOf(Target).FindValue(&Target, AgentInputStampLocal::MetaDataKey);
	return Stored && *Stored == Stamp;
}

void AgentInputStamp::Write(UObject& Target, const FString& Stamp)
{
	AgentInputStampLocal::MetaDataOf(Target).SetValue(&Target, AgentInputStampLocal::MetaDataKey, *Stamp);
}

void AgentInputStamp::Clear(UObject& Target)
{
	AgentInputStampLocal::MetaDataOf(Target).RemoveValue(&Target, AgentInputStampLocal::MetaDataKey);
}

bool AgentInputStamp::SaveAndStamp(UObject& SaveTarget, UObject& StampTarget, const FString& Stamp, bool bStamp)
{
	if (bStamp)
	{
		Write(StampTarget, Stamp);
	}
	else
	{
		Clear(StampTarget);
	}
	const bool bSaved = AgentEditorAssetUtils::SaveAssetPackage(SaveTarget);
	if (!bSaved)
	{
		Clear(StampTarget);
	}
	return bSaved;
}

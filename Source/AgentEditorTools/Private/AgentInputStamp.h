// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UObject;

namespace AgentInputStamp
{

FString Make(FStringView ToolKind, int32 FormatVersion, FStringView CanonicalInput);

bool Matches(const UObject& Target, const FString& Stamp);

void Write(UObject& Target, const FString& Stamp);

void Clear(UObject& Target);

bool SaveAndStamp(UObject& SaveTarget, UObject& StampTarget, const FString& Stamp, bool bStamp);

}

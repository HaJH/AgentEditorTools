// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
enum class EMaterialParameterType : uint8;

namespace AgentMaterialParameterNames
{

TSet<FName> CollectGlobal(const UMaterialInterface& Source, EMaterialParameterType Type);

}

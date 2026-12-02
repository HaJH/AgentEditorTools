// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#pragma once

#include "AgentGraphImportResult.h"
#include "CoreMinimal.h"

class UNiagaraScript;

class FAgentNiagaraGraphImporter
{
public:
	static FAgentGraphImportResult Import(UNiagaraScript& Script, const FString& Text, bool bReplace, bool bSave, bool bForce, FAgentGraphImportResult& Result);
};

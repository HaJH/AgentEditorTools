// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentMaterialParameterNames.h"

#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameters.h"
#include "Misc/Guid.h"

TSet<FName> AgentMaterialParameterNames::CollectGlobal(const UMaterialInterface& Source, EMaterialParameterType Type)
{
	TArray<FMaterialParameterInfo> ParameterInfos;
	TArray<FGuid> ParameterIds;
	Source.GetAllParameterInfoOfType(Type, ParameterInfos, ParameterIds);

	TSet<FName> Names;
	for (const FMaterialParameterInfo& ParameterInfo : ParameterInfos)
	{
		if (ParameterInfo.Association == EMaterialParameterAssociation::GlobalParameter)
		{
			Names.Add(ParameterInfo.Name);
		}
	}
	return Names;
}

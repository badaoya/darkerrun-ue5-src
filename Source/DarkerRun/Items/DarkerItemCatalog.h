#pragma once

#include "Items/DarkerItemTypes.h"

namespace DarkerItems
{
    const FDarkerItemDefinition* Find(FName Id);
    FDarkerItemInstance Create(FName Id, int32 Count = 1);
    const TArray<FDarkerItemYield>& HideoutOpenOutputs(const FDarkerItemDefinition& Definition, int32 TableVersion);
    FLinearColor RarityColor(EDarkerItemRarity Rarity);
    FString Name(FName Id);
}

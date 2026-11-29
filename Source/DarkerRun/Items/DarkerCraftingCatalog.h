#pragma once

#include "Items/DarkerItemTypes.h"

struct FDarkerInventoryState;

struct FDarkerRecipe
{
    FName Product;
    int32 Tier;
    int32 Ore;
    int32 Gold;
    FName Sigil;
    FDarkerItemAffix Affix;
};

struct FDarkerEquipmentBonuses
{
    float DamageMultiplier = 1.f;
    float PoiseMultiplier = 1.f;
    float BlockCostMultiplier = 1.f;
    int32 BonusHealth = 0;
};

namespace DarkerCrafting
{
    TConstArrayView<FDarkerRecipe> Recipes();
    int32 CountMaterials(const FDarkerInventoryState& Inventory, FName Item);
    FString MissingMaterials(const FDarkerRecipe& Recipe, const FDarkerInventoryState& Inventory, int32 Tier);
    bool Forge(FDarkerInventoryState& Inventory, int32 Tier, FName Product, FString& Error);
    FString AffixText(const FDarkerItemAffix& Affix);
    FDarkerEquipmentBonuses EquipmentBonuses(const FDarkerInventoryState& Inventory);
}

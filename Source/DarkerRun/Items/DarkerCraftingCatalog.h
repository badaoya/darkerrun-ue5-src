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

struct FDarkerUpgrade
{
    FName Stone;
    int32 StoneCount;
    int32 Gold;
    int32 Tier;
    float DamageMultiplier;
    float PoiseBonus;
};

struct FDarkerInfusionRule
{
    FName Whetblade;
    int32 Tier;
    float DamageMultiplier;
    float PoiseBonus;
    float CooldownMultiplier;
    float WeightDelta;
    ECombatStatus Status = ECombatStatus::None;
    float Buildup = 0.f;
};

struct FDarkerBossBlueprint
{
    FName Remembrance;
    FName Weapon;
    int32 Ore;
    int32 Gold;
    FName Stone;
    int32 StoneCount;
};

namespace DarkerCrafting
{
    TConstArrayView<FDarkerRecipe> Recipes();
    int32 CountMaterials(const FDarkerInventoryState& Inventory, FName Item);
    FString MissingMaterials(const FDarkerRecipe& Recipe, const FDarkerInventoryState& Inventory, int32 Tier);
    bool Forge(FDarkerInventoryState& Inventory, int32 Tier, FName Product, FString& Error);
    FString AffixText(const FDarkerItemAffix& Affix);
    const FDarkerUpgrade* Upgrade(int32 Level);
    int32 UpgradeGoldCost(const FDarkerUpgrade& Level, bool bSomberWhetblade);
    inline constexpr int32 InfusionOreCost = 1;
    inline constexpr int32 InfusionGoldCost = 25;
    const FDarkerInfusionRule& Infusion(EDarkerInfusion Id);
    TConstArrayView<FDarkerBossBlueprint> BossBlueprints();
    FCombatEquipment EquipmentBonuses(const FDarkerInventoryState& Inventory);
    FCombatEquipment WeaponPreview(const FDarkerInventoryState& Inventory, const FDarkerItemInstance& Weapon);
}

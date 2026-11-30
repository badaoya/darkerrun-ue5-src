#pragma once

#include "CoreMinimal.h"
#include "CombatHit.h"
#include "UObject/SoftObjectPtr.h"
#include "DarkerItemTypes.generated.h"

class UTexture2D;

UENUM()
enum class EDarkerItemCategory : uint8
{
    Weapon, Shield, OffHandTool, Head, Chest, Hands, Legs, Talisman,
    Reliquary, Sigil, Stone, Whetblade, Remembrance, Material, Currency, Consumable, Treasure
};

UENUM()
enum class EDarkerItemRarity : uint8 { Common, Uncommon, Rare, Epic, Legendary };

UENUM()
enum class EDarkerEquipSlot : uint8 { None, MainHand, OffHand, Head, Chest, Hands, Legs, Talisman1, Talisman2 };

UENUM()
enum class EDarkerInfusion : uint8 { Standard, Heavy, Keen, Blood, Frost };

USTRUCT()
struct FDarkerItemYield
{
    GENERATED_BODY()
    UPROPERTY() FName ItemId;
    UPROPERTY() int32 Count = 1;
};

USTRUCT()
struct FDarkerItemDefinition
{
    GENERATED_BODY()
    UPROPERTY() FName ItemId;
    UPROPERTY() FString DisplayName;
    UPROPERTY() FString Description;
    UPROPERTY() FIntPoint GridSize = FIntPoint(1, 1);
    UPROPERTY() float WeightKg = 0.f;
    UPROPERTY() int32 MaxStack = 1;
    UPROPERTY() EDarkerItemCategory Category = EDarkerItemCategory::Material;
    UPROPERTY() EDarkerItemRarity Rarity = EDarkerItemRarity::Common;
    UPROPERTY() EDarkerEquipSlot EquipSlot = EDarkerEquipSlot::None;
    UPROPERTY() bool bTwoHanded = false;
    UPROPERTY() float BaseDamage = 0.f;
    UPROPERTY() float BasePoiseDamage = 0.f;
    UPROPERTY() float BlockMitigationPct = 0.f;
    UPROPERTY() float GuardPoise = 0.f;
    UPROPERTY() float ArmorDefense = 0.f;
    UPROPERTY() float ArmorPoise = 0.f;
    UPROPERTY() int32 BonusMaxHP = 0;
    UPROPERTY() FName SkillId;
    UPROPERTY() FString SkillName;
    UPROPERTY() float SkillCooldown = 0.f;
    UPROPERTY() ECombatStatus InnateStatus = ECombatStatus::None;
    UPROPERTY() float InnateStatusBuildup = 0.f;
    UPROPERTY() bool bCanInfuse = false;
    UPROPERTY() bool bCanBlock = false;
    UPROPERTY() bool bBossWeapon = false;
    UPROPERTY() FName UnlocksWeaponId;
    UPROPERTY() int32 Value = 0;
    UPROPERTY() TSoftObjectPtr<UTexture2D> Icon;
    UPROPERTY() TArray<FDarkerItemYield> FieldBreakOutputs;
    UPROPERTY() TArray<FDarkerItemYield> HideoutOpenOutputs;
};

USTRUCT()
struct FDarkerItemAffix
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName Id;
    UPROPERTY(SaveGame) int32 Tier = 0;
    UPROPERTY(SaveGame) float Value = 0.f;

    bool operator==(const FDarkerItemAffix& Other) const
    {
        return Id == Other.Id && Tier == Other.Tier && Value == Other.Value;
    }
};

USTRUCT()
struct FDarkerItemInstance
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid InstanceId;
    UPROPERTY(SaveGame) FName ItemId;
    UPROPERTY(SaveGame) int32 StackCount = 1;
    UPROPERTY(SaveGame) TArray<FName> InscriptionTags;
    UPROPERTY(SaveGame) TArray<FDarkerItemAffix> Affixes;
    UPROPERTY(SaveGame) int32 ReliquarySeed = 0;
    UPROPERTY(SaveGame) int32 ReliquaryTier = 0;
    UPROPERTY(SaveGame) int32 TableVersion = 1;
    UPROPERTY(SaveGame) int32 UpgradeLevel = 0;
    UPROPERTY(SaveGame) EDarkerInfusion Infusion = EDarkerInfusion::Standard;

    bool CanStackWith(const FDarkerItemInstance& Other) const;
};

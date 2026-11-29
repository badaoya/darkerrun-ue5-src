#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "DarkerItemTypes.generated.h"

class UTexture2D;

UENUM()
enum class EDarkerItemCategory : uint8
{
    Weapon, Shield, Armor, Reliquary, Sigil, Material, Currency, Consumable, Treasure
};

UENUM()
enum class EDarkerItemRarity : uint8 { Common, Uncommon, Rare, Epic };

UENUM()
enum class EDarkerEquipSlot : uint8 { None, MainHand, OffHand, Armor };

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

    bool CanStackWith(const FDarkerItemInstance& Other) const;
};

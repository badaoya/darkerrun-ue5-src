#pragma once

#include "Engine/DataAsset.h"
#include "Items/DarkerInventoryContainer.h"
#include "MonsterDefinition.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UWeaponAnimProfile;

USTRUCT(BlueprintType)
struct FMonsterDrop
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Loot") FName Item;
    UPROPERTY(EditAnywhere, Category="Loot") int32 Count = 1;
    UPROPERTY(EditAnywhere, Category="Loot", meta=(ClampMin="0", ClampMax="1")) float Chance = 1.f;
};

UCLASS(BlueprintType)
class UMonsterDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Monster") FName Id;
    UPROPERTY(EditAnywhere, Category="Monster") FText DisplayName;
    UPROPERTY(EditAnywhere, Category="Appearance") TObjectPtr<USkeletalMesh> Skin;
    UPROPERTY(EditAnywhere, Category="Appearance") TObjectPtr<UMaterialInterface> Tunic;
    UPROPERTY(EditAnywhere, Category="Combat") TObjectPtr<UWeaponAnimProfile> Weapon;
    UPROPERTY(EditAnywhere, Category="Combat") bool bShield = false;
    UPROPERTY(EditAnywhere, Category="Combat") float HP = 100.f;
    UPROPERTY(EditAnywhere, Category="Combat") float Poise = 100.f;
    UPROPERTY(EditAnywhere, Category="Combat") float AttackSpeed = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") float DamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") ECombatStatus InnateStatus = ECombatStatus::None;
    UPROPERTY(EditAnywhere, Category="Combat") float StatusBuildup = 0.f;
    UPROPERTY(EditAnywhere, Category="Combat") float DeflectedSeconds = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") TArray<int32> AttackOrder;
    UPROPERTY(EditAnywhere, Category="AI") float Speed = 160.f;
    UPROPERTY(EditAnywhere, Category="AI") float Sight = 820.f;
    UPROPERTY(EditAnywhere, Category="AI") float PatrolRadius = 190.f;
    UPROPERTY(EditAnywhere, Category="AI") float StrikeDistance = 142.f;
    UPROPERTY(EditAnywhere, Category="Loot") TArray<FMonsterDrop> Drops;

    static UMonsterDefinition* CreateNative(UObject* Outer, FName Id);
    FDarkerCorpseLoot RollLoot(FVector Ground, FRandomStream& Random) const;
};

#pragma once

#include "Engine/DataAsset.h"
#include "Extraction/DarkerRunTypes.h"
#include "MonsterDefinition.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UWeaponAnimProfile;

UENUM(BlueprintType)
enum class EMonsterRank : uint8 { Mob, Elite, Boss };

UENUM()
enum class EMonsterTechnique : uint8 { Melee, Bolt, Frenzy, Lunge, RotCloud, Boulder, GoldWave, BloodEruption, FrostNova, FrostBlink };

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
    UPROPERTY(EditAnywhere, Category="Monster") EDarkerMap MapId = EDarkerMap::Unknown;
    UPROPERTY(EditAnywhere, Category="Monster") EMonsterRank Rank = EMonsterRank::Mob;
    UPROPERTY(EditAnywhere, Category="Monster") FText DisplayName;
    UPROPERTY(EditAnywhere, Category="Monster") FText EnglishName;
    UPROPERTY(EditAnywhere, Category="Monster") FText StatusThreatText;
    UPROPERTY(EditAnywhere, Category="Monster") FText WeaknessText;
    UPROPERTY(EditAnywhere, Category="Monster") FText MovesetText;
    UPROPERTY(EditAnywhere, Category="Monster") FText Phase2Summary;
    UPROPERTY(EditAnywhere, Category="Appearance") TObjectPtr<USkeletalMesh> Skin;
    UPROPERTY(EditAnywhere, Category="Appearance") TObjectPtr<UMaterialInterface> Tunic;
    UPROPERTY(EditAnywhere, Category="Appearance") float VisualScale = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") TObjectPtr<UWeaponAnimProfile> Weapon;
    UPROPERTY(EditAnywhere, Category="Combat") EMonsterTechnique Technique = EMonsterTechnique::Melee;
    UPROPERTY(EditAnywhere, Category="Combat") bool bShield = false;
    UPROPERTY(EditAnywhere, Category="Combat") float MaxHP = 100.f;
    UPROPERTY(EditAnywhere, Category="Combat") float MaxPoise = 100.f;
    UPROPERTY(EditAnywhere, Category="Combat") float AttackSpeed = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") float DamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") ECombatStatus StatusType = ECombatStatus::None;
    UPROPERTY(EditAnywhere, Category="Combat") float StatusBuildup = 0.f;
    UPROPERTY(EditAnywhere, Category="Combat") float DeflectedSeconds = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") TArray<int32> AttackOrder;
    UPROPERTY(EditAnywhere, Category="AI") float Speed = 160.f;
    UPROPERTY(EditAnywhere, Category="AI") float Sight = 820.f;
    UPROPERTY(EditAnywhere, Category="AI") float PatrolRadius = 190.f;
    UPROPERTY(EditAnywhere, Category="AI") float StrikeDistance = 142.f;
    UPROPERTY(EditAnywhere, Category="Loot") TArray<FMonsterDrop> GuaranteedDrops;
    UPROPERTY(EditAnywhere, Category="Loot") TArray<FMonsterDrop> AdditionalDrops;

    static UMonsterDefinition* CreateNative(UObject* Outer, FName Id, bool bLoadAppearance = true);
    static TArray<FName> RegionalIds(EDarkerMap Map);
    bool BuildLoot(FDarkerCorpseLoot& Loot, FVector Ground, FRandomStream& Random, bool bMaxLoot = false) const;
};

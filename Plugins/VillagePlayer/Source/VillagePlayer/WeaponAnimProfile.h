#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WeaponAnimProfile.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USoundBase;
class UStaticMesh;

USTRUCT(BlueprintType)
struct FWeaponAttack
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Attack") TObjectPtr<UAnimSequence> Clip;
    UPROPERTY(EditAnywhere, Category="Attack") float ContactStart = 0.f;
    UPROPERTY(EditAnywhere, Category="Attack") float ContactEnd = 0.f;
    UPROPERTY(EditAnywhere, Category="Attack") float ChainTransition = 0.f;
    UPROPERTY(EditAnywhere, Category="Attack") float ChainClose = 0.f;
    UPROPERTY(EditAnywhere, Category="Attack") TObjectPtr<USoundBase> SwingSound;
};

UCLASS(BlueprintType)
class VILLAGEPLAYER_API UWeaponAnimProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Equipment") FName ItemId;
    UPROPERTY(EditAnywhere, Category="Equipment") bool bTwoHanded = false;
    UPROPERTY(EditAnywhere, Category="Equipment") bool bAlignBetweenHands = false;
    UPROPERTY(EditAnywhere, Category="Equipment") TObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, Category="Equipment") FTransform Grip = FTransform::Identity;
    UPROPERTY(EditAnywhere, Category="Equipment") FVector BladeBaseLocal = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Category="Equipment") FVector BladeTipLocal = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> Idle;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> ArmedMove;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> CrouchIdle;
    UPROPERTY(EditAnywhere, Category="Motion") TArray<FWeaponAttack> Attacks;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> GuardStart;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> GuardIdle;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> GuardBlock;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> GuardEnd;
    UPROPERTY(EditAnywhere, Category="Motion") FWeaponAttack GuardCounter;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> Deflected;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> Equip;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> Unequip;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> ShieldGuardStart;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> ShieldGuardEnd;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> ShieldEquip;
    UPROPERTY(EditAnywhere, Category="Motion") TObjectPtr<UAnimSequence> ShieldUnequip;
    UPROPERTY(EditAnywhere, Category="Combat") float AttackSpeed = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") float Damage = 20.f;
    UPROPERTY(EditAnywhere, Category="Combat") float PoiseDamage = 24.f;
    UPROPERTY(EditAnywhere, Category="Combat") float StaminaCost = 12.f;
    UPROPERTY(EditAnywhere, Category="Combat") float GuardCostMultiplier = 1.f;
    UPROPERTY(EditAnywhere, Category="Combat") TObjectPtr<USoundBase> HitSound;
    UPROPERTY(EditAnywhere, Category="Combat") TObjectPtr<USoundBase> BlockSound;

    static UWeaponAnimProfile* CreateNative(UObject* Outer, FName ItemId);
    bool MatchesSkeleton(const USkeletalMesh& CharacterMesh) const;
};

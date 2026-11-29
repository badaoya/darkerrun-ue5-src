#pragma once
#include "Animation/AnimInstance.h"
#include "Engine/DataAsset.h"
#include "SwordViewPose.generated.h"

class UAnimSequence;
class UAnimMontage;

// Ten cooked AO_Stand_Common / AO_Crouch_Common samples in source mesh space.
UCLASS(BlueprintType)
class VILLAGEPLAYER_API UDarkAimSamples : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Aim") TArray<FName> BoneNames;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Aim") TArray<FTransform> Samples;
};

UCLASS(Transient)
class VILLAGEPLAYER_API USwordAnimation : public UAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Ground;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> WeaponPose;
    UPROPERTY(Transient) TObjectPtr<UDarkAimSamples> Aim;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> GuardHit;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> OffhandTransition;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> OffhandMontage;
    double GuardHitStartTime=-1.;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Adjacent;
    float DirectionWeight=0.f;
    bool bGroundLoops=true;
    bool bIsMoving=false;
    bool bCrouching=false;
    float Pitch=0.f;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponAnimProfile.h"
#include "WeaponTraceComponent.generated.h"

class UAnimInstance;
class UAnimMontage;
class UBoxComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UCombatAttributeComponent;

UCLASS(ClassGroup=(Combat))
class VILLAGEPLAYER_API UWeaponTraceComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    static constexpr ECollisionChannel CombatChannel = ECC_GameTraceChannel1;
    UWeaponTraceComponent();
    void Configure(UStaticMeshComponent* Blade, UStaticMeshComponent* Shield, UBoxComponent* GuardShape,
        UCombatAttributeComponent* Attributes);
    void SetProfile(UWeaponAnimProfile* Value);
    void SetGuarding(bool bGuarding, bool bShield, const FTransform* ShieldMount = nullptr);
    void BeginSwing(UAnimInstance* Animation, UAnimMontage* Montage, const FWeaponAttack& Attack,
        float DamageMultiplier = 1.f, bool bFinisher = false);
    void CloseSwing();
    bool IsContactWindowOpen() const { return bWindowOpen; }
    bool IsSwinging() const { return Montage != nullptr; }
    uint32 GetSwingId() const { return SwingId; }
    bool IsGuardComponent(const UPrimitiveComponent* Component) const;
    static void SortContacts(TArray<FHitResult>& Contacts);
    float DeflectedSeconds = .75f;

protected:
    void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    void UpdateGuardShape(const FTransform* ShieldMount);
    void AlignBetweenHands();
    void SweepBlade(const FTransform& Previous, const FTransform& Current);
    bool ResolveContact(const FHitResult& Hit);

    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shield;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> GuardShape;
    UPROPERTY(Transient) TObjectPtr<UCombatAttributeComponent> Attributes;
    UPROPERTY(Transient) TObjectPtr<UWeaponAnimProfile> Profile;
    UPROPERTY(Transient) TObjectPtr<UAnimInstance> Animation;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> Montage;
    UPROPERTY(Transient) FWeaponAttack Swing;
    TSet<TWeakObjectPtr<AActor>> HitThisSwing;
    FTransform LastBlade = FTransform::Identity;
    uint32 SwingId = 0;
    float LastPosition = 0.f, DamageScale = 1.f;
    bool bFinisherSwing = false;
    bool bWindowOpen = false, bSoundPlayed = false, bShield = false;
};

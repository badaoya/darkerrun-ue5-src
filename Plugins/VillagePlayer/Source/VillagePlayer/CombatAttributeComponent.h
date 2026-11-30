#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatHit.h"
#include "CombatAttributeComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnWeaponCombatEvent, EWeaponCombatEvent);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class VILLAGEPLAYER_API UCombatAttributeComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    static constexpr float StatusThreshold = 100.f;
    UCombatAttributeComponent();
    void Initialize(float Health, float Poise);
    void SetPlayerEquipment(const FCombatEquipment& Stats, bool bRefillHealth);
    const FCombatEquipment& GetEquipment() const { return Equipment; }
    FCombatHitSpec MakeAttackHit(float Damage, float PoiseDamage, float Multiplier) const;
    FCombatHitResult ApplyCombatHit(const FCombatHitSpec& Spec);
    void OnAttackResolved(const FCombatHitResult& Result, bool bFinisher = false);
    const FStatusBuildupState& GetStatus(ECombatStatus Status) const;
    void CureStatus(ECombatStatus Status);
    void StartHealing(float Amount, float Duration);
    void CoatWeapon(ECombatStatus Status, float Buildup, bool bFire);
    void BeginDamageBuff(float Multiplier, float Duration);
    void BeginDodge(float InvulnerableSeconds, float RecoverySeconds);
    void RestoreLivingHealth(float Value);
    void Interrupt(EWeaponCombatEvent Event, float Seconds);
    void Notify(EWeaponCombatEvent Event);
    void Hitstop();
    bool IsFrozen() const { return HitstopEndsAt > 0.; }
    bool CanAct() const { return HP > 0.f && LockRemaining <= 0.f && !IsFrozen(); }
    void SetBusy(bool bInAction) { bBusy = bInAction; }
    void MarkHostileNPC() { bHostileNPC = true; }
    bool IsHostileNPC() const { return bHostileNPC; }
    void SetGuarding(bool bInGuard) { bGuarding = bInGuard && Equipment.bCanBlock; }
    bool IsGuarding() const { return bGuarding; }
    float GetHP() const { return HP; }
    float GetMaxHP() const { return MaxHP; }
    float GetGuardPoise() const { return GuardPoise; }
    float GetMaxGuardPoise() const { return Equipment.GuardPoise; }
    bool CanBlock() const { return Equipment.bCanBlock; }
    float GetPoise() const { return Poise; }
    EWeaponCombatEvent GetEvent() const { return EventRemaining > 0.f ? LastEvent : EWeaponCombatEvent::None; }
    FOnWeaponCombatEvent OnCombatEvent;

protected:
    void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void EndHitstop();
    void ReactToNearbyBleed();
    FCombatEquipment Equipment;
    FStatusBuildupState Statuses[4];
    ECombatStatus CoatingStatus = ECombatStatus::None;
    FGuid CoatedWeapon;
    float CoatingBuildup = 0.f, CoatingRemaining = 0.f;
    bool bFireCoating = false;
    float HealPerSecond = 0.f, HealRemaining = 0.f;
    float AttackBuffMultiplier = 1.f, AttackBuffRemaining = 0.f, BleedBuffRemaining = 0.f;
    float InvulnerableRemaining = 0.f, RotTickTime = 0.f;
    float HP = 100.f, MaxHP = 100.f;
    float Poise = 100.f, BasePoise = 100.f, GuardPoise = 0.f;
    float GuardPoiseFraction = 1.f;
    float RecoveryDelay = 0.f, LockRemaining = 0.f, EventRemaining = 0.f;
    double HitstopEndsAt = 0.;
    float PreHitstopDilation = 1.f, PreHitstopMeshRate = 1.f;
    bool bBusy = false, bGuarding = false, bHostileNPC = false;
    EWeaponCombatEvent LastEvent = EWeaponCombatEvent::None;
};

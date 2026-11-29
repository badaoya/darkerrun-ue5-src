#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatAttributeComponent.generated.h"

UENUM()
enum class EWeaponCombatEvent : uint8 { None, Block, InflictedHit, ReceivedHit, Deflected, GuardBroken, Death };

DECLARE_MULTICAST_DELEGATE_OneParam(FOnWeaponCombatEvent, EWeaponCombatEvent);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class VILLAGEPLAYER_API UCombatAttributeComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCombatAttributeComponent();
    void Initialize(float Health, float Stamina, float Poise);
    void SetPlayerEquipment(float NewMaxHealth, float Damage, float PoiseDamage, float BlockCost, bool bRefillHealth);
    float ScaleAttackDamage(float Damage) const { return Damage * AttackDamageMultiplier; }
    float ScalePoiseDamage(float Damage) const { return Damage * PoiseDamageMultiplier; }
    float ScaleGuardCost(float Cost) const { return Cost * BlockCostMultiplier; }
    void RestoreLivingHealth(float Value);
    bool Spend(float Cost);
    void ReceiveBodyHit(float Damage, float PoiseDamage);
    void ReceiveGuardHit(float StaminaCost, float PoiseDamage);
    void Interrupt(EWeaponCombatEvent Event, float Seconds);
    void Notify(EWeaponCombatEvent Event);
    void Hitstop();
    bool IsFrozen() const { return HitstopEndsAt > 0.; }
    bool CanAct() const { return HP > 0.f && LockRemaining <= 0.f && !IsFrozen(); }
    void SetBusy(bool bInAction) { bBusy = bInAction; }
    void MarkHostileNPC() { bHostileNPC = true; }
    bool IsHostileNPC() const { return bHostileNPC; }
    void SetGuarding(bool bInGuard) { bGuarding = bInGuard; }
    bool IsGuarding() const { return bGuarding; }
    float GetHP() const { return HP; }
    float GetMaxHP() const { return MaxHP; }
    float GetStamina() const { return Stamina; }
    float GetMaxStamina() const { return MaxStamina; }
    float GetPoise() const { return Poise; }
    EWeaponCombatEvent GetEvent() const { return EventRemaining > 0.f ? LastEvent : EWeaponCombatEvent::None; }
    FOnWeaponCombatEvent OnCombatEvent;

protected:
    void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    void EndHitstop();
    void BreakGuard();

    float HP = 100.f, MaxHP = 100.f;
    float AttackDamageMultiplier = 1.f, PoiseDamageMultiplier = 1.f, BlockCostMultiplier = 1.f;
    float Stamina = 100.f, MaxStamina = 100.f;
    float Poise = 100.f, MaxPoise = 100.f;
    float RecoveryDelay = 0.f, LockRemaining = 0.f, EventRemaining = 0.f;
    double HitstopEndsAt = 0.;
    float PreHitstopDilation = 1.f, PreHitstopMeshRate = 1.f;
    bool bBusy = false, bGuarding = false, bHostileNPC = false;
    EWeaponCombatEvent LastEvent = EWeaponCombatEvent::None;
};

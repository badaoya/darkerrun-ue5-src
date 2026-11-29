#include "CombatAttributeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "HAL/PlatformTime.h"

UCombatAttributeComponent::UCombatAttributeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UCombatAttributeComponent::Initialize(float Health, float Endurance, float Stability)
{
    HP = MaxHP = FMath::Max(1.f, Health);
    Stamina = MaxStamina = FMath::Max(1.f, Endurance);
    Poise = MaxPoise = FMath::Max(1.f, Stability);
}

void UCombatAttributeComponent::RestoreLivingHealth(float Value)
{
    if (HP > 0.f)
        HP = FMath::Clamp(Value, 1.f, MaxHP);
}

void UCombatAttributeComponent::SetPlayerEquipment(float NewMaxHealth, float Damage, float PoiseDamage, float BlockCost,
    bool bRefillHealth)
{
    MaxHP = FMath::Max(1.f, NewMaxHealth);
    HP = bRefillHealth && HP > 0.f ? MaxHP : FMath::Min(HP, MaxHP);
    AttackDamageMultiplier = Damage;
    PoiseDamageMultiplier = PoiseDamage;
    BlockCostMultiplier = BlockCost;
}

bool UCombatAttributeComponent::Spend(float Cost)
{
    if (!CanAct() || Stamina < Cost)
        return false;
    Stamina -= FMath::Max(0.f, Cost);
    RecoveryDelay = .55f;
    return true;
}

void UCombatAttributeComponent::ReceiveBodyHit(float Damage, float PoiseDamage)
{
    if (HP <= 0.f) return;
    HP = FMath::Max(0.f, HP - Damage);
    Poise = FMath::Max(0.f, Poise - PoiseDamage);
    RecoveryDelay = .75f;
    if (HP <= 0.f) Interrupt(EWeaponCombatEvent::Death, 0.f);
    else if (Poise <= 0.f) BreakGuard();
    else Notify(EWeaponCombatEvent::ReceivedHit);
}

void UCombatAttributeComponent::ReceiveGuardHit(float StaminaCost, float PoiseDamage)
{
    Stamina = FMath::Max(0.f, Stamina - ScaleGuardCost(StaminaCost));
    Poise = FMath::Max(0.f, Poise - PoiseDamage);
    RecoveryDelay = .75f;
    if (Stamina <= 0.f || Poise <= 0.f) BreakGuard();
    else Notify(EWeaponCombatEvent::Block);
}

void UCombatAttributeComponent::BreakGuard()
{
    Interrupt(EWeaponCombatEvent::GuardBroken, 1.65f);
}

void UCombatAttributeComponent::Interrupt(EWeaponCombatEvent Event, float Seconds)
{
    bGuarding = false;
    LockRemaining = FMath::Max(LockRemaining, Seconds);
    Notify(Event);
}

void UCombatAttributeComponent::Notify(EWeaponCombatEvent Event)
{
    LastEvent = Event;
    EventRemaining = Event == EWeaponCombatEvent::GuardBroken ? 1.65f : .85f;
    OnCombatEvent.Broadcast(Event);
}

void UCombatAttributeComponent::Hitstop()
{
    const double EndsAt = FPlatformTime::Seconds() + .045;
    if (!IsFrozen())
    {
        PreHitstopDilation = GetOwner()->CustomTimeDilation;
        GetOwner()->CustomTimeDilation = .001f;
        if (auto* Character = Cast<ACharacter>(GetOwner()))
        {
            PreHitstopMeshRate = Character->GetMesh()->GlobalAnimRateScale;
            Character->GetMesh()->GlobalAnimRateScale = 0.f;
        }
    }
    HitstopEndsAt = EndsAt;
}

void UCombatAttributeComponent::EndHitstop()
{
    if (!IsFrozen()) return;
    UE_LOG(LogTemp, VeryVerbose, TEXT("Local hitstop released for %s after %.2f ms (target 45 ms)"),
        *GetNameSafe(GetOwner()), (FPlatformTime::Seconds() - HitstopEndsAt) * 1000. + 45.);
    GetOwner()->CustomTimeDilation = PreHitstopDilation;
    if (auto* Character = Cast<ACharacter>(GetOwner()))
        Character->GetMesh()->GlobalAnimRateScale = PreHitstopMeshRate;
    HitstopEndsAt = 0.;
}

void UCombatAttributeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    EndHitstop();
    Super::EndPlay(Reason);
}

void UCombatAttributeComponent::TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Delta, TickType, TickFunction);
    if (IsFrozen())
    {
        if (FPlatformTime::Seconds() >= HitstopEndsAt) EndHitstop();
        return;
    }
    EventRemaining = FMath::Max(0.f, EventRemaining - Delta);
    LockRemaining = FMath::Max(0.f, LockRemaining - Delta);
    RecoveryDelay = FMath::Max(0.f, RecoveryDelay - Delta);
    if (HP > 0.f && LockRemaining <= 0.f && RecoveryDelay <= 0.f && !bBusy && !bGuarding)
    {
        Stamina = FMath::Min(MaxStamina, Stamina + 25.f * Delta);
        Poise = FMath::Min(MaxPoise, Poise + 34.f * Delta);
    }
}

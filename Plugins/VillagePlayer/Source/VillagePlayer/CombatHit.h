#pragma once

#include "CoreMinimal.h"
#include "CombatHit.generated.h"

UENUM()
enum class EWeaponCombatEvent : uint8 { None, Block, InflictedHit, ReceivedHit, Deflected, GuardBroken, Death, Staggered };

UENUM()
enum class ECombatStatus : uint8 { None, Bleed, Frostbite, ScarletRot };

USTRUCT()
struct FStatusBuildupState
{
    GENERATED_BODY()
    UPROPERTY() float Buildup = 0.f;
    UPROPERTY() float Resistance = 0.f;
    UPROPERTY() float DecayRate = 6.f;
    UPROPERTY() float ActiveRemaining = 0.f;
};

struct FCombatHitSpec
{
    float RawDamage = 0.f;
    float PoiseDamage = 0.f;
    float GuardDamage = 0.f;
    FVector SourceLocation = FVector::ZeroVector;
    ECombatStatus Status = ECombatStatus::None;
    float StatusBuildup = 0.f;
    ECombatStatus CoatingStatus = ECombatStatus::None;
    float CoatingBuildup = 0.f;
    ECombatStatus SkillStatus = ECombatStatus::None;
    float SkillBuildup = 0.f;
    float ArmorPenetration = 0.f;
    float FrostTargetDamageBonus = 0.f;
    bool bShieldContact = false;
    bool bFire = false;
    bool bPeriodic = false;
};

struct FCombatHitResult
{
    EWeaponCombatEvent Event = EWeaponCombatEvent::None;
    float Damage = 0.f;
    float GuardDamage = 0.f;
    bool bBlocked = false;
    bool bEvaded = false;
    bool bBleedTriggered = false;
};

struct FCombatEquipment
{
    float MaxHealth = 100.f;
    float Damage = 0.f;
    float PoiseDamage = 0.f;
    float BlockMitigationPct = 0.f;
    float GuardPoise = 0.f;
    float GuardCostMultiplier = 1.f;
    float ArmorReduction = 0.f;
    float ArmorPoise = 0.f;
    float StatusResistance = 0.f;
    float ShieldStatusRatio = .35f;
    float SkillCooldown = 0.f;
    float SkillDamageMultiplier = 1.f;
    float CounterDamageMultiplier = 1.f;
    float CounterWindow = .85f;
    float FrostTargetDamageBonus = 0.f;
    float FrostBuildupMultiplier = 1.f;
    float BleedDamageBonus = 0.f;
    float HealOnBleed = 0.f;
    float HealOnFinisher = 0.f;
    float DodgeDistance = 1.f;
    FName SkillId;
    FGuid WeaponInstanceId;
    ECombatStatus WeaponStatus = ECombatStatus::None;
    float WeaponStatusBuildup = 0.f;
    bool bCanBlock = false;
};

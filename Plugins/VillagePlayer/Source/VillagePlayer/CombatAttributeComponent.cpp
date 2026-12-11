#include "CombatAttributeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/PlatformTime.h"
#include "Net/UnrealNetwork.h"

namespace
{
constexpr float GuardArcDot = .35f;
constexpr float RotDuration = 18.f;
constexpr float RotTickInterval = .25f;
}

UCombatAttributeComponent::UCombatAttributeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    SetIsReplicatedByDefault(true);
}

void UCombatAttributeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCombatAttributeComponent, Statuses);
    DOREPLIFETIME(UCombatAttributeComponent, HP);
    DOREPLIFETIME(UCombatAttributeComponent, MaxHP);
    DOREPLIFETIME(UCombatAttributeComponent, Poise);
    DOREPLIFETIME(UCombatAttributeComponent, BasePoise);
    DOREPLIFETIME(UCombatAttributeComponent, GuardPoise);
    DOREPLIFETIME(UCombatAttributeComponent, MaxGuardPoise);
    DOREPLIFETIME(UCombatAttributeComponent, bGuarding);
    DOREPLIFETIME(UCombatAttributeComponent, bHostileNPC);
    DOREPLIFETIME(UCombatAttributeComponent, bPvPEnabled);
    DOREPLIFETIME(UCombatAttributeComponent, ReplicatedEvent);
}

bool UCombatAttributeComponent::HasCombatAuthority() const
{
    const AActor* Owner = GetOwner();
    return !Owner || !Owner->GetWorld() || Owner->HasAuthority();
}

bool UCombatAttributeComponent::CanDamageTarget(const UCombatAttributeComponent* Attacker,
    const UCombatAttributeComponent* Defender, bool bPvPEnabled)
{
    if (!Defender || Defender->GetHP() <= 0.f)
        return false;
    if (!Attacker)
        return true;
    if (Attacker == Defender)
        return false;
    if (Attacker->IsHostileNPC() && Defender->IsHostileNPC())
        return false;
    if (!Attacker->IsHostileNPC() && !Defender->IsHostileNPC())
        return bPvPEnabled;
    return true;
}

void UCombatAttributeComponent::SetPvPEnabled(bool bEnabled)
{
    if (HasCombatAuthority())
        bPvPEnabled = bEnabled;
}

void UCombatAttributeComponent::SetGuarding(bool bInGuard)
{
    if (HasCombatAuthority())
        bGuarding = bInGuard && Equipment.bCanBlock;
}

void UCombatAttributeComponent::Initialize(float Health, float Stability)
{
    if (!HasCombatAuthority())
        return;
    HP = MaxHP = FMath::Max(1.f, Health);
    Poise = BasePoise = FMath::Max(1.f, Stability);
    Equipment = {};
    GuardPoise = MaxGuardPoise = 0.f;
    GuardPoiseFraction = 1.f;
    RecoveryDelay = LockRemaining = EventRemaining = InvulnerableRemaining = RotTickTime = 0.f;
    HealRemaining = CoatingRemaining = AttackBuffRemaining = BleedBuffRemaining = 0.f;
    bBusy = bGuarding = false;
    for (auto& State : Statuses)
        State = {};
}

void UCombatAttributeComponent::RestoreLivingHealth(float Value)
{
    if (HasCombatAuthority() && HP > 0.f)
        HP = FMath::Clamp(Value, 1.f, MaxHP);
}

void UCombatAttributeComponent::SetPlayerEquipment(const FCombatEquipment& Stats, bool bRefillHealth)
{
    if (!HasCombatAuthority())
    {
        Equipment = Stats;
        return;
    }
    MaxHP = FMath::Max(1.f, Stats.MaxHealth);
    HP = bRefillHealth && HP > 0.f ? MaxHP : FMath::Min(HP, MaxHP);
    // Retain the last usable guard fraction while the offhand is unavailable.
    if (Equipment.GuardPoise > 0.f)
        GuardPoiseFraction = FMath::Clamp(GuardPoise / Equipment.GuardPoise, 0.f, 1.f);
    MaxGuardPoise = Stats.GuardPoise;
    GuardPoise = Stats.GuardPoise * GuardPoiseFraction;
    Poise = FMath::Clamp(Poise + Stats.ArmorPoise - Equipment.ArmorPoise, 0.f, BasePoise + Stats.ArmorPoise);
    Equipment = Stats;
    for (auto& State : Statuses)
        State.Resistance = Stats.StatusResistance;
    if (!Stats.bCanBlock)
        bGuarding = false;
}

FCombatHitSpec UCombatAttributeComponent::MakeAttackHit(float Damage, float PoiseDamage, float Multiplier) const
{
    FCombatHitSpec Spec;
    Spec.RawDamage = (Equipment.Damage > 0.f ? Equipment.Damage : Damage) * Multiplier;
    if (AttackBuffRemaining > 0.f) Spec.RawDamage *= AttackBuffMultiplier;
    if (BleedBuffRemaining > 0.f) Spec.RawDamage *= 1.f + Equipment.BleedDamageBonus;
    Spec.PoiseDamage = (Equipment.PoiseDamage > 0.f ? Equipment.PoiseDamage : PoiseDamage) * Multiplier;
    Spec.GuardDamage = Spec.PoiseDamage;
    Spec.SourceLocation = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
    Spec.InstigatorActor = GetOwner();
    Spec.bAllowPvP = bPvPEnabled;
    Spec.Status = Equipment.WeaponStatus;
    Spec.StatusBuildup = Equipment.WeaponStatusBuildup;
    Spec.FrostTargetDamageBonus = Equipment.FrostTargetDamageBonus;
    if (Spec.Status == ECombatStatus::Frostbite) Spec.StatusBuildup *= Equipment.FrostBuildupMultiplier;
    if (CoatingRemaining > 0.f && CoatedWeapon == Equipment.WeaponInstanceId)
    {
        Spec.bFire = bFireCoating;
        if (Spec.bFire) Spec.RawDamage += 12.f;
        Spec.CoatingStatus = CoatingStatus;
        Spec.CoatingBuildup = CoatingBuildup;
        if (CoatingStatus == ECombatStatus::Frostbite) Spec.CoatingBuildup *= Equipment.FrostBuildupMultiplier;
    }
    return Spec;
}

FCombatHitResult UCombatAttributeComponent::ApplyCombatHit(const FCombatHitSpec& Spec)
{
    FCombatHitResult Result;
    if (!HasCombatAuthority())
        return Result;
    if (HP <= 0.f || !FMath::IsFinite(Spec.RawDamage) || !FMath::IsFinite(Spec.PoiseDamage)
        || !FMath::IsFinite(Spec.GuardDamage) || !FMath::IsFinite(Spec.StatusBuildup)
        || !FMath::IsFinite(Spec.CoatingBuildup) || !FMath::IsFinite(Spec.SkillBuildup)
        || !FMath::IsFinite(Spec.ArmorPenetration) || !FMath::IsFinite(Spec.FrostTargetDamageBonus)
        || Spec.SourceLocation.ContainsNaN())
        return Result;
    if (!Spec.bPeriodic && Spec.InstigatorActor.IsValid())
    {
        const auto* AttackerCombat = Spec.InstigatorActor->FindComponentByClass<UCombatAttributeComponent>();
        const bool bEffectivePvP = Spec.bAllowPvP && bPvPEnabled;
        if (AttackerCombat && !CanDamageTarget(AttackerCombat, this, bEffectivePvP))
            return Result;
    }
    if (!Spec.bPeriodic && InvulnerableRemaining > 0.f)
    {
        Result.bEvaded = true;
        return Result;
    }
    const AActor* Owner = GetOwner();
    const bool bFrontal = !Owner || FVector::DotProduct(Owner->GetActorForwardVector(),
        (Spec.SourceLocation - Owner->GetActorLocation()).GetSafeNormal2D()) >= GuardArcDot;
    Result.bBlocked = !Spec.bPeriodic && Spec.bShieldContact && bGuarding && Equipment.bCanBlock && bFrontal;
    const bool bWasFrostbitten = GetStatus(ECombatStatus::Frostbite).ActiveRemaining > 0.f;
    if (Spec.bFire)
        CureStatus(ECombatStatus::Frostbite);

    float Damage = FMath::Max(0.f, Spec.RawDamage);
    if (!Spec.bPeriodic)
    {
        if (bWasFrostbitten && !Spec.bFire)
            Damage *= 1.15f * (1.f + Spec.FrostTargetDamageBonus);
        if (Result.bBlocked)
        {
            Damage *= 1.f - FMath::Clamp(Equipment.BlockMitigationPct, 0.f, 100.f) / 100.f;
            const float GuardBefore = GuardPoise;
            GuardPoise = FMath::Max(0.f, GuardPoise - FMath::Max(0.f, Spec.GuardDamage * Equipment.GuardCostMultiplier));
            Result.GuardDamage = GuardBefore - GuardPoise;
        }
        else
        {
            const float Reduction = Equipment.ArmorReduction * (1.f - FMath::Clamp(Spec.ArmorPenetration, 0.f, 1.f));
            Damage *= 1.f - FMath::Clamp(Reduction, 0.f, 90.f) / 100.f;
            Poise = FMath::Max(0.f, Poise - Spec.PoiseDamage);
        }
        RecoveryDelay = .75f;
    }

    for (const ECombatStatus Status : {ECombatStatus::Bleed, ECombatStatus::Frostbite, ECombatStatus::ScarletRot})
    {
        const float Amount = FMath::Max(Spec.Status == Status ? Spec.StatusBuildup : 0.f,
                Spec.SkillStatus == Status ? Spec.SkillBuildup : 0.f)
            + (Spec.CoatingStatus == Status ? Spec.CoatingBuildup : 0.f);
        if (Amount <= 0.f || (Spec.bFire && Status == ECombatStatus::Frostbite))
            continue;
        auto& State = Statuses[static_cast<uint8>(Status)];
        if (State.ActiveRemaining > 0.f)
            continue;
        const float Ratio = Result.bBlocked ? Equipment.ShieldStatusRatio : 1.f;
        State.Buildup = FMath::Min(StatusThreshold, State.Buildup + Amount * Ratio * StatusThreshold / (StatusThreshold + State.Resistance));
        if (State.Buildup < StatusThreshold)
            continue;
        State.Buildup = 0.f;
        if (Status == ECombatStatus::Bleed)
        {
            Damage += MaxHP * .12f;
            Result.bBleedTriggered = true;
        }
        else if (Status == ECombatStatus::Frostbite)
        {
            Damage += MaxHP * .10f;
            State.ActiveRemaining = 20.f;
        }
        else
        {
            State.ActiveRemaining = RotDuration;
            RotTickTime = 0.f;
        }
    }

    Result.Damage = FMath::Min(HP, Damage);
    HP -= Result.Damage;
    if (HP <= 0.f)
        Result.Event = EWeaponCombatEvent::Death;
    else if (!Spec.bPeriodic)
    {
        if ((Result.bBlocked && GuardPoise <= 0.f) || (!Result.bBlocked && Poise <= 0.f))
            Result.Event = EWeaponCombatEvent::GuardBroken;
        else if (Result.bBleedTriggered)
            Result.Event = EWeaponCombatEvent::Staggered;
        else
            Result.Event = Result.bBlocked ? EWeaponCombatEvent::Block : EWeaponCombatEvent::ReceivedHit;
    }

    switch (Result.Event)
    {
    case EWeaponCombatEvent::Death: Interrupt(Result.Event, 0.f); break;
    case EWeaponCombatEvent::GuardBroken: Interrupt(Result.Event, 1.65f); break;
    case EWeaponCombatEvent::Staggered: Interrupt(Result.Event, .35f); break;
    case EWeaponCombatEvent::None: break;
    default: Notify(Result.Event); break;
    }

    if (Result.bBleedTriggered && Owner && GetWorld())
        for (TActorIterator<ACharacter> Actor(GetWorld()); Actor; ++Actor)
            if (FVector::DistSquared(Owner->GetActorLocation(), Actor->GetActorLocation()) <= FMath::Square(600.))
                if (auto* Combat = Actor->FindComponentByClass<UCombatAttributeComponent>())
                    Combat->ReactToNearbyBleed();
    return Result;
}

void UCombatAttributeComponent::ReactToNearbyBleed()
{
    if (Equipment.BleedDamageBonus > 0.f)
        BleedBuffRemaining = 8.f;
}

void UCombatAttributeComponent::OnAttackResolved(const FCombatHitResult& Result, bool bFinisher)
{
    if (Result.bBleedTriggered && Equipment.HealOnBleed > 0.f)
        RestoreLivingHealth(HP + MaxHP * Equipment.HealOnBleed);
    if (bFinisher && Result.Event == EWeaponCombatEvent::Death && Equipment.HealOnFinisher > 0.f)
        RestoreLivingHealth(HP + MaxHP * Equipment.HealOnFinisher);
}

const FStatusBuildupState& UCombatAttributeComponent::GetStatus(ECombatStatus Status) const
{
    const int32 Index = static_cast<int32>(Status);
    return Statuses[Index < UE_ARRAY_COUNT(Statuses) ? Index : 0];
}

void UCombatAttributeComponent::CureStatus(ECombatStatus Status)
{
    if (!HasCombatAuthority())
        return;
    const int32 Index = static_cast<int32>(Status);
    if (Index <= 0 || Index >= UE_ARRAY_COUNT(Statuses))
        return;
    Statuses[Index].Buildup = Statuses[Index].ActiveRemaining = 0.f;
    if (Status == ECombatStatus::ScarletRot)
        RotTickTime = 0.f;
}

void UCombatAttributeComponent::StartHealing(float Amount, float Duration)
{
    if (!HasCombatAuthority())
        return;
    if (Amount > 0.f && Duration > 0.f)
    {
        HealPerSecond = Amount / Duration;
        HealRemaining = Duration;
    }
}

void UCombatAttributeComponent::CoatWeapon(ECombatStatus Status, float Buildup, bool bFire)
{
    if (!HasCombatAuthority())
        return;
    CoatingStatus = Status;
    CoatedWeapon = Equipment.WeaponInstanceId;
    CoatingBuildup = Buildup;
    bFireCoating = bFire;
    CoatingRemaining = 45.f;
}

void UCombatAttributeComponent::BeginDamageBuff(float Multiplier, float Duration)
{
    if (!HasCombatAuthority())
        return;
    AttackBuffMultiplier = Multiplier;
    AttackBuffRemaining = Duration;
}

void UCombatAttributeComponent::BeginDodge(float InvulnerableSeconds, float RecoverySeconds)
{
    if (!HasCombatAuthority())
        return;
    InvulnerableRemaining = InvulnerableSeconds;
    bGuarding = false;
    LockRemaining = FMath::Max(LockRemaining, RecoverySeconds);
}

void UCombatAttributeComponent::Interrupt(EWeaponCombatEvent Event, float Seconds)
{
    if (!HasCombatAuthority())
        return;
    bGuarding = false;
    LockRemaining = FMath::Max(LockRemaining, Seconds);
    Notify(Event);
}

void UCombatAttributeComponent::Notify(EWeaponCombatEvent Event)
{
    if (HasCombatAuthority())
    {
        uint16 NextSeq = static_cast<uint16>(ReplicatedEvent.Sequence + 1);
        if (NextSeq == 0) NextSeq = 1;
        ReplicatedEvent.Sequence = NextSeq;
        ReplicatedEvent.Event = Event;
        LastProcessedEventSeq = NextSeq;
    }
    LastEvent = Event;
    EventRemaining = Event == EWeaponCombatEvent::GuardBroken ? 1.65f
        : Event == EWeaponCombatEvent::Block ? Equipment.CounterWindow : .85f;
    OnCombatEvent.Broadcast(Event);
}

void UCombatAttributeComponent::OnRep_ReplicatedEvent()
{
    if (ReplicatedEvent.Sequence == 0 || ReplicatedEvent.Sequence == LastProcessedEventSeq)
        return;
    LastProcessedEventSeq = ReplicatedEvent.Sequence;
    LastEvent = ReplicatedEvent.Event;
    EventRemaining = LastEvent == EWeaponCombatEvent::GuardBroken ? 1.65f
        : LastEvent == EWeaponCombatEvent::Block ? Equipment.CounterWindow : .85f;
    OnCombatEvent.Broadcast(LastEvent);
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
    if (!HasCombatAuthority())
        return;
    LockRemaining = FMath::Max(0.f, LockRemaining - Delta);
    RecoveryDelay = FMath::Max(0.f, RecoveryDelay - Delta);
    InvulnerableRemaining = FMath::Max(0.f, InvulnerableRemaining - Delta);
    CoatingRemaining = FMath::Max(0.f, CoatingRemaining - Delta);
    AttackBuffRemaining = FMath::Max(0.f, AttackBuffRemaining - Delta);
    BleedBuffRemaining = FMath::Max(0.f, BleedBuffRemaining - Delta);
    if (HP <= 0.f)
        return;

    const float HealingTime = FMath::Min(HealRemaining, Delta);
    if (HealingTime > 0.f)
    {
        HP = FMath::Min(MaxHP, HP + HealPerSecond * HealingTime);
        HealRemaining -= HealingTime;
    }
    auto& Rot = Statuses[static_cast<uint8>(ECombatStatus::ScarletRot)];
    RotTickTime += FMath::Min(Rot.ActiveRemaining, Delta);
    while (RotTickTime + KINDA_SMALL_NUMBER >= RotTickInterval && HP > 0.f)
    {
        RotTickTime = FMath::Max(0.f, RotTickTime - RotTickInterval);
        FCombatHitSpec Tick;
        Tick.RawDamage = (bHostileNPC ? 12.f : 4.f) * RotTickInterval;
        Tick.bPeriodic = true;
        ApplyCombatHit(Tick);
    }
    for (auto& State : Statuses)
    {
        State.ActiveRemaining = FMath::Max(0.f, State.ActiveRemaining - Delta);
        if (RecoveryDelay <= 0.f)
            State.Buildup = FMath::Max(0.f, State.Buildup - State.DecayRate * Delta);
    }
    if (HP > 0.f && LockRemaining <= 0.f && RecoveryDelay <= 0.f && !bBusy && !bGuarding)
    {
        GuardPoise = FMath::Min(Equipment.GuardPoise, GuardPoise + 34.f * Delta);
        Poise = FMath::Min(BasePoise + Equipment.ArmorPoise, Poise + 34.f * Delta);
    }
}

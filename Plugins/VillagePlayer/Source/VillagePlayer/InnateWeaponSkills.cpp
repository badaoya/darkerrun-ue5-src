#include "VillagePlayer.h"
#include "CombatAttributeComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SwordViewPose.h"
#include "WeaponAnimProfile.h"

namespace
{
constexpr float DodgeDuration = .20f;
constexpr float BaseDodgeDistance = 240.f;

struct FInnateSkill
{
    float Range;
    float ArcDot;
    float Damage;
    float Poise;
    int32 Attack = 0;
    int32 Hits = 1;
    ECombatStatus Status = ECombatStatus::None;
    float Buildup = 0.f;
    bool bSingleTarget = false;
    float ArmorPenetration = 0.f;
    float Dash = 0.f;
};

const TMap<FName, FInnateSkill> Skills = {
    {TEXT("ready_thrust"),     {245.f, .86f, 1.30f, 2.50f, 1, 1, ECombatStatus::None, 0.f, true}},
    {TEXT("barbaric_roar"),    {0.f, 0.f, 0.f, 0.f}},
    {TEXT("quickstep"),        {0.f, 0.f, 0.f, 0.f}},
    {TEXT("sword_dance"),      {195.f, .35f, .72f, 1.10f, 0, 2}},
    {TEXT("whirlwind"),        {235.f, -1.f, 1.32f, 1.45f, 1}},
    {TEXT("piercing_thrust"),  {350.f, .92f, 1.15f, 1.25f, 0, 1, ECombatStatus::None, 0.f, false, .40f, 80.f}},
    {TEXT("blood_blade"),      {390.f, .65f, 1.15f, 1.10f, 1, 1, ECombatStatus::Bleed, 75.f}},
    {TEXT("golden_draw"),      {220.f, .45f, 1.65f, 2.15f, 0}},
    {TEXT("lions_claw"),       {215.f, .45f, 1.60f, 2.20f, 2, 1, ECombatStatus::None, 0.f, false, 0.f, 60.f}},
    {TEXT("ice_storm"),        {280.f, .10f, 1.15f, 1.25f, 2, 1, ECombatStatus::Frostbite, 90.f}},
    {TEXT("golden_pressure"),  {485.f, .89f, 1.50f, 1.55f, 2}},
    {TEXT("scarlet_tide"),     {290.f, -1.f, 1.25f, 1.30f, 2, 1, ECombatStatus::Bleed, 110.f}},
    {TEXT("ghost_step"),       {250.f, .70f, 1.25f, 1.25f, 0, 1, ECombatStatus::Frostbite, 80.f, true, 0.f, 110.f}},
    {TEXT("troll_slam"),       {300.f, -1.f, .82f, 2.50f, 2, 2}},
};
}

void AVillagePlayerController::UseSkillKey() { TryUseInnateSkill(); }

void AVillagePlayerController::DodgeKey() { TriggerDodge(); }

double AVillagePlayerController::GetSkillCooldownRemaining(FName SkillId) const
{
    return GetWorld() ? FMath::Max(0., SkillReadyAt.FindRef(SkillId) - GetWorld()->GetTimeSeconds()) : 0.;
}

bool AVillagePlayerController::TryUseInnateSkill()
{
    if (!UsesModernCombat() || !CanStartCombatInput() || !Fighter || !Animation)
        return false;
    if (!HasAuthority())
    {
        ServerRequestInnateSkill(NextActionSeq());
        return true;
    }
    return ExecuteAuthoritativeSkill(NextActionSeq());
}

void AVillagePlayerController::ServerRequestInnateSkill_Implementation(uint16 ClientSeq)
{
    if (!HasAuthority()) return;
    if (!Fighter && GetPawn()) EnsureFighterBound(GetPawn());
    if (ClientSeq != 0 && ClientSeq == LastAcceptedSkillSeq) return;
    if (ExecuteAuthoritativeSkill(ClientSeq != 0 ? ClientSeq : NextActionSeq()) && ClientSeq != 0)
        LastAcceptedSkillSeq = ClientSeq;
}

bool AVillagePlayerController::ExecuteAuthoritativeSkill(uint16 ActionSeq)
{
    if (!HasAuthority() || !UsesModernCombat() || !Fighter || !Animation || ActiveAction
        || (GuardTransition && Animation->Montage_IsActive(GuardTransition)) || bGuardHeld
        || !Fighter->HasMainHand() || !Fighter->Combat->CanAct()
        || Fighter->GetCharacterMovement()->IsFalling())
        return false;
    const auto& Stats = Fighter->Combat->GetEquipment();
    const auto* Skill = Skills.Find(Stats.SkillId);
    const auto* Profile = Fighter->GetWeaponProfile();
    if (!Skill || !Profile || Stats.SkillCooldown <= 0.f || GetSkillCooldownRemaining(Stats.SkillId) > 0.)
        return false;
    if (Stats.SkillId == TEXT("quickstep"))
    {
        if (!ExecuteAuthoritativeDodge(ActionSeq, FVector::ZeroVector)) return false;
    }
    else if (Stats.SkillId == TEXT("barbaric_roar"))
    {
        ActiveAction = Fighter->PlayWeaponAction(Profile->Equip, 1.4f, .08f, .14f);
        if (!ActiveAction) return false;
        Fighter->Combat->BeginDamageBuff(1.18f, 8.f);
        Fighter->MulticastPlaySkill(ActionSeq, Profile->ItemId, Stats.SkillId, -1);
    }
    else
    {
        const auto& Attack = Profile->Attacks[Skill->Attack];
        ActiveAction = Fighter->PlayWeaponAction(Attack.Clip, Profile->AttackSpeed, .12f, .16f);
        if (!ActiveAction) return false;
        Strike = Stats.SkillId;
        PendingSkill = Stats.SkillId;
        SkillStrikes = Skill->Hits;
        NextSkillHit = (Attack.ContactStart + Attack.ContactEnd) * .5f;
        if (Skill->Dash > 0.f)
            BeginDodgeMovement(Fighter->GetActorForwardVector(), Skill->Dash);
        Fighter->MulticastPlaySkill(ActionSeq, Profile->ItemId, Stats.SkillId, Skill->Attack);
    }
    SkillReadyAt.Add(Stats.SkillId, GetWorld()->GetTimeSeconds() + Stats.SkillCooldown);
    return true;
}

bool AVillagePlayerController::TriggerDodge(FVector Direction)
{
    if (!UsesModernCombat() || !CanStartCombatInput() || !Fighter || !Animation)
        return false;
    if (Direction.IsNearlyZero() && IsLocalController())
    {
        Direction = FVector(float(IsInputKeyDown(EKeys::W)) - float(IsInputKeyDown(EKeys::S)),
            float(IsInputKeyDown(EKeys::D)) - float(IsInputKeyDown(EKeys::A)), 0.);
        Direction = FRotator(0, GetControlRotation().Yaw, 0).RotateVector(Direction);
        if (Direction.IsNearlyZero())
            Direction = -Fighter->GetActorForwardVector();
    }
    if (!HasAuthority())
    {
        ServerRequestDodge(NextActionSeq(), Direction.GetSafeNormal2D());
        return true;
    }
    return ExecuteAuthoritativeDodge(NextActionSeq(), Direction);
}

void AVillagePlayerController::ServerRequestDodge_Implementation(uint16 ClientSeq, FVector_NetQuantizeNormal Direction)
{
    if (!HasAuthority()) return;
    if (!Fighter && GetPawn()) EnsureFighterBound(GetPawn());
    if (ClientSeq != 0 && ClientSeq == LastAcceptedDodgeSeq) return;
    if (ExecuteAuthoritativeDodge(ClientSeq != 0 ? ClientSeq : NextActionSeq(), FVector(Direction)) && ClientSeq != 0)
        LastAcceptedDodgeSeq = ClientSeq;
}

bool AVillagePlayerController::ExecuteAuthoritativeDodge(uint16 ActionSeq, FVector Direction)
{
    if (!HasAuthority() || !UsesModernCombat() || !Fighter || !Animation || ActiveAction
        || DodgeRemaining > 0.f || !Fighter->Combat->CanAct() || Fighter->GetCharacterMovement()->IsFalling())
        return false;

    if (Direction.IsNearlyZero())
        Direction = -Fighter->GetActorForwardVector();
    bRiposteReady = bGuardHeld = bGuardActive = false;
    GuardTransition = nullptr;
    Fighter->SetWeaponGuard(false);
    Fighter->Combat->BeginDodge(.18f, .28f);
    BeginDodgeMovement(Direction, BaseDodgeDistance * Fighter->Combat->GetEquipment().DodgeDistance);
    if (const auto* Profile = Fighter->GetWeaponProfile())
        Fighter->PlayWeaponAction(Profile->CrouchIdle, 1.f, .06f, .10f);
    Fighter->MulticastPlayDodge(ActionSeq);
    return true;
}

void AVillagePlayerController::BeginDodgeMovement(FVector Direction, float Distance)
{
    Fighter->GetCharacterMovement()->StopMovementImmediately();
    DodgeVelocity = Direction.GetSafeNormal2D() * Distance / DodgeDuration;
    DodgeRemaining = DodgeDuration;
}

void AVillagePlayerController::UpdateSkillAndDodge(float Delta)
{
    if (DodgeRemaining > 0.f && !Fighter->Combat->IsFrozen() && Fighter->Combat->GetHP() > 0.f)
    {
        const float Step = FMath::Min(Delta, DodgeRemaining);
        FHitResult Obstacle;
        Fighter->AddActorWorldOffset(DodgeVelocity * Step, true, &Obstacle);
        DodgeRemaining = Obstacle.bBlockingHit ? 0.f : DodgeRemaining - Step;
    }
    if (PendingSkill.IsNone() || Fighter->Combat->IsFrozen() || !Animation->Montage_IsActive(ActiveAction)
        || Animation->Montage_GetPosition(ActiveAction) < NextSkillHit)
        return;
    const FName Skill = PendingSkill;
    if (--SkillStrikes == 0)
        PendingSkill = NAME_None;
    else
        NextSkillHit += .23f;
    ResolveSkillStrike(Skill);
}

void AVillagePlayerController::ResolveSkillStrike(FName SkillId)
{
    if (!HasAuthority() || !Fighter || !Fighter->Combat) return;
    const auto& Skill = Skills.FindChecked(SkillId);
    const FVector Origin = Fighter->GetActorLocation();
    const FVector Forward = FRotator(0, GetControlRotation().Yaw, 0).Vector();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(InnateWeaponSkill), false, Fighter);
    TArray<FOverlapResult> Contacts;
    GetWorld()->OverlapMultiByObjectType(Contacts, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Skill.Range), Query);

    auto* Source = Fighter->Combat.Get();
    TArray<AActor*> Targets;
    for (const auto& Contact : Contacts)
    {
        auto* Target = Contact.GetActor();
        if (!Target || Target == Fighter || Targets.Contains(Target)) continue;
        const auto* Combat = Target->FindComponentByClass<UCombatAttributeComponent>();
        const bool bEffectivePvP = Source->IsPvPEnabled() && Combat && Combat->IsPvPEnabled();
        if (!UCombatAttributeComponent::CanDamageTarget(Source, Combat, bEffectivePvP)) continue;
        const FVector Offset = Target->GetActorLocation() - Origin;
        if (FMath::Abs(Offset.Z) > 150.f || Offset.SizeSquared2D() > FMath::Square(Skill.Range)
            || FVector::DotProduct(Forward, Offset.GetSafeNormal2D()) < Skill.ArcDot)
            continue;
        FCollisionQueryParams Line = Query;
        Line.AddIgnoredActor(Target);
        if (!GetWorld()->LineTraceTestByChannel(Origin, Target->GetActorLocation(), ECC_Visibility, Line))
            Targets.Add(Target);
    }
    if (Skill.bSingleTarget && Targets.Num() > 1)
    {
        Targets.Sort([&Origin](const AActor& A, const AActor& B)
        {
            return FVector::DistSquared(Origin, A.GetActorLocation()) < FVector::DistSquared(Origin, B.GetActorLocation());
        });
        Targets.SetNum(1);
    }

    const auto& Stats = Source->GetEquipment();
    auto Spec = Source->MakeAttackHit(0.f, 0.f, Skill.Damage * Stats.SkillDamageMultiplier);
    Spec.PoiseDamage = Stats.PoiseDamage * Skill.Poise;
    Spec.GuardDamage = Spec.PoiseDamage;
    Spec.bShieldContact = true;
    Spec.ArmorPenetration = Skill.ArmorPenetration;
    Spec.SkillStatus = Skill.Status;
    Spec.SkillBuildup = Skill.Buildup * (Skill.Status == ECombatStatus::Frostbite ? Stats.FrostBuildupMultiplier : 1.f);
    bool bHit = false;
    for (auto* Target : Targets)
    {
        auto* Combat = Target->FindComponentByClass<UCombatAttributeComponent>();
        auto Hit = Spec;
        Hit.bAllowPvP = Source->IsPvPEnabled() && Combat->IsPvPEnabled();
        if (SkillId == TEXT("ghost_step") && Combat->GetStatus(ECombatStatus::Frostbite).ActiveRemaining > 0.f)
            Hit.RawDamage += Stats.Damage * .55f;
        const auto Result = Combat->ApplyCombatHit(Hit);
        Source->OnAttackResolved(Result);
        bHit |= Result.Event != EWeaponCombatEvent::None;
        if (SkillId == TEXT("whirlwind") && Result.Event == EWeaponCombatEvent::GuardBroken)
            if (auto* HitPawn = Cast<ACharacter>(Target))
                HitPawn->LaunchCharacter((Target->GetActorLocation() - Origin).GetSafeNormal2D() * 260.f
                    + FVector(0, 0, 110.f), true, true);
    }
    if (bHit)
        Source->Notify(EWeaponCombatEvent::InflictedHit);
}


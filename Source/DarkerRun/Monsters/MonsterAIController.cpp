#include "Monsters/MonsterAIController.h"
#include "Monsters/MonsterCharacter.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "WeaponTraceComponent.h"

AMonsterAIController::AMonsterAIController()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AMonsterAIController::Enter(EMonsterState Next, float Duration)
{
    State = Next;
    StateTime = Duration;
}

void AMonsterAIController::OnCombatEvent(EWeaponCombatEvent Event)
{
    switch (Event)
    {
    case EWeaponCombatEvent::Death: Enter(EMonsterState::Dead); break;
    case EWeaponCombatEvent::GuardBroken: Enter(EMonsterState::GuardBroken); break;
    case EWeaponCombatEvent::Deflected: Enter(EMonsterState::Deflected); break;
    case EWeaponCombatEvent::Staggered: Enter(EMonsterState::Deflected, .35f); break;
    case EWeaponCombatEvent::Block: Enter(EMonsterState::Riposte, .29f); break;
    default: break;
    }
}

bool AMonsterAIController::CanSee(const AMonsterCharacter& Mob, const ADarkSwordCharacter& Target) const
{
    const FVector Eye(0,0,42);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterLineOfSight), false, &Mob);
    Query.AddIgnoredActor(&Target);
    return !GetWorld()->LineTraceTestByChannel(Mob.GetActorLocation() + Eye,
        Target.GetActorLocation() + Eye, ECC_Visibility, Query);
}

void AMonsterAIController::Move(AMonsterCharacter& Mob, const FVector& Destination, float Speed, float Delta)
{
    const FVector Direction = (Destination - Mob.GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) return;
    Mob.SetActorRotation(FMath::RInterpConstantTo(Mob.GetActorRotation(), Direction.Rotation(), Delta, 540.f));
    Mob.GetCharacterMovement()->MaxWalkSpeed = Speed;
    if (Speed > 0.f) Mob.AddMovementInput(Direction);
}

void AMonsterAIController::Attack(AMonsterCharacter& Mob, bool bRiposte)
{
    const auto& Def = *Mob.GetDefinition();
    const auto& Profile = *Mob.GetWeaponProfile();
    const int32 Step = Def.AttackOrder.IsEmpty() ? 0 : Def.AttackOrder[StrikeIndex++ % Def.AttackOrder.Num()];
    const auto& Strike = bRiposte ? Profile.GuardCounter : Profile.Attacks[FMath::Clamp(Step, 0, Profile.Attacks.Num() - 1)];
    StrikeMontage = Mob.StartWeaponSwing(Strike, Def.AttackSpeed, Def.DamageMultiplier);
    Enter(StrikeMontage ? EMonsterState::Windup : EMonsterState::Alert, .28f);
}

void AMonsterAIController::Tick(float Delta)
{
    Super::Tick(Delta);
    auto* Mob = Cast<AMonsterCharacter>(GetPawn());
    auto* Target = Cast<ADarkSwordCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (!Mob || !Mob->GetDefinition() || !Target || Target->Combat->GetHP() <= 0.f || State == EMonsterState::Dead) return;
    if (Mob->Combat->IsFrozen()) return;
    const auto& Def = *Mob->GetDefinition();
    const auto& Profile = *Mob->GetWeaponProfile();
    StateTime -= Delta;
    const FVector Destination = Target->GetActorLocation();
    const double Range = FVector::Dist2D(Destination, Mob->GetActorLocation());
    const bool bVisible = Range <= Def.Sight && FMath::Abs(Destination.Z - Mob->GetActorLocation().Z) < 145. && CanSee(*Mob, *Target);
    if (State == EMonsterState::Deflected || State == EMonsterState::GuardBroken)
    {
        if (Mob->Combat->CanAct()) Enter(EMonsterState::Chase);
    }
    else if (State == EMonsterState::Windup || State == EMonsterState::Attack)
    {
        auto* Anim = Mob->GetMesh()->GetAnimInstance();
        if (!Anim->Montage_IsActive(StrikeMontage))
        {
            Mob->Combat->SetBusy(false);
            Enter(EMonsterState::Alert, .35f);
        }
        else if (Mob->WeaponTrace->IsContactWindowOpen()) Enter(EMonsterState::Attack);
        else if (State == EMonsterState::Windup) Move(*Mob, Destination, 0.f, Delta);
    }
    else if (State == EMonsterState::Guard || State == EMonsterState::Riposte)
    {
        Move(*Mob, Destination, 0.f, Delta);
        if (StateTime <= 0.f)
        {
            const bool bRiposte = State == EMonsterState::Riposte;
            Mob->SetWeaponGuard(false);
            if (bVisible && Range <= Def.StrikeDistance + 24.) Attack(*Mob, bRiposte);
            else
            {
                Mob->PlayWeaponAction(Profile.GuardEnd, 1.f, .16f, .20f, Profile.ShieldGuardEnd);
                Enter(EMonsterState::Chase);
            }
        }
    }
    else if (!bVisible)
    {
        if (State != EMonsterState::Idle && State != EMonsterState::Patrol) Enter(EMonsterState::Idle, .6f);
        if (State == EMonsterState::Idle && StateTime <= 0.f) Enter(EMonsterState::Patrol, 2.4f);
        if (State == EMonsterState::Patrol)
        {
            const FVector Offset = FRotator(0, PatrolIndex * 90.f, 0).RotateVector(FVector(Def.PatrolRadius,0,0));
            const FVector Goal = Mob->GetPatrolOrigin() + Offset;
            if (StateTime <= 0.f || FVector::DistSquared2D(Goal, Mob->GetActorLocation()) < FMath::Square(45.))
            {
                PatrolIndex = (PatrolIndex + 1) % 4;
                Enter(EMonsterState::Idle, .65f);
            }
            else Move(*Mob, Goal, Def.Speed * .55f, Delta);
        }
    }
    else if (State == EMonsterState::Idle || State == EMonsterState::Patrol) Enter(EMonsterState::Alert, .32f);
    else if (StateTime <= 0.f)
    {
        Move(*Mob, Destination, Range > Def.StrikeDistance ? Def.Speed : 0.f, Delta);
        if (Range > Def.StrikeDistance) Enter(EMonsterState::Chase);
        else if (Def.bShield && Target->WeaponTrace->IsSwinging())
        {
            Mob->PlayWeaponAction(Profile.GuardStart, 1.f, .16f, .20f, Profile.ShieldGuardStart);
            Mob->SetWeaponGuard(true);
            Enter(EMonsterState::Guard, .68f);
        }
        else Attack(*Mob, false);
    }
    Mob->UpdateLocomotion(Mob->Combat->IsGuarding());
}

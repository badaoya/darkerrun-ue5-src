#include "Monsters/MonsterAIController.h"
#include "Monsters/MonsterCharacter.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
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
    if (State == EMonsterState::Technique && Event != EWeaponCombatEvent::Death
        && Event != EWeaponCombatEvent::Staggered && Event != EWeaponCombatEvent::GuardBroken
        && Event != EWeaponCombatEvent::Deflected) return;
    if (State == EMonsterState::Technique)
        if (auto* Mob = Cast<AMonsterCharacter>(GetPawn())) FinishTechnique(*Mob);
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
    const int32 AttackIdx = FMath::Clamp(Def.AttackOrder.IsEmpty() ? StrikeIndex++ % Profile.Attacks.Num() : Step, 0, Profile.Attacks.Num() - 1);
    const auto& Strike = bRiposte ? Profile.GuardCounter : Profile.Attacks[AttackIdx];
    StrikeMontage = Mob.StartWeaponSwing(Strike, Def.AttackSpeed, Def.DamageMultiplier);
    if (StrikeMontage && Mob.HasAuthority())
        Mob.MulticastPlaySwing(static_cast<uint16>((StrikeIndex & 0x7FFF) + 1), Profile.ItemId, AttackIdx + 1, bRiposte, Def.AttackSpeed);
    Enter(StrikeMontage ? EMonsterState::Windup : EMonsterState::Alert, .28f);
}

ADarkSwordCharacter* AMonsterAIController::SelectTargetPlayer(const AMonsterCharacter& Mob) const
{
    if (!GetWorld()) return nullptr;
    ADarkSwordCharacter* BestVisible = nullptr;
    ADarkSwordCharacter* BestAny = nullptr;
    double BestVisibleDistSq = TNumericLimits<double>::Max();
    double BestAnyDistSq = TNumericLimits<double>::Max();
    const FVector Origin = Mob.GetActorLocation();
    const float MaxSight = Mob.GetDefinition() ? Mob.GetDefinition()->Sight : 1200.f;
    for (TActorIterator<ADarkSwordCharacter> It(GetWorld()); It; ++It)
    {
        ADarkSwordCharacter* Candidate = *It;
        if (!IsValid(Candidate) || Candidate == &Mob || !Candidate->Combat) continue;
        if (Candidate->Combat->IsHostileNPC() || Candidate->Combat->GetHP() <= 0.f) continue;
        const double DistSq = FVector::DistSquared2D(Candidate->GetActorLocation(), Origin);
        if (DistSq < BestAnyDistSq)
        {
            BestAnyDistSq = DistSq;
            BestAny = Candidate;
        }
        if (DistSq <= FMath::Square(double(MaxSight))
            && FMath::Abs(Candidate->GetActorLocation().Z - Origin.Z) < 145.
            && CanSee(Mob, *Candidate) && DistSq < BestVisibleDistSq)
        {
            BestVisibleDistSq = DistSq;
            BestVisible = Candidate;
        }
    }
    return BestVisible ? BestVisible : BestAny;
}

void AMonsterAIController::Tick(float Delta)
{
    Super::Tick(Delta);
    if (!HasAuthority()) return;
    auto* Mob = Cast<AMonsterCharacter>(GetPawn());
    if (!Mob || !Mob->GetDefinition()) return;
    auto* Target = SelectTargetPlayer(*Mob);
    if (!Target) return;
    TickProjectile(*Mob, *Target, Delta);
    if (State == EMonsterState::Dead || Target->Combat->GetHP() <= 0.f) return;
    if (Mob->Combat->IsFrozen()) return;
    const auto& Def = *Mob->GetDefinition();
    const auto& Profile = *Mob->GetWeaponProfile();
    StateTime -= Delta;
    TechniqueCooldown -= Delta;
    const FVector Destination = Target->GetActorLocation();
    const double Range = FVector::Dist2D(Destination, Mob->GetActorLocation());
    const bool bVisible = Range <= Def.Sight && FMath::Abs(Destination.Z - Mob->GetActorLocation().Z) < 145. && CanSee(*Mob, *Target);
    if (Mob->IsRegionalBoss())
    {
        const FVector Home = Mob->GetPatrolOrigin();
        const double HomeRange = FVector::Dist2D(Mob->GetActorLocation(), Home);
        const bool bOutside = FVector::DistSquared2D(Destination, Home) > FMath::Square(AMonsterCharacter::BossLeash);
        if (State != EMonsterState::Return && (HomeRange > AMonsterCharacter::BossLeash || (bOutside && Mob->IsEngagedWith(*Target))))
        {
            FinishTechnique(*Mob);
            Mob->WeaponTrace->CloseSwing();
            Mob->GetMesh()->GetAnimInstance()->Montage_Stop(.15f);
            Mob->SetEngagedPlayer(nullptr);
            Enter(EMonsterState::Return);
        }
        if (State == EMonsterState::Return)
        {
            if (HomeRange > 120.)
            {
                Move(*Mob, Home, Def.Speed, Delta);
                Mob->UpdateLocomotion(false);
                return;
            }
            Mob->GetCharacterMovement()->StopMovementImmediately();
            Enter(EMonsterState::Idle, .4f);
        }
        if (bVisible && !bOutside) Mob->SetEngagedPlayer(Target);
    }
    if (State == EMonsterState::Deflected || State == EMonsterState::GuardBroken)
    {
        if (Mob->Combat->CanAct()) Enter(EMonsterState::Chase);
    }
    else if (State == EMonsterState::Technique)
    {
        if (StateTime <= 0.f) ResolveTechnique(*Mob, *Target);
    }
    else if (State == EMonsterState::Windup || State == EMonsterState::Attack)
    {
        auto* Anim = Mob->GetMesh()->GetAnimInstance();
        if (!Anim->Montage_IsActive(StrikeMontage))
        {
            Mob->Combat->SetBusy(false);
            Enter(EMonsterState::Alert, Def.Technique == EMonsterTechnique::Frenzy ? .12f : .35f);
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
        // Keep clean blade-reach spacing so humanoid enemies do not clip inside the first-person camera.
        constexpr double MinCombatSpacing = 126.;
        const float MoveSpeed = Range > FMath::Max(double(Def.StrikeDistance), MinCombatSpacing) ? Def.Speed : 0.f;
        Move(*Mob, Destination, MoveSpeed, Delta);
        if (Mob->Combat->CanAct() && StartTechnique(*Mob, *Target, Range)) { }
        else if (Range > Def.StrikeDistance || ((Def.Technique == EMonsterTechnique::Bolt) && Range > 160.))
            Enter(EMonsterState::Chase);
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

bool AMonsterAIController::StartTechnique(AMonsterCharacter& Mob, ADarkSwordCharacter& Target, double Range)
{
    const auto Type = Mob.GetDefinition()->Technique;
    const bool bPhaseTwo = Mob.IsPhaseTwo();
    const bool bOpener = bPhaseTwo && !bOpenedPhaseTwo;
    if (TechniqueCooldown > 0.f && !bOpener) return false;

    float Windup = 0.f;
    TechniqueRadius = 0.f;
    TechniquePulses = 1;
    TechniquePoint = Target.GetActorLocation();
    const TCHAR* Hint = nullptr;
    switch (Type)
    {
    case EMonsterTechnique::Bolt:
        if (Range > 710.) return false;
        Windup = .75f; Hint = TEXT("装填弩箭"); break;
    case EMonsterTechnique::Lunge:
        if (Range > Mob.GetDefinition()->StrikeDistance || Range < 115.) return false;
        Windup = .38f; Hint = TEXT("蓄势扑击"); break;
    case EMonsterTechnique::Boulder:
        if (Range > 700.) return false;
        Windup = 1.10f;
        TechniqueRadius = Range < 235. ? 245.f : 0.f;
        TechniquePoint = TechniqueRadius > 0.f ? Mob.GetActorLocation() : TechniquePoint;
        Hint = TechniqueRadius > 0.f ? TEXT("震地") : TEXT("举岩");
        break;
    case EMonsterTechnique::GoldWave:
        if (!bPhaseTwo || Range > 760.) return false;
        Windup = bOpener ? 1.45f : 1.04f; Hint = TEXT("圣律金辉 · 横扫剑气"); break;
    case EMonsterTechnique::BloodEruption:
        if (!bPhaseTwo || Range > 780.) return false;
        Windup = bOpener ? 1.6f : 1.28f;
        TechniqueRadius = 255.f; TechniquePulses = 3;
        Hint = TEXT("血潮吟唱 · 离开血阵"); break;
    case EMonsterTechnique::FrostBlink:
        if (Range > 620.) return false;
        if (!bPhaseTwo && (Range > 325. || StrikeIndex % 3 != 2)) return false;
        Windup = bOpener ? 1.4f : 1.05f;
        TechniqueRadius = bPhaseTwo ? 265.f : 305.f;
        TechniquePoint = bPhaseTwo ? Target.GetActorLocation() : Mob.GetActorLocation();
        Hint = bPhaseTwo ? TEXT("霜霰新星 · 瞬步斩") : TEXT("寒霜新星");
        break;
    case EMonsterTechnique::FrostNova:
        if (Range > 265.) return false;
        Windup = .95f; TechniqueRadius = 315.f;
        TechniquePoint = Mob.GetActorLocation(); Hint = TEXT("尖啸蓄力"); break;
    default:
        return false;
    }
    if (bOpener) bOpenedPhaseTwo = true;
    Mob.GetCharacterMovement()->StopMovementImmediately();
    Mob.SetWeaponGuard(false);
    Mob.Combat->SetBusy(true);
    const auto& Anim = *Mob.GetWeaponProfile();
    Mob.PlayWeaponAction(Anim.Attacks.Last().Clip, 1.05f, .16f, .26f);
    const FText Tell = FText::FromString(Hint);
    Mob.SetCombatHint(Tell);
    if (TechniqueRadius > 0.f) ShowTechniqueRing(Mob, TechniqueRadius);
    Enter(EMonsterState::Technique, Windup);
    UE_LOG(LogTemp, Display, TEXT("M7 technique windup id=%s phase=%d kind=%d"),
        *Mob.GetSpawnId().ToString(), bPhaseTwo ? 2 : 1, static_cast<int32>(Type));
    return true;
}

void AMonsterAIController::ShowTechniqueRing(AMonsterCharacter& Mob, float Radius)
{
    if (!TechniqueRing)
    {
        TechniqueRing = NewObject<UInstancedStaticMeshComponent>(&Mob);
        TechniqueRing->SetupAttachment(Mob.GetRootComponent());
        TechniqueRing->SetAbsolute(true, true, true);
        TechniqueRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TechniqueRing->SetCastShadow(false);
        TechniqueRing->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        TechniqueRing->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FantasyWeapons/Materials/M_M7Telegraph.M_M7Telegraph")));
        TechniqueRing->RegisterComponent();
    }
    auto* Material = Cast<UMaterialInstanceDynamic>(TechniqueRing->GetMaterial(0));
    if (!Material) Material = TechniqueRing->CreateDynamicMaterialInstance(0);
    if (Material)
    {
        const auto Type = Mob.GetDefinition()->Technique;
        const FLinearColor Color = Type == EMonsterTechnique::BloodEruption ? FLinearColor(2.f, .035f, .12f)
            : (Type == EMonsterTechnique::Boulder ? FLinearColor(2.f, .67f, .12f) : FLinearColor(.10f, 1.1f, 2.2f));
        Material->SetVectorParameterValue(TEXT("SignalColor"), Color);
    }
    TechniqueRing->ClearInstances();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(M7TechniqueGround), false, &Mob);
    if (const auto* Target = UGameplayStatics::GetPlayerPawn(this, 0)) Query.AddIgnoredActor(Target);
    for (int32 Index = 0; Index < 32; ++Index)
    {
        const float Angle = Index * (360.f / 32.f);
        const FVector Probe = TechniquePoint + FRotator(0, Angle, 0).Vector() * Radius;
        FHitResult Ground;
        if (!GetWorld()->LineTraceSingleByChannel(Ground, Probe + FVector(0,0,55), Probe - FVector(0,0,170), ECC_Visibility, Query))
            continue;
        TechniqueRing->AddInstance(FTransform(FRotator(0, Angle + 90.f, 0), Ground.ImpactPoint + FVector(0,0,2),
            FVector(Radius * .00165, .058, .019)), true);
    }
}

void AMonsterAIController::ResolveTechnique(AMonsterCharacter& Mob, ADarkSwordCharacter& Target)
{
    const auto Type = Mob.GetDefinition()->Technique;
    const FVector From = Mob.GetActorLocation();
    const FVector Toward = (Target.GetActorLocation() - From).GetSafeNormal();
    FCombatHitSpec Hit = Mob.Combat->MakeAttackHit(28.f, 36.f, Mob.GetDefinition()->DamageMultiplier);
    Hit.SourceLocation = From;
    Hit.bShieldContact = Type == EMonsterTechnique::GoldWave || Type == EMonsterTechnique::Bolt
        || Type == EMonsterTechnique::Boulder || Type == EMonsterTechnique::Lunge;
    if (Type == EMonsterTechnique::Lunge)
    {
        FinishTechnique(Mob);
        Mob.LaunchCharacter(Toward.GetSafeNormal2D() * 850.f + FVector(0,0,72.), true, true);
        Attack(Mob, false);
        TechniqueCooldown = 1.8f;
        return;
    }
    if (TechniqueRadius <= 0.f)
    {
        if (auto* Old = Projectile.Get()) Old->Destroy();
        FActorSpawnParameters Params;
        Params.Owner = &Mob;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Direction = (TechniquePoint - From).GetSafeNormal();
        auto* Shot = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), From, Direction.Rotation(), Params);
        if (Shot)
        {
            auto* Mesh = Shot->GetStaticMeshComponent();
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            const bool bBolt = Type == EMonsterTechnique::Bolt;
            const bool bWave = Type == EMonsterTechnique::GoldWave;
            Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, bBolt ? TEXT("/Engine/BasicShapes/Cube.Cube")
                : TEXT("/Engine/BasicShapes/Sphere.Sphere")));
            Shot->SetActorScale3D(bBolt ? FVector(.31, .025, .025) : (bWave ? FVector(.16, 1.55, .27) : FVector(.30)));
            Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FantasyWeapons/Materials/M_M7Telegraph.M_M7Telegraph")));
            if (auto* Material = Mesh->CreateDynamicMaterialInstance(0))
                Material->SetVectorParameterValue(TEXT("SignalColor"), bWave ? FLinearColor(3.0, 1.25, .14)
                    : (bBolt ? FLinearColor(.9, .56, .24) : FLinearColor(.53, .35, .24)));
            Projectile = Shot;
            ProjectileVelocity = Direction * (bBolt ? 1200.f : 660.f);
            ProjectileLifetime = bBolt ? .90f : 1.35f;
            ProjectileHit = Hit;
        }
    }
    else
    {
        const FVector Position = Target.GetActorLocation();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(M7TechniqueImpact), false, &Mob);
        Query.AddIgnoredActor(&Target);
        if (FVector::DistSquared2D(TechniquePoint, Position) <= FMath::Square(TechniqueRadius)
            && FMath::Abs(Position.Z - TechniquePoint.Z) < 130.
            && !GetWorld()->LineTraceTestByChannel(TechniquePoint, Position, ECC_Visibility, Query)
            && (TechniquePoint.Equals(From, 30.) || CanSee(Mob, Target)))
        {
            if (Type == EMonsterTechnique::BloodEruption) Hit.RawDamage *= .68f;
            const auto Result = Target.Combat->ApplyCombatHit(Hit);
            if (Type == EMonsterTechnique::BloodEruption && Result.Damage > 0.f)
                Mob.Combat->RestoreLivingHealth(Mob.Combat->GetHP() + Result.Damage * .5f);
            UE_LOG(LogTemp, Display, TEXT("M7 area hit id=%s damage=%.2f"), *Mob.GetSpawnId().ToString(), Result.Damage);
        }
    }
    if (--TechniquePulses > 0)
    {
        Enter(EMonsterState::Technique, .62f);
        return;
    }
    FinishTechnique(Mob);
    if (Type == EMonsterTechnique::FrostBlink && Mob.IsPhaseTwo() && CanSee(Mob, Target))
    {
        const FVector Offset = Toward.GetSafeNormal2D() * FMath::Clamp(FVector::Dist2D(Target.GetActorLocation(), From) - 115., 0., 400.);
        FHitResult HitWall;
        Mob.SetActorLocation(From + Offset, true, &HitWall, ETeleportType::TeleportPhysics);
        Attack(Mob, false);
    }
    else Enter(EMonsterState::Alert, .48f);
    TechniqueCooldown = Type == EMonsterTechnique::Bolt ? 1.05f : 3.4f;
}

void AMonsterAIController::FinishTechnique(AMonsterCharacter& Mob)
{
    if (TechniqueRing) TechniqueRing->ClearInstances();
    Mob.Combat->SetBusy(false);
    Mob.SetCombatHint(FText::GetEmpty());
}

void AMonsterAIController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Shot = Projectile.Get()) Shot->Destroy();
    Super::EndPlay(Reason);
}

void AMonsterAIController::TickProjectile(AMonsterCharacter& Mob, ADarkSwordCharacter& Target, float Delta)
{
    auto* Shot = Projectile.Get();
    if (!Shot) return;
    const FVector Start = Shot->GetActorLocation();
    FVector End = Start + ProjectileVelocity * Delta;
    ProjectileLifetime -= Delta;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(M7Shot), false, &Mob);
    Query.AddIgnoredActor(&Target);
    FHitResult Obstacle;
    const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Obstacle, Start, End, ECC_Visibility, Query);
    if (bBlocked) End = Obstacle.ImpactPoint;
    const auto* Capsule = Target.GetCapsuleComponent();
    const float Width = Mob.GetDefinition()->Technique == EMonsterTechnique::GoldWave ? 69.f : 4.f;
    const FVector Closest = FMath::ClosestPointOnSegment(Target.GetActorLocation(), Start, End);
    const FVector PlayerOffset = Closest - Target.GetActorLocation();
    FCollisionQueryParams TargetQuery(SCENE_QUERY_STAT(M7ShotVisibility), false, &Mob);
    TargetQuery.AddIgnoredActor(&Target);
    const bool bHit = Target.Combat->GetHP() > 0.f &&
        FMath::Abs(PlayerOffset.Z) < Capsule->GetScaledCapsuleHalfHeight()
        && PlayerOffset.SizeSquared2D() <= FMath::Square(Capsule->GetScaledCapsuleRadius() + Width)
        && !GetWorld()->LineTraceTestByChannel(Closest, Target.GetActorLocation(), ECC_Visibility, TargetQuery);
    if (bHit)
    {
        const auto Result = Target.Combat->ApplyCombatHit(ProjectileHit);
        UE_LOG(LogTemp, Display, TEXT("M7 projectile hit id=%s damage=%.2f"), *Mob.GetSpawnId().ToString(), Result.Damage);
    }
    if (bHit || bBlocked || ProjectileLifetime <= 0.f) Shot->Destroy();
    else Shot->SetActorLocation(End);
}

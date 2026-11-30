#include "Monsters/CaveTrollBossCharacter.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "CombatAttributeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Game/DarkerAudio.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float SlamContact = 1.78f;
constexpr float FirstWindup = 1.2f;
constexpr float FollowupWindup = .87f;
constexpr float SlamRadius = 300.f;
constexpr float Recovery = 1.f;
constexpr double ReengageRadius = 1800.;
constexpr double HomeRadius = 200.;
constexpr float WalkSpeed = 116.f;

UAnimSequence* Clip(const TCHAR* Name)
{
    return LoadObject<UAnimSequence>(nullptr,
        *FString::Printf(TEXT("/Game/DarkSample/CaveTroll/Animations/%s.%s"), Name, Name));
}

FVector Ground(const AActor& Actor, FVector Position, float FallbackZ)
{
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TrollGround), false, &Actor);
    if (Actor.GetWorld()->LineTraceSingleByChannel(Hit, Position + FVector(0, 0, 50),
        Position - FVector(0, 0, 430), ECC_Visibility, Params))
        return Hit.ImpactPoint;
    Position.Z = FallbackZ;
    return Position;
}

}

const FName ACaveTrollBossCharacter::SpawnId(TEXT("cave_troll_boss"));

ACaveTrollBossCharacter::ACaveTrollBossCharacter()
{
    AutoPossessAI = EAutoPossessAI::Disabled;
    GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
    GetMesh()->SetRelativeLocation(FVector(0, 0, -CapsuleHalfHeight));
    GetMesh()->SetAnimInstanceClass(nullptr);
    WarningRing = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("TrollSlamWarning"));
    WarningRing->SetupAttachment(RootComponent);
    WarningRing->SetAbsolute(true, true, true);
    WarningRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WarningRing->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Segment(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Game/DarkSample/CaveTroll/M_TrollWarning.M_TrollWarning"));
    WarningRing->SetStaticMesh(Segment.Object);
    WarningRing->SetMaterial(0, Material.Object);
}

bool ACaveTrollBossCharacter::InitializeBoss()
{
    auto* Skin = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/DarkSample/CaveTroll/CaveTroll_10817.CaveTroll_10817"));
    if (!Skin) return false;
    Idle = Clip(TEXT("Idle"));
    WalkClip = Clip(TEXT("Walk"));
    Run = Clip(TEXT("Run"));
    Slam = Clip(TEXT("Attack_Ground"));
    Swipe = Clip(TEXT("Attack_Swipe"));
    Roar = Clip(TEXT("Shouting"));
    Hit = Clip(TEXT("HitReact"));
    Death = Clip(TEXT("Death"));
    for (const auto* Sequence : {Idle.Get(), WalkClip.Get(), Run.Get(), Slam.Get(), Swipe.Get(), Roar.Get(), Hit.Get(), Death.Get()})
        if (!Sequence || Sequence->GetSkeleton() != Skin->GetSkeleton()) return false;
    auto* TrollDefinition = UMonsterDefinition::CreateNative(this, TEXT("b_cave_troll"));
    if (!TrollDefinition) return false;
    SetMonsterIdentity(*TrollDefinition, SpawnId);

    GetMesh()->SetSkeletalMeshAsset(Skin);
    GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    MountWeapon(nullptr, false);
    ConfigureCombatBody(TEXT("Bip001-Spine"), FVector(69, 65, 102), FVector(0, 0, 22));
    EnableCombatTarget();
    Combat->Initialize(TrollDefinition->MaxHP, TrollDefinition->MaxPoise);
    Combat->MarkHostileNPC();
    Combat->OnCombatEvent.AddUObject(this, &ACaveTrollBossCharacter::OnBossCombatEvent);
    GetCharacterMovement()->MaxWalkSpeed = 140.f;
    GetCharacterMovement()->bRunPhysicsWithNoController = true;
    Anchor = GetActorLocation();
    Play(Idle, true);
    bReady = true;
    UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll spawned %s HP=%.0f"), *Anchor.ToString(), Combat->GetMaxHP());
    return true;
}

void ACaveTrollBossCharacter::Play(UAnimSequence* Sequence, bool bLoop)
{
    if (!Sequence || (bLoop && Playing == Sequence)) return;
    Playing = Sequence;
    GetMesh()->PlayAnimation(Sequence, bLoop);
}

void ACaveTrollBossCharacter::StartAction(EAction Next)
{
    Action = Next;
    Elapsed = 0.f;
    bImpact = false;
    GetCharacterMovement()->StopMovementImmediately();
    if (Next == EAction::Slam || Next == EAction::Swipe)
    {
        Play(Next == EAction::Slam ? Slam.Get() : Swipe.Get(), false);
        const FVector Aim = GetActorLocation() + GetActorForwardVector() * 145. - GetActorRightVector() * 18.;
        ImpactPoint = Ground(*this, Aim, GetActorLocation().Z - CapsuleHalfHeight);
        if (Next == EAction::Slam)
        {
            SetWarning(true);
            DarkerAudio::PlayAt(this, TEXT("Troll_Windup"), ImpactPoint);
        }
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll windup phase=%d double=%d"), bPhaseTwo ? 2 : 1, RemainingSlams);
    }
    else if (Next == EAction::Roar)
    {
        SetWarning(false);
        Play(Roar, false);
        DarkerAudio::PlayAt(this, TEXT("Troll_Roar"), GetActorLocation());
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll phase two HP=%.1f"), Combat->GetHP());
    }
    else if (Next == EAction::Hit)
        Play(Hit, false);
    else if (Next == EAction::Dead)
    {
        SetEngagedPlayer(nullptr);
        SetWarning(false);
        SetActorEnableCollision(false);
        GetCharacterMovement()->DisableMovement();
        Play(Death, false);
        bRewardRolled = BuildCorpseLoot(Reward, Ground(*this, GetActorLocation(), GetActorLocation().Z - CapsuleHalfHeight));
        SaveRewards(0.f);
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll defeated at %s"), *Reward.Location.ToString());
    }
}

void ACaveTrollBossCharacter::OnBossCombatEvent(EWeaponCombatEvent Event)
{
    if (Event != EWeaponCombatEvent::Death && !bReturningHome)
        EngageLocalPlayer();
    if (Event == EWeaponCombatEvent::Death)
        StartAction(EAction::Dead);
    else if (!bPhaseTwo && Combat->GetHP() <= Combat->GetMaxHP() * .5f)
    {
        bPhaseTwo = true;
        RemainingSlams = 0;
        StartAction(EAction::Roar);
    }
    else if (Event == EWeaponCombatEvent::Staggered || Event == EWeaponCombatEvent::GuardBroken
        || (Action == EAction::Pursuit && Event == EWeaponCombatEvent::ReceivedHit))
    {
        SetWarning(false);
        StartAction(EAction::Hit);
    }
}

void ACaveTrollBossCharacter::SetWarning(bool bShow)
{
    WarningRing->ClearInstances();
    if (!bShow) return;
    constexpr int32 Segments = 40;
    for (int32 Index = 0; Index < Segments; ++Index)
    {
        const float Angle = Index * (360.f / Segments);
        const FVector Direction = FRotator(0, Angle, 0).Vector();
        const float Radius = bPhaseTwo && RemainingSlams == 1 ? 390.f : SlamRadius;
        const FVector Position = Ground(*this, ImpactPoint + Direction * Radius + FVector(0, 0, 15), ImpactPoint.Z);
        WarningRing->AddInstance(FTransform(FRotator(0, Angle + 90, 0), Position + FVector(0, 0, 2),
            FVector(.28, .042, .019)), true);
    }
}

void ACaveTrollBossCharacter::Strike(ADarkSwordCharacter& Player)
{
    bImpact = true;
    SetWarning(false);
    const bool bSlam = Action == EAction::Slam;
    if (bSlam) DarkerAudio::PlayAt(this, TEXT("Troll_Impact"), ImpactPoint);
    const FVector Position = Player.GetActorLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TrollObstruction), false, this);
    Query.AddIgnoredActor(&Player);
    const float Radius = bSlam ? (bPhaseTwo && RemainingSlams == 1 ? 390.f : SlamRadius) : 205.f;
    if (FMath::Abs(Position.Z - ImpactPoint.Z - 90.) > 105.
        || FVector::DistSquared2D(Position, ImpactPoint) > FMath::Square(Radius)
        || GetWorld()->LineTraceTestByChannel(ImpactPoint + FVector(0, 0, 80), Position, ECC_Visibility, Query))
    {
        if (bSlam) ++EvadedSlams;
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll attack evaded"));
        return;
    }

    FCombatHitSpec Spec;
    Spec.RawDamage = bSlam ? 38.f : 25.f;
    Spec.PoiseDamage = bSlam ? 44.f : 26.f;
    Spec.GuardDamage = bSlam ? 60.f : 34.f;
    Spec.bShieldContact = true;
    Spec.SourceLocation = GetActorLocation();
    const auto Result = Player.Combat->ApplyCombatHit(Spec);
    if (Result.bEvaded)
    {
        if (bSlam) ++EvadedSlams;
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll attack evaded by dodge"));
    }
    else if (Result.bBlocked)
    {
        if (bSlam) ++BlockedSlams;
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll attack blocked chip=%.1f guard=%.1f"),
            Result.Damage, Player.Combat->GetGuardPoise());
    }
    else
    {
        if (bSlam) ++LandedSlams;
        UE_LOG(LogTemp, Display, TEXT("M4 Cave Troll attack landed HP=%.1f"), Player.Combat->GetHP());
    }
}

void ACaveTrollBossCharacter::SaveRewards(float Delta)
{
    RewardRetry -= Delta;
    if (!bRewardRolled || RewardRetry > 0.f || bRewardPlaced) return;
    RewardRetry = .5f;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    FString Error;
    if (!bRewardSaved && Instance)
        bRewardSaved = Instance->RecordCorpse(SpawnId, Reward, Error);
    if (bRewardSaved && Elapsed >= Death->GetPlayLength() - .15f)
        if (auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>())
            bRewardPlaced = Mode->PlaceCorpse(SpawnId, Reward);
}

void ACaveTrollBossCharacter::Tick(float Delta)
{
    ADarkSwordCharacter::Tick(Delta);
    if (!bReady || Combat->IsFrozen()) return;
    Elapsed += Delta;
    if (Action == EAction::Dead)
    {
        SaveRewards(Delta);
        return;
    }
    auto* Player = Cast<ADarkSwordCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    const bool bPlayerAlive = Player && Player->Combat->GetHP() > 0.f;
    if (Action == EAction::Slam || Action == EAction::Swipe)
    {
        const bool bSlam = Action == EAction::Slam;
        const float Contact = bSlam ? (RemainingSlams == 1 ? FollowupWindup : FirstWindup) : 1.05f;
        if (!bImpact && Elapsed >= Contact)
        {
            if (bPlayerAlive) Strike(*Player);
            else
            {
                bImpact = true;
                SetWarning(false);
            }
        }
        if (auto* Animation = GetMesh()->GetSingleNodeInstance())
        {
            const float SourceContact = bSlam ? SlamContact : 1.12f;
            const float SourceTime = Elapsed < Contact ? Elapsed * SourceContact / Contact
                : FMath::Lerp(SourceContact, Playing->GetPlayLength(), FMath::Clamp((Elapsed - Contact) / Recovery, 0.f, 1.f));
            Animation->SetPlayRate(0.f);
            Animation->SetPosition(SourceTime, false);
        }
        if (Elapsed >= Contact + Recovery)
        {
            if (bSlam && RemainingSlams > 1 && bPlayerAlive)
            {
                --RemainingSlams;
                SetActorRotation((Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
                StartAction(EAction::Slam);
            }
            else
            {
                RemainingSlams = 0;
                StartAction(EAction::Pursuit);
            }
        }
        return;
    }
    if (Action == EAction::Roar || Action == EAction::Hit)
    {
        if (Elapsed >= Playing->GetPlayLength()) StartAction(EAction::Pursuit);
        return;
    }
    const FVector Position = GetActorLocation();
    const FVector Offset = bPlayerAlive ? Player->GetActorLocation() - Position : FVector::ZeroVector;
    const double RangeSquared = Offset.SizeSquared2D();
    bool bCanSeePlayer = false;
    if (bPlayerAlive && RangeSquared <= FMath::Square(1450.) && FMath::Abs(Offset.Z) <= 190.)
    {
        FCollisionQueryParams Vision(SCENE_QUERY_STAT(TrollVision), false, this);
        Vision.AddIgnoredActor(Player);
        bCanSeePlayer = !GetWorld()->LineTraceTestByChannel(Position, Player->GetActorLocation(), ECC_Visibility, Vision);
    }

    const FVector ToHome = Anchor - Position;
    const double HomeDistanceSquared = ToHome.SizeSquared2D();
    if (!bReturningHome && (HomeDistanceSquared > FMath::Square(BossLeash)
        || (bPlayerAlive && FVector::DistSquared2D(Player->GetActorLocation(), Anchor) > FMath::Square(BossLeash)
            && IsEngagedWith(*Player))))
    {
        bReturningHome = true;
        SetEngagedPlayer(nullptr);
        GetCharacterMovement()->StopMovementImmediately();
    }
    if (bReturningHome)
    {
        const double StopRadius = bCanSeePlayer ? ReengageRadius : HomeRadius;
        if (HomeDistanceSquared > FMath::Square(StopRadius))
        {
            const FVector Direction = ToHome.GetSafeNormal2D();
            SetActorRotation(FMath::RInterpTo(GetActorRotation(), Direction.Rotation(), Delta, 4.5f));
            GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
            AddMovementInput(Direction, 1.f, true);
            Play(WalkClip, true);
            return;
        }
        bReturningHome = false;
        GetCharacterMovement()->StopMovementImmediately();
    }
    if (!bCanSeePlayer)
    {
        Play(Idle, true);
        return;
    }
    if (FVector::DistSquared2D(Player->GetActorLocation(), Anchor) <= FMath::Square(BossLeash))
        SetEngagedPlayer(Player);
    SetActorRotation(FMath::RInterpTo(GetActorRotation(), Offset.GetSafeNormal2D().Rotation(), Delta, 4.5f));
    if (RangeSquared < FMath::Square(255.) && Elapsed > NextAttack && Combat->CanAct())
    {
        ++AttackIndex;
        const bool bSlam = AttackIndex % 3 != 0;
        RemainingSlams = bSlam && bPhaseTwo ? 2 : 0;
        NextAttack = .45f;
        StartAction(bSlam ? EAction::Slam : EAction::Swipe);
    }
    else if (RangeSquared >= FMath::Square(220.))
    {
        const bool bRun = bPhaseTwo && RangeSquared > FMath::Square(700.);
        GetCharacterMovement()->MaxWalkSpeed = bRun ? 190.f : WalkSpeed;
        AddMovementInput(Offset.GetSafeNormal2D(), 1.f, true);
        Play(bRun ? Run.Get() : WalkClip.Get(), true);
    }
    else
        Play(Idle, true);
}

FText ACaveTrollBossCharacter::CombatHint() const
{
    if (Action == EAction::Roar) return FText::FromString(TEXT("半血咆哮 · 双锤连砸"));
    if (Action == EAction::Slam && !bImpact) return FText::FromString(TEXT("重锤蓄力 · 离开落点或举盾"));
    if (Action == EAction::Slam) return FText::FromString(TEXT("收锤 · 进攻窗口"));
    return FText::GetEmpty();
}

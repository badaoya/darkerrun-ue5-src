#include "DungeonDuel.h"
#include "VillagePlayer.h"
#include "SwordViewPose.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
constexpr float EnemyAttackSpeed = .8f;
constexpr float EnemyImpactTime = .64f;
constexpr float EnemyReach = 165.f;
constexpr float PlayerReach = 185.f;

bool Facing(const AActor* From, const AActor* To, double MinDot)
{
    const FVector Direction = (To->GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D();
    return FVector::DotProduct(From->GetActorForwardVector(), Direction) >= MinDot;
}

UAnimSequence* DuelClip(const TCHAR* Name)
{
    const FString Path = FString::Printf(TEXT("/Game/SwordMotion/Original/%s.%s"), Name, Name);
    return LoadObject<UAnimSequence>(nullptr, *Path);
}
}

ADungeonDuel::ADungeonDuel()
{
    PrimaryActorTick.bCanEverTick = true;
}

bool ADungeonDuel::IsEnemyAlive() const
{
    return IsValid(Enemy.Get()) && EnemyHP > 0;
}

void ADungeonDuel::RestoreLivingHealth(int32 Health)
{
    if (PlayerHP > 0)
        PlayerHP = FMath::Clamp(Health, 1, MaxHealth);
}

void ADungeonDuel::Initialize(ADarkSwordCharacter* InPlayer)
{
    if (!IsValid(InPlayer) || IsValid(Enemy)) return;
    Player = InPlayer;
    BlockSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/DuelAudio/shield_block1.shield_block1"));
    GuardHitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/DuelAudio/guard_sword_hit.guard_sword_hit"));
    Idle = DuelClip(TEXT("Idle"));
    Walk = DuelClip(TEXT("Walk_F"));
    ArmedMove = DuelClip(TEXT("ArmedMove"));
    Attack = DuelClip(TEXT("Attack_01"));
    ShieldBlock = DuelClip(TEXT("ShieldBlock"));
    SwordDeflected = DuelClip(TEXT("SwordDeflected"));
    if (!ensure(Idle && Walk && ArmedMove && Attack && ShieldBlock && SwordDeflected)) return;

    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    const FVector Spawn(0., 4930., 103.);
    Enemy = GetWorld()->SpawnActor<ADarkSwordCharacter>(ADarkSwordCharacter::StaticClass(), Spawn, FRotator(0., -90., 0.), Params);
    if (!ensureMsgf(IsValid(Enemy), TEXT("Dungeon enemy spawn obstructed at %s"), *Spawn.ToString())) return;
    Enemy->MountWeapon(Player->GetWeaponProfile(), true);
    Enemy->Tags.Add(TEXT("DungeonGuard"));
    Enemy->bUseControllerRotationYaw = false;
    auto* Move = Enemy->GetCharacterMovement();
    Move->bRunPhysicsWithNoController = true;
    Move->SetMovementMode(MOVE_Walking);
    Move->MaxWalkSpeed = 160.f;
    Move->BrakingDecelerationWalking = 1600.f;
    EnemyAnim = Cast<USwordAnimation>(Enemy->GetMesh()->GetAnimInstance());
    if (!ensure(EnemyAnim)) return;
    EnemyAnim->GuardHit = DuelClip(TEXT("GuardHitFront"));
    ensure(EnemyAnim->GuardHit && EnemyAnim->GuardHit->IsValidAdditive());
    EnemyAnim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
    if (auto* Controller = Player->GetController()) AddTickPrerequisiteActor(Controller);
    Player->GetMesh()->AddTickPrerequisiteActor(this);
    Enemy->GetMesh()->AddTickPrerequisiteActor(this);
    SetEnemyStride(false);
    // Extend the alcove candlelight onto the two moving fighters.
    auto* CandleBounce = NewObject<UPointLightComponent>(this);
    AddInstanceComponent(CandleBounce);
    CandleBounce->SetMobility(EComponentMobility::Movable);
    CandleBounce->SetIntensityUnits(ELightUnits::Candelas);
    CandleBounce->SetIntensity(46.f);
    CandleBounce->SetLightColor(FLinearColor(1.f,.76f,.53f));
    CandleBounce->SetAttenuationRadius(780.f);
    CandleBounce->SetSourceRadius(70.f);
    CandleBounce->SetCastShadows(false);
    CandleBounce->SetWorldLocation(FVector(-224.,4530.,220.));
    CandleBounce->RegisterComponent();

    PhaseTime = 1.8f;
    UE_LOG(LogTemp, Display, TEXT("Dungeon duel ready: player %s, enemy %s"), *Player->GetActorLocation().ToString(), *Enemy->GetActorLocation().ToString());
}

void ADungeonDuel::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Reason == EEndPlayReason::Destroyed && IsValid(Enemy)) Enemy->Destroy();
    Super::EndPlay(Reason);
}

void ADungeonDuel::SetEnemyStride(bool bWalking)
{
    EnemyAnim->Ground = bWalking ? Walk : Idle;
    EnemyAnim->WeaponPose = bWalking ? ArmedMove : Idle;
    EnemyAnim->bIsMoving = bWalking;
}

bool ADungeonDuel::InReach(const ADarkSwordCharacter* From, const ADarkSwordCharacter* To, float Range) const
{
    const FVector A = From->GetActorLocation();
    const FVector B = To->GetActorLocation();
    if (FVector::DistSquared2D(A, B) > FMath::Square(Range) || FMath::Abs(A.Z - B.Z) > 114. || !Facing(From, To, .44)) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DungeonMelee), false, From);
    Query.AddIgnoredActor(To);
    const FVector Chest(0., 0., 20.);
    return !GetWorld()->LineTraceTestByChannel(A + Chest, B + Chest, ECC_Visibility, Query);
}

void ADungeonDuel::ShowEvent(EDuelEvent Event)
{
    if (Event == EDuelEvent::Blocked && BlockSound) UGameplayStatics::PlaySound2D(this,BlockSound,.8f);
    LastEvent = Event;
    EventTimeRemaining = .75f;
    UE_LOG(LogTemp, Display, TEXT("Dungeon duel event %d, player %d, enemy %d"), int32(Event), PlayerHP, EnemyHP);
}

void ADungeonDuel::SetGuard(bool bRaised)
{
    bGuarding = bRaised && IsValid(Enemy) && Phase != EDuelPhase::Won && Phase != EDuelPhase::Lost;
    if (!bGuarding && PlayerBlockMontage.IsValid())
    {
        if (auto* Instance = IsValid(Player) ? Player->GetMesh()->GetAnimInstance() : nullptr)
            Instance->Montage_Stop(.08f, PlayerBlockMontage.Get());
        PlayerBlockMontage.Reset();
    }
}

void ADungeonDuel::PlayerStrike()
{
    if (!IsValid(Player) || !IsValid(Enemy) || bGuarding || StrikeCooldown > 0.f || Phase == EDuelPhase::Won || Phase == EDuelPhase::Lost) return;
    UAnimInstance* Instance = Player->GetMesh()->GetAnimInstance();
    UAnimMontage* Swing = Instance ? Instance->GetCurrentActiveMontage() : nullptr;
    if (!Swing || LastSwing.Get() == Swing) return;
    LastSwing = Swing;
    StrikeCooldown = .35f;
    if (!InReach(Player, Enemy, PlayerReach))
    {
        ShowEvent(EDuelEvent::Miss);
        return;
    }
    EnemyHP = FMath::Max(0, EnemyHP - 25);
    EnemyAnim->GuardHitStartTime = GetWorld()->GetTimeSeconds();
    if (GuardHitSound) UGameplayStatics::PlaySound2D(this, GuardHitSound);
    ShowEvent(EDuelEvent::EnemyHit);
    if (EnemyHP == 0)
    {
        Phase = EDuelPhase::Won;
        PhaseTime = 0.f;
        bGuarding = false;
        Enemy->GetCharacterMovement()->DisableMovement();
        Enemy->SetActorEnableCollision(false);
        EnemyAnim->Montage_Stop(.1f);
        SetEnemyStride(false);
    }
}

void ADungeonDuel::ResolveEnemySwing()
{
    if (InReach(Enemy, Player, EnemyReach))
    {
        if (bGuarding && Facing(Player, Enemy, .35))
        {
            PlayBlockReactions();
            ShowEvent(EDuelEvent::Blocked);
        }
        else
        {
            PlayerHP = FMath::Max(0, PlayerHP - 20);
            ShowEvent(EDuelEvent::PlayerHit);
        }
    }
    if (PlayerHP == 0)
    {
        Phase = EDuelPhase::Lost;
        bGuarding = false;
        Player->GetCharacterMovement()->DisableMovement();
        return;
    }
    Phase = EDuelPhase::Recovering;
    PhaseTime = FMath::Max(.85f, Attack->GetPlayLength() / EnemyAttackSpeed - EnemyImpactTime + .32f);
}

void ADungeonDuel::PlayBlockReactions()
{
    // Both original montages use UpperBody with ordinary, non-additive sequences.
    const FName Slot(TEXT("UpperBody"));
    if (auto* Instance = Player->GetMesh()->GetAnimInstance())
    {
        UAnimMontage* Current = Instance->GetCurrentActiveMontage();
        if (!Current || Current == PlayerBlockMontage.Get())
        {
            FAlphaBlendArgs In, Out;
            In.BlendTime = .1f;
            In.BlendOption = EAlphaBlendOption::Linear;
            Out.BlendTime = .16f;
            Out.BlendOption = EAlphaBlendOption::Cubic;
            PlayerBlockMontage = Instance->PlaySlotAnimationAsDynamicMontage_WithBlendArgs(
                ShieldBlock, Slot, In, Out, 1.11f);
        }
    }
    EnemyAnim->StopSlotAnimation(.07f, TEXT("DefaultSlot"));
    EnemyAnim->PlaySlotAnimationAsDynamicMontage(SwordDeflected, Slot, .07f, .16f);
}

void ADungeonDuel::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsValid(Player) || !IsValid(Enemy) || !EnemyAnim) return;
    EventTimeRemaining = FMath::Max(0.f, EventTimeRemaining - DeltaSeconds);
    StrikeCooldown = FMath::Max(0.f, StrikeCooldown - DeltaSeconds);
    if (Phase == EDuelPhase::Lost) return;
    if (Phase == EDuelPhase::Won)
    {
        PhaseTime = FMath::Min(1.f, PhaseTime + DeltaSeconds / .48f);
        const float Fall = FMath::SmoothStep(0.f, 1.f, PhaseTime);
        Enemy->GetMesh()->SetRelativeRotation(FRotator(0., -90., Fall * 84.));
        return;
    }
    if (Phase != EDuelPhase::Chasing)
    {
        PhaseTime -= DeltaSeconds;
        if (PhaseTime > 0.f) return;
        if (Phase == EDuelPhase::Windup)
        {
            ResolveEnemySwing();
            return;
        }
        Phase = EDuelPhase::Chasing;
    }

    const FVector ToPlayer = Player->GetActorLocation() - Enemy->GetActorLocation();
    const FVector Direction = ToPlayer.GetSafeNormal2D();
    const FRotator Target(0., Direction.Rotation().Yaw, 0.);
    Enemy->SetActorRotation(FMath::RInterpConstantTo(Enemy->GetActorRotation(), Target, DeltaSeconds, 260.f));
    if (!InReach(Enemy, Player, 136.f))
    {
        Enemy->AddMovementInput(Direction, 1.f, true);
        SetEnemyStride(Enemy->GetVelocity().SizeSquared2D() > 16.f);
        return;
    }
    Enemy->GetCharacterMovement()->StopMovementImmediately();
    SetEnemyStride(false);
    EnemyAnim->PlaySlotAnimationAsDynamicMontage(Attack, TEXT("DefaultSlot"), .10f, .16f, EnemyAttackSpeed);
    Phase = EDuelPhase::Windup;
    PhaseTime = EnemyImpactTime;
}

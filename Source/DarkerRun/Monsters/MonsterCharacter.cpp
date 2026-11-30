#include "Monsters/MonsterCharacter.h"
#include "Monsters/MonsterAIController.h"
#include "Animation/AnimSequence.h"
#include "CombatAttributeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "SwordViewPose.h"
#include "WeaponTraceComponent.h"

AMonsterCharacter::AMonsterCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    AIControllerClass = AMonsterAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw = false;
}

void AMonsterCharacter::SetMonsterIdentity(UMonsterDefinition& InDefinition, FName InSpawnId)
{
    Definition = &InDefinition;
    SpawnId = InSpawnId;
    PatrolOrigin = GetActorLocation();
}

void AMonsterCharacter::Initialize(UMonsterDefinition& InDefinition, FName InSpawnId)
{
    SetMonsterIdentity(InDefinition, InSpawnId);
    SetActorScale3D(FVector(Definition->VisualScale));
    if (Definition->Skin != GetMesh()->GetSkeletalMeshAsset()) GetMesh()->SetSkeletalMeshAsset(Definition->Skin);
    if (Definition->Tunic)
    {
        const auto& Materials = Definition->Skin->GetMaterials();
        for (int32 Index = 0; Index < Materials.Num(); ++Index)
            if (Materials[Index].MaterialSlotName.ToString().StartsWith(TEXT("SK_Chest_")))
                GetMesh()->SetMaterial(Index, Definition->Tunic);
    }
    Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/SwordMotion/Original/Walk_F.Walk_F"));
    MountWeapon(Definition->Weapon, Definition->bShield);
    WeaponTrace->DeflectedSeconds = Definition->DeflectedSeconds;
    Combat->Initialize(Definition->MaxHP, Definition->MaxPoise);
    FCombatEquipment Stats;
    Stats.MaxHealth = Definition->MaxHP;
    Stats.bCanBlock = Definition->bShield;
    Stats.BlockMitigationPct = Definition->bShield ? 65.f : 0.f;
    Stats.GuardPoise = Definition->bShield ? 65.f : 0.f;
    Stats.WeaponStatus = Definition->StatusType;
    Stats.WeaponStatusBuildup = Definition->StatusBuildup;
    Combat->SetPlayerEquipment(Stats, false);
    Combat->MarkHostileNPC();
    Combat->OnCombatEvent.AddUObject(this, &AMonsterCharacter::OnMonsterCombatEvent);
    EnableCombatTarget();
    if (auto* AI = GetController()) GetMesh()->AddTickPrerequisiteActor(AI);
    GetMesh()->AddTickPrerequisiteComponent(GetCharacterMovement());
    UpdateLocomotion(false);
    UE_LOG(LogTemp, Display, TEXT("M3 monster %s spawned at %s"), *SpawnId.ToString(), *PatrolOrigin.ToString());
}

void AMonsterCharacter::UpdateLocomotion(bool bGuarding)
{
    if (!Definition) return;
    if (auto* Anim = Cast<USwordAnimation>(GetMesh()->GetAnimInstance()))
    {
        const auto* Profile = GetWeaponProfile();
        const bool bMoving = GetVelocity().SizeSquared2D() > 36.;
        Anim->Ground = bMoving ? Walk.Get() : Profile->Idle.Get();
        Anim->WeaponPose = bGuarding ? Profile->GuardIdle.Get() : (bMoving ? Profile->ArmedMove.Get() : Profile->Idle.Get());
        Anim->bIsMoving = bMoving;
    }
}

bool AMonsterCharacter::IsEngagedWith(const APawn& Player) const
{
    return IsRegionalBoss() && EngagedPlayer.Get() == &Player && Combat->GetHP() > 0.f;
}

void AMonsterCharacter::SetEngagedPlayer(APawn* Player)
{
    if (IsRegionalBoss()) EngagedPlayer = Player;
}

void AMonsterCharacter::EngageLocalPlayer()
{
    auto* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (Player && FVector::DistSquared2D(Player->GetActorLocation(), PatrolOrigin) <= FMath::Square(BossLeash))
        SetEngagedPlayer(Player);
}

FText AMonsterCharacter::CombatHint() const
{
    return TechniqueHint;
}

void AMonsterCharacter::OnMonsterCombatEvent(EWeaponCombatEvent Event)
{
    if (auto* AI = Cast<AMonsterAIController>(GetController())) AI->OnCombatEvent(Event);
    if (Event == EWeaponCombatEvent::Death)
    {
        SetEngagedPlayer(nullptr);
        SetActorEnableCollision(false);
        GetCharacterMovement()->DisableMovement();
        if (auto* Anim = GetMesh()->GetAnimInstance()) Anim->Montage_Stop(.12f);
        UpdateLocomotion(false);
        PersistCorpse();
    }
    else if (IsRegionalBoss())
    {
        EngageLocalPlayer();
        if (Combat->GetHP() <= Combat->GetMaxHP() * .5f)
            bRegionalPhaseTwo = true;
    }
}

bool AMonsterCharacter::BuildCorpseLoot(FDarkerCorpseLoot& Loot, FVector Ground) const
{
    const auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance || !Instance->IsExpedition() || !Definition) return false;
    const uint32 Seed = HashCombine(GetTypeHash(Instance->GetProgress().ActiveRun.RunId), GetTypeHash(SpawnId.ToString()));
    FRandomStream Random(static_cast<int32>(Seed));
    return Definition->BuildLoot(Loot, Ground, Random);
}

void AMonsterCharacter::PersistCorpse()
{
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance || !Instance->IsExpedition()) return;
    if (!RolledLoot.IsSet())
    {
        const FVector Origin = GetActorLocation();
        FHitResult Floor;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(MonsterCorpseGround), false, this);
        const bool bFloor = GetWorld()->LineTraceSingleByChannel(Floor, Origin, Origin - FVector(0,0,250), ECC_Visibility, Params);
        const FVector Ground = bFloor ? Floor.ImpactPoint : Origin - FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        FDarkerCorpseLoot Loot;
        if (!BuildCorpseLoot(Loot, Ground)) return;
        RolledLoot = MoveTemp(Loot);
    }
    FString Error;
    bCorpseSaved = Instance->RecordCorpse(SpawnId, RolledLoot.GetValue(), Error);
}

void AMonsterCharacter::TickDeathCloud(float Delta)
{
    if (Definition->Technique != EMonsterTechnique::RotCloud || DeathCloudClock >= 4.f) return;
    DeathCloudClock += Delta;
    if (DeathCloudClock < DeathCloudNextPulse) return;
    DeathCloudNextPulse += 1.f;
    auto* Player = Cast<ADarkSwordCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (!Player || FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(235.)) return;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RotCloud), false, this);
    Query.AddIgnoredActor(Player);
    if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), Player->GetActorLocation(), ECC_Visibility, Query)) return;
    FCombatHitSpec Hit;
    Hit.RawDamage = 2.f;
    Hit.Status = ECombatStatus::ScarletRot;
    Hit.StatusBuildup = Definition->StatusBuildup;
    Hit.SourceLocation = GetActorLocation();
    Player->Combat->ApplyCombatHit(Hit);
}

void AMonsterCharacter::Tick(float Delta)
{
    Super::Tick(Delta);
    if (Combat->GetHP() > 0.f && HasOffHand() && !Combat->IsFrozen())
        UpdateGuardView(Combat->IsGuarding(), 0.f, Delta, false);
    if (!Definition || Combat->GetHP() > 0.f || Combat->IsFrozen()) return;
    TickDeathCloud(Delta);
    if (bFallen) return;
    FallElapsed += Delta;
    const float Alpha = FMath::SmoothStep(0.f, .46f, FallElapsed);
    GetMesh()->SetRelativeRotation(FRotator(0, -90, 86.f * Alpha));
    GetMesh()->SetRelativeLocation(FVector(0, 0, -97 + 12.f * Alpha));
    if (FallElapsed < .46f || FallElapsed < CorpseRetry) return;
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!bCorpseSaved) PersistCorpse();
    if (Mode && bCorpseSaved) bFallen = Mode->PlaceCorpse(SpawnId, RolledLoot.GetValue());
    CorpseRetry = FallElapsed + .5f;
}

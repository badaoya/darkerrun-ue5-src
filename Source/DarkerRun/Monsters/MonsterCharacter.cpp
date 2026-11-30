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
#include "SwordViewPose.h"
#include "WeaponTraceComponent.h"

AMonsterCharacter::AMonsterCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    AIControllerClass = AMonsterAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw = false;
}

void AMonsterCharacter::Initialize(UMonsterDefinition& InDefinition, FName InSpawnId)
{
    Definition = &InDefinition;
    SpawnId = InSpawnId;
    PatrolOrigin = GetActorLocation();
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
    Combat->Initialize(Definition->HP, Definition->Poise);
    FCombatEquipment Stats;
    Stats.MaxHealth = Definition->HP;
    Stats.bCanBlock = Definition->bShield;
    Stats.BlockMitigationPct = Definition->bShield ? 65.f : 0.f;
    Stats.GuardPoise = Definition->bShield ? 65.f : 0.f;
    Stats.WeaponStatus = Definition->InnateStatus;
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

void AMonsterCharacter::OnMonsterCombatEvent(EWeaponCombatEvent Event)
{
    if (auto* AI = Cast<AMonsterAIController>(GetController())) AI->OnCombatEvent(Event);
    if (Event == EWeaponCombatEvent::Death)
    {
        SetActorEnableCollision(false);
        if (auto* Anim = GetMesh()->GetAnimInstance()) Anim->Montage_Stop(.12f);
        UpdateLocomotion(false);
    }
}

void AMonsterCharacter::Tick(float Delta)
{
    Super::Tick(Delta);
    if (Combat->GetHP() > 0.f && HasOffHand() && !Combat->IsFrozen())
        UpdateGuardView(Combat->IsGuarding(), 0.f, Delta, false);
    if (!Definition || Combat->GetHP() > 0.f || bFallen || Combat->IsFrozen()) return;
    FallElapsed += Delta;
    const float Alpha = FMath::SmoothStep(0.f, .46f, FallElapsed);
    GetMesh()->SetRelativeRotation(FRotator(0, -90, 86.f * Alpha));
    GetMesh()->SetRelativeLocation(FVector(0, 0, -97 + 12.f * Alpha));
    if (FallElapsed < .46f || FallElapsed < CorpseRetry) return;
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Mode || !Instance || !Instance->IsExpedition()) return;
    if (!RolledLoot.IsSet())
    {
        const FVector Origin = GetActorLocation();
        FHitResult Floor;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(MonsterCorpseGround), false, this);
        const bool bFloor = GetWorld()->LineTraceSingleByChannel(Floor, Origin, Origin - FVector(0,0,250), ECC_Visibility, Params);
        const FVector Ground = bFloor ? Floor.ImpactPoint : Origin - FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        const uint32 Seed = HashCombine(GetTypeHash(Instance->GetProgress().ActiveRun.RunId), GetTypeHash(SpawnId.ToString()));
        FRandomStream Random(static_cast<int32>(Seed));
        RolledLoot = Definition->RollLoot(Ground, Random);
    }
    bFallen = Mode->PlaceCorpse(SpawnId, RolledLoot.GetValue());
    CorpseRetry = FallElapsed + .5f;
}

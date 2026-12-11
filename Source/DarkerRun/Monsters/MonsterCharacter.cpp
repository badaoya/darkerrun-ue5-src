#include "Monsters/MonsterCharacter.h"
#include "Monsters/MonsterAIController.h"
#include "Animation/AnimSequence.h"
#include "CombatAttributeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "EngineUtils.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "SwordViewPose.h"
#include "WeaponTraceComponent.h"

AMonsterCharacter::AMonsterCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    AIControllerClass = AMonsterAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw = false;
}

void AMonsterCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMonsterCharacter, ReplicatedMonsterId);
    DOREPLIFETIME(AMonsterCharacter, SpawnId);
    DOREPLIFETIME(AMonsterCharacter, bRegionalPhaseTwo);
}

void AMonsterCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority() && !ReplicatedMonsterId.IsNone() && !Definition)
        OnRep_ReplicatedMonsterId();
}

void AMonsterCharacter::SetMonsterIdentity(UMonsterDefinition& InDefinition, FName InSpawnId)
{
    Definition = &InDefinition;
    ReplicatedMonsterId = InDefinition.Id;
    SpawnId = InSpawnId;
    PatrolOrigin = GetActorLocation();
}

void AMonsterCharacter::OnRep_ReplicatedMonsterId()
{
    if (ReplicatedMonsterId.IsNone()) return;
    if (!Definition)
        Definition = UMonsterDefinition::CreateNative(this, ReplicatedMonsterId);
    if (!Definition) return;
    SetActorScale3D(FVector(Definition->VisualScale));
    if (Definition->Skin && Definition->Skin != GetMesh()->GetSkeletalMeshAsset())
        GetMesh()->SetSkeletalMeshAsset(Definition->Skin);
    ApplyCryptGuardianVisuals();
    Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/SwordMotion/Original/Walk_F.Walk_F"));
    if (Definition->bShield)
        MountShield(TEXT("t1_round_shield"));
    MountWeapon(Definition->Weapon, Definition->bShield);
    EnableCombatTarget();
    UpdateLocomotion(false);
}

void AMonsterCharacter::ApplyCryptGuardianVisuals()
{
    if (!Definition || !Definition->Skin) return;
    const auto& Materials = Definition->Skin->GetMaterials();
    const bool bCryptGuardian = Definition->MapId == EDarkerMap::DepthsBelow || Definition->Id == TEXT("m_shield_guard");
    UMaterialInterface* BlackHair = bCryptGuardian
        ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModularMedievalNPC/CharacterParts/Materials/M_ma_beard_01_black.M_ma_beard_01_black"))
        : nullptr;
    for (int32 Index = 0; Index < Materials.Num(); ++Index)
    {
        const FString Slot = Materials[Index].MaterialSlotName.ToString();
        if (Definition->Tunic && Slot.StartsWith(TEXT("SK_Chest_")))
            GetMesh()->SetMaterial(Index, Definition->Tunic);

        if (bCryptGuardian)
        {
            if (Slot.StartsWith(TEXT("SK_Chest_")))
            {
                if (auto* Dyn = GetMesh()->CreateDynamicMaterialInstance(Index))
                {
                    Dyn->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.08f, 0.075f, 0.085f, 1.f));
                    Dyn->SetScalarParameterValue(TEXT("Metallic"), 0.25f);
                    Dyn->SetScalarParameterValue(TEXT("Roughness"), 0.62f);
                }
            }
            else if (Slot.StartsWith(TEXT("SK_Arm_")))
            {
                if (auto* Dyn = GetMesh()->CreateDynamicMaterialInstance(Index))
                    Dyn->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.10f, 0.095f, 0.095f, 1.f));
            }
            else if (Slot.StartsWith(TEXT("SK_Leg_")))
            {
                if (auto* Dyn = GetMesh()->CreateDynamicMaterialInstance(Index))
                    Dyn->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.07f, 0.07f, 0.075f, 1.f));
            }
            else if (Slot.StartsWith(TEXT("SK_Hair_")))
            {
                if (BlackHair)
                    GetMesh()->SetMaterial(Index, BlackHair);
                if (auto* Dyn = GetMesh()->CreateDynamicMaterialInstance(Index))
                    Dyn->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.025f, 0.022f, 0.022f, 1.f));
            }
            else if (Slot.StartsWith(TEXT("SK_Hat_")))
            {
                for (int32 LOD = 0; LOD < Definition->Skin->GetLODNum(); ++LOD)
                    GetMesh()->ShowMaterialSection(Index, Index, false, LOD);
            }
        }
    }
}

void AMonsterCharacter::Initialize(UMonsterDefinition& InDefinition, FName InSpawnId)
{
    SetMonsterIdentity(InDefinition, InSpawnId);
    SetActorScale3D(FVector(Definition->VisualScale));
    if (Definition->Skin != GetMesh()->GetSkeletalMeshAsset()) GetMesh()->SetSkeletalMeshAsset(Definition->Skin);
    ApplyCryptGuardianVisuals();
    Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/SwordMotion/Original/Walk_F.Walk_F"));
    if (Definition->bShield)
        MountShield(TEXT("t1_round_shield"));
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
    if (!HasAuthority() || Definition->Technique != EMonsterTechnique::RotCloud || DeathCloudClock >= 4.f) return;
    DeathCloudClock += Delta;
    if (DeathCloudClock < DeathCloudNextPulse) return;
    DeathCloudNextPulse += 1.f;
    for (TActorIterator<ADarkSwordCharacter> It(GetWorld()); It; ++It)
    {
        auto* Player = *It;
        if (!IsValid(Player) || Player == this || !Player->Combat || Player->Combat->IsHostileNPC()) continue;
        if (FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(235.)) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RotCloud), false, this);
        Query.AddIgnoredActor(Player);
        if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), Player->GetActorLocation(), ECC_Visibility, Query)) continue;
        FCombatHitSpec Hit;
        Hit.RawDamage = 2.f;
        Hit.Status = ECombatStatus::ScarletRot;
        Hit.StatusBuildup = Definition->StatusBuildup;
        Hit.SourceLocation = GetActorLocation();
        Hit.InstigatorActor = this;
        Player->Combat->ApplyCombatHit(Hit);
    }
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
    if (!HasAuthority() || FallElapsed < .46f || FallElapsed < CorpseRetry) return;
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (!bCorpseSaved) PersistCorpse();
    if (Mode && bCorpseSaved) bFallen = Mode->PlaceCorpse(SpawnId, RolledLoot.GetValue());
    CorpseRetry = FallElapsed + .5f;
}

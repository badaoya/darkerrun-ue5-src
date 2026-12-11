#include "Game/DarkerGameMode.h"
#include "AssetCompilingManager.h"
#include "Components/PointLightComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Engine/PointLight.h"
#include "EngineUtils.h"
#include "Extraction/DarkerDoorActor.h"
#include "Extraction/ExtractionZoneActor.h"
#include "Extraction/LootContainerActor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Game/DarkerPlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Monsters/MonsterCharacter.h"
#include "Monsters/MonsterDefinition.h"

namespace
{
bool HasAnyLegacyQAFlag()
{
#if !UE_BUILD_SHIPPING
    const TCHAR* Cmd = FCommandLine::Get();
    return FParse::Param(Cmd, TEXT("DarkerM1QA"))
        || FParse::Param(Cmd, TEXT("DarkerM2QA"))
        || FParse::Param(Cmd, TEXT("DarkerM3QA"))
        || FParse::Param(Cmd, TEXT("DarkerM4QA"))
        || FParse::Param(Cmd, TEXT("DarkerM7QA"))
        || FParse::Param(Cmd, TEXT("DarkerM8QA"));
#else
    return false;
#endif
}

bool GroundProbe(UWorld& World, const FVector& Probe, FVector& OutFloor, float Up = 80.f, float Down = 260.f)
{
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerStage2Ground), false);
    if (!World.LineTraceSingleByChannel(Hit, Probe + FVector(0.f, 0.f, Up), Probe - FVector(0.f, 0.f, Down), ECC_Visibility, Query))
        return false;
    if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.72f)
        return false;
    OutFloor = Hit.ImpactPoint;
    return true;
}

void SpawnAccentLight(UWorld& World, const FVector& At, float Intensity, float Radius, FLinearColor Color)
{
    if (auto* LightActor = World.SpawnActor<APointLight>(At, FRotator::ZeroRotator))
    {
        auto* Comp = LightActor->PointLightComponent.Get();
        Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetIntensityUnits(ELightUnits::Candelas);
        Comp->SetIntensity(Intensity);
        Comp->SetLightColor(Color);
        Comp->SetAttenuationRadius(Radius);
        Comp->SetSourceRadius(36.f);
        Comp->SetVolumetricScatteringIntensity(0.06f);
        Comp->SetCastShadows(false);
    }
}
}

ADarkerGameMode::ADarkerGameMode()
{
    PlayerControllerClass = ADarkerPlayerController::StaticClass();
}

bool ADarkerGameMode::IsStage2BenchmarkWorld() const
{
    if (!GetWorld() || HasAnyLegacyQAFlag())
        return false;
    const EDarkerMap Map = DarkerMaps::Identify(GetWorld()->GetPackage()->GetName());
    return Map == EDarkerMap::DepthsBelow;
}

void ADarkerGameMode::StartPlay()
{
#if WITH_EDITOR
    if (const auto* Instance = GetGameInstance<UDarkerGameInstance>())
    {
        const auto Map = Instance->GetCurrentMap();
        if (Map == EDarkerMap::Multistory || Map == EDarkerMap::Prison)
        {
            auto& Compiling = FAssetCompilingManager::Get();
            UE_LOG(LogTemp, Display, TEXT("M4 expedition loading %d queued assets"), Compiling.GetNumRemainingAssets());
            Compiling.FinishAllCompilation();
        }
    }
#endif
    Super::StartPlay();
    if (IsStage2BenchmarkWorld())
        EnsureStage2DungeonSegment();
}

void ADarkerGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    const EDarkerMap Map = GetWorld() ? DarkerMaps::Identify(GetWorld()->GetPackage()->GetName()) : EDarkerMap::Unknown;
    if (auto* Fighter = NewPlayer ? Cast<ADarkSwordCharacter>(NewPlayer->GetPawn()) : nullptr)
        Fighter->SetPvPEnabled(Map != EDarkerMap::Hideout);
}

void ADarkerGameMode::RestartPlayer(AController* NewPlayer)
{
    Super::RestartPlayer(NewPlayer);
    const EDarkerMap Map = GetWorld() ? DarkerMaps::Identify(GetWorld()->GetPackage()->GetName()) : EDarkerMap::Unknown;
    if (auto* Fighter = NewPlayer ? Cast<ADarkSwordCharacter>(NewPlayer->GetPawn()) : nullptr)
        Fighter->SetPvPEnabled(Map != EDarkerMap::Hideout);
}

void ADarkerGameMode::Logout(AController* Exiting)
{
    if (auto* ExitingPC = Cast<APlayerController>(Exiting))
    {
        for (TActorIterator<ALootContainerActor> It(GetWorld()); It; ++It)
            if (IsValid(*It))
                It->ServerReleaseLockIfOwner(ExitingPC);
    }
    Super::Logout(Exiting);
}

void ADarkerGameMode::EnsureStage2DungeonSegment()
{
    if (bStage2SegmentReady || !GetWorld() || !HasAuthority())
        return;
    UWorld& World = *GetWorld();
    bStage2SegmentReady = true;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    // 1. Replace the static Gothic double portal doors at (0, 3920, 0) with one replicated interactive door.
    PortalDoor = World.SpawnActor<ADarkerDoorActor>(FVector(0.f, 3920.f, 12.f), FRotator(0.f, 0.f, 0.f), Params);
    if (PortalDoor)
    {
        PortalDoor->ConfigurePortalDoor(TEXT("depths_portal_door"), FText::FromString(TEXT("幽暗地牢石门")),
            FVector(0.f, 3920.f, 0.f), 320.f);
    }

    // 2. Place 1 credible Stage 2 crypt guardian inside the room beyond the portal (-Y side).
    const FName GuardSpawnId(TEXT("guard_shield"));
    const bool bAlreadyDead = GetGameInstance<UDarkerGameInstance>()
        && GetGameInstance<UDarkerGameInstance>()->GetInventory().Corpses.Contains(GuardSpawnId);
    if (!bAlreadyDead)
    {
        FVector GuardFloor(0.f, 3420.f, 8.f);
        GroundProbe(World, FVector(0.f, 3420.f, 80.f), GuardFloor);
        if (auto* Def = UMonsterDefinition::CreateNative(this, TEXT("m_shield_guard")))
        {
            const FVector Standing = GuardFloor + FVector(0.f, 0.f, 96.f);
            if (auto* Mob = World.SpawnActor<AMonsterCharacter>(AMonsterCharacter::StaticClass(), Standing, FRotator(0.f, 90.f, 0.f), Params))
            {
                Mob->Initialize(*Def, GuardSpawnId);
                Monsters.Add(GuardSpawnId, Mob);
            }
        }
    }
    bPlacedMonsters = true;

    // 3. Place 1 Gothic treasure chest on open flagstones inside the crypt nave, clear of both the statue pedestal and combat zone.
    FVector ChestFloor(-165.f, 3210.f, 8.f);
    GroundProbe(World, FVector(-165.f, 3210.f, 80.f), ChestFloor);
    Loot = World.SpawnActor<ALootContainerActor>(ChestFloor, FRotator(0.f, -25.f, 0.f), Params);
    if (Loot)
    {
        Loot->SetContainerId(TEXT("stage2_crypt_chest"));
        Loot->SeedDefaultServerContents();
    }

    // 4. Place extraction circle deeper inside the chamber (never adjacent to spawn).
    FVector ExitFloor(225.f, 3360.f, 8.f);
    GroundProbe(World, FVector(225.f, 3360.f, 80.f), ExitFloor);
    Exit = World.SpawnActor<AExtractionZoneActor>(ExitFloor, FRotator(0.f, 90.f, 0.f), Params);

    // 5. Subtle warm-candle + cool-crypt accents that respect DepthsBelow's dark baked lighting without washing out PBR textures.
    SpawnAccentLight(World, FVector(0.f, 4220.f, 250.f), 20.f, 650.f, FLinearColor(1.f, 0.72f, 0.40f));
    SpawnAccentLight(World, FVector(0.f, 3460.f, 290.f), 14.f, 760.f, FLinearColor(0.68f, 0.78f, 0.96f));
    SpawnAccentLight(World, ChestFloor + FVector(45.f, 45.f, 135.f), 9.f, 360.f, FLinearColor(1.f, 0.70f, 0.36f));

    UE_LOG(LogTemp, Display, TEXT("Stage2 benchmark segment ready: door=%s suppressed=%d guard=%d chest=%s exit=%s"),
        *GetNameSafe(PortalDoor), PortalDoor ? PortalDoor->GetSuppressedStaticDoorCount() : 0,
        Monsters.Contains(GuardSpawnId) ? 1 : 0,
        Loot ? *Loot->GetActorLocation().ToString() : TEXT("none"),
        Exit ? *Exit->GetActorLocation().ToString() : TEXT("none"));
}

void ADarkerGameMode::PrepareExpedition(const APawn& Pawn)
{
    if (IsStage2BenchmarkWorld())
    {
        EnsureStage2DungeonSegment();
        return;
    }
    UWorld* World = GetWorld();
    const auto* Character = Cast<ACharacter>(&Pawn);
    if ((Loot && Exit) || World->GetTimeSeconds() < NextPlacementAttempt
        || !Character || !Character->GetCharacterMovement()->IsMovingOnGround())
        return;
    NextPlacementAttempt = World->GetTimeSeconds() + 1.f;

    const FVector Origin = Pawn.GetActorLocation();
    const FVector Forward = Pawn.GetActorForwardVector().GetSafeNormal2D();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerExpeditionGround), false, &Pawn);
    auto GroundNear = [&](const TArray<FVector>& Offsets, FVector& Point, float Clearance, const AActor* OtherProp)
    {
        for (const auto& Offset : Offsets)
        {
            const FVector Probe = Origin + Offset;
            if (OtherProp && FVector::DistSquared2D(Probe, OtherProp->GetActorLocation()) < FMath::Square(165.))
                continue;
            if (World->LineTraceTestByChannel(Origin, Probe, ECC_Visibility, Query))
                continue;
            FHitResult Floor;
            if (!World->LineTraceSingleByChannel(Floor, Probe + FVector(0,0,35),
                Probe - FVector(0,0,185), ECC_Visibility, Query)
                || Floor.ImpactNormal.Z < .8 || FMath::Abs(Floor.ImpactPoint.Z - (Origin.Z - 90)) > 65)
                continue;
            const FVector Standing = Floor.ImpactPoint + FVector(0,0,92);
            if (World->OverlapBlockingTestByChannel(Standing, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(Clearance, 83.f), Query))
                continue;
            Point = Floor.ImpactPoint;
            return true;
        }
        return false;
    };
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (!Exit)
    {
        FVector Ground;
        if (GroundNear({-Forward * 330, -Forward * 255, Right * 300, -Right * 300,
            Forward * 330, Right * 230, -Right * 230}, Ground, 36.f, Loot))
            Exit = World->SpawnActor<AExtractionZoneActor>(Ground, (-Forward).Rotation(), Params);
    }
    if (!Loot)
    {
        FVector Ground;
        if (GroundNear({Right * 142 - Forward * 25, -Right * 142 - Forward * 25,
            Right * 105 + Forward * 95, -Right * 105 + Forward * 95, Forward * 160, -Forward * 158}, Ground, 32.f, Exit))
            Loot = World->SpawnActor<ALootContainerActor>(Ground, FRotator(0, (Origin - Ground).Rotation().Yaw, 0), Params);
    }
    if (Loot && Exit)
    {
        UE_LOG(LogTemp, Display, TEXT("M2 expedition props chest=%s exit=%s"),
            *Loot->GetActorLocation().ToString(), *Exit->GetActorLocation().ToString());
    }
    else if (!bReportedPlacementDelay)
    {
        bReportedPlacementDelay = true;
        UE_LOG(LogTemp, Warning, TEXT("M2 expedition ground search will retry chest=%d exit=%d near %s"),
            Loot != nullptr, Exit != nullptr, *Origin.ToString());
    }
}

void ADarkerGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    const EDarkerMap Map = DarkerMaps::Identify(GetWorld()->GetPackage()->GetName());
    bDungeon = Map == EDarkerMap::DepthsBelow;
    if (auto* Instance = GetGameInstance<UDarkerGameInstance>())
        Instance->EnterMap(Map);

    // VillagePlayer applies the renderer policy before actors are initialized.
    const auto& Console = IConsoleManager::Get();
    UE_LOG(LogTemp, Display, TEXT("M1 mode %s GI=%d Reflections=%d"), *GetWorld()->GetPackage()->GetName(),
        Console.FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"))->GetInt(),
        Console.FindConsoleVariable(TEXT("r.ReflectionMethod"))->GetInt());
}

AActor* ADarkerGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    if (IsStage2BenchmarkWorld() && GetWorld())
    {
        static const float StartOffsetsX[] = {0.f, -110.f, 110.f, -200.f};
        const float OffsetX = StartOffsetsX[Stage2StartIndex++ % UE_ARRAY_COUNT(StartOffsetsX)];
        FVector Floor(OffsetX, 4420.f, 12.f);
        GroundProbe(*GetWorld(), FVector(OffsetX, 4420.f, 140.f), Floor);
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Spawn = Floor + FVector(0.f, 0.f, 98.f);
        UE_LOG(LogTemp, Display, TEXT("Stage2 DepthsBelow entrance PlayerStart %s"), *Spawn.ToString());
        return GetWorld()->SpawnActor<APlayerStart>(Spawn, FRotator(0.f, -90.f, 0.f), Params);
    }
    const auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance || Instance->GetCurrentMap() != EDarkerMap::Prison)
        return Super::ChoosePlayerStart_Implementation(Player);

    UWorld* World = GetWorld();
    for (const FVector& Probe : {FVector(6175, 26040, 420), FVector(6050, 25800, 420),
         FVector(6100, 26200, 420), FVector(5750, 25800, 420)})
    {
        FHitResult Floor;
        if (!World->LineTraceSingleByChannel(Floor, Probe, Probe - FVector(0, 0, 440), ECC_Visibility)
            || Floor.ImpactNormal.Z < .85 || !Floor.GetActor()
            || !Floor.GetActor()->GetName().StartsWith(TEXT("Landscape"))) continue;
        const FVector Spawn = Floor.ImpactPoint + FVector(0, 0, 96);
        if (World->OverlapBlockingTestByChannel(Spawn, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(40, 93)))
            continue;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        UE_LOG(LogTemp, Display, TEXT("M4 Prison PlayerStart %s floor=%s"), *Spawn.ToString(), *GetNameSafe(Floor.GetActor()));
        return World->SpawnActor<APlayerStart>(Spawn, FRotator(0, -90, 0), Params);
    }
    UE_LOG(LogTemp, Error, TEXT("M4 no clear Prison player start"));
    return Super::ChoosePlayerStart_Implementation(Player);
}

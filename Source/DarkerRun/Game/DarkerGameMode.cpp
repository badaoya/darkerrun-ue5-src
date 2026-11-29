#include "Game/DarkerGameMode.h"
#include "Core/DarkerGameInstance.h"
#include "Extraction/ExtractionZoneActor.h"
#include "Extraction/LootContainerActor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Game/DarkerPlayerController.h"
#include "HAL/IConsoleManager.h"

ADarkerGameMode::ADarkerGameMode()
{
    PlayerControllerClass = ADarkerPlayerController::StaticClass();
}

void ADarkerGameMode::PrepareExpedition(const APawn& Pawn)
{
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

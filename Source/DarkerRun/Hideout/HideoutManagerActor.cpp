#include "Hideout/HideoutManagerActor.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Hideout/HideoutFortificationSlot.h"
#include "Hideout/HideoutSubsystem.h"

AHideoutManagerActor::AHideoutManagerActor()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RoomOrigin")));
}

void AHideoutManagerActor::BeginPlay()
{
    Super::BeginPlay();
    GetWorld()->GetSubsystem<UHideoutSubsystem>()->RegisterRoom(*this);
    const auto* Instance = GetGameInstance<UDarkerGameInstance>();
    ApplyHideoutTier(Instance ? Instance->GetHideoutTier() : 1);
    EnsureStage2CampScenery();
    if (HasAuthority())
        EnsureFortificationSlots();
}

void AHideoutManagerActor::EnsureStage2CampScenery()
{
    UWorld* World = GetWorld();
    if (!World) return;
    static const FName ExteriorTag(TEXT("DarkerRun.Stage2.HideoutExterior"));
    for (TActorIterator<AActor> It(World); It; ++It)
        if (It->Tags.Contains(ExteriorTag))
            return;

    // Frame a real moonlit medieval courtyard wall safely outside Y=-740 (zero clipping into the Y=-400 window)
    // bathed in balanced silver-blue moonlight calibrated for EV100=5.6.
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (auto* CourtyardWallMesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/Medieval/Meshes/Modular/Wall/SM_Kit_Wall_A_4x4.SM_Kit_Wall_A_4x4")))
    {
        for (float WX : {0.f, 390.f})
        {
            if (auto* OuterWall = World->SpawnActor<AStaticMeshActor>(FVector(WX, -745.f, 0.f), FRotator(0.f, 0.f, 0.f), Params))
            {
                OuterWall->Tags.Add(ExteriorTag);
                OuterWall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
                OuterWall->GetStaticMeshComponent()->SetStaticMesh(CourtyardWallMesh);
                OuterWall->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
        }
    }
    if (auto* FenceMesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/DepthsBelow/Geometry/Props/Fence/SM_Fence01.SM_Fence01")))
    {
        if (auto* OuterGate = World->SpawnActor<AStaticMeshActor>(FVector(195.f, -640.f, -15.f), FRotator(0.f, 0.f, 0.f), Params))
        {
            OuterGate->Tags.Add(ExteriorTag);
            OuterGate->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
            OuterGate->GetStaticMeshComponent()->SetStaticMesh(FenceMesh);
            OuterGate->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            OuterGate->SetActorScale3D(FVector(0.75f));
        }
    }
    if (auto* MoonFill = World->SpawnActor<APointLight>(FVector(200.f, -620.f, 255.f), FRotator::ZeroRotator, Params))
    {
        MoonFill->Tags.Add(ExteriorTag);
        auto* Light = MoonFill->PointLightComponent.Get();
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(6800.f);
        Light->SetLightColor(FLinearColor(0.46f, 0.64f, 0.96f));
        Light->SetAttenuationRadius(720.f);
        Light->SetSourceRadius(55.f);
        Light->SetCastShadows(false);
    }
    if (auto* DefenseLantern = World->SpawnActor<APointLight>(FVector(-260.f, 0.f, 235.f), FRotator::ZeroRotator, Params))
    {
        DefenseLantern->Tags.Add(ExteriorTag);
        auto* Light = DefenseLantern->PointLightComponent.Get();
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(850.f);
        Light->SetLightColor(FLinearColor(1.f, 0.78f, 0.50f));
        Light->SetAttenuationRadius(540.f);
        Light->SetSourceRadius(24.f);
        Light->SetCastShadows(false);
    }
}

void AHideoutManagerActor::EnsureFortificationSlots()
{
    UWorld* World = GetWorld();
    if (!World || !HasAuthority()) return;
    TSet<FName> Existing;
    for (TActorIterator<AHideoutFortificationSlot> It(World); It; ++It)
        if (IsValid(*It))
            Existing.Add(It->GetSlotId());

    struct FSlotSpec
    {
        const TCHAR* Id;
        const TCHAR* Name;
        EHideoutFortificationKind Kind;
        FVector Location;
        FRotator Rotation;
    };
    const FSlotSpec Specs[] = {
        {TEXT("fort_gate"), TEXT("入口石门位"), EHideoutFortificationKind::Gate, FVector(-376.f, 0.f, 0.f), FRotator(0.f, 0.f, 0.f)},
        {TEXT("fort_wall_left"), TEXT("西侧护墙位"), EHideoutFortificationKind::Wall, FVector(-145.f, -372.f, 0.f), FRotator(0.f, 90.f, 0.f)},
        {TEXT("fort_barricade_right"), TEXT("东侧拒马位"), EHideoutFortificationKind::Barricade, FVector(-145.f, 372.f, 0.f), FRotator(0.f, -90.f, 0.f)},
    };
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (const auto& Spec : Specs)
    {
        const FName SlotId(Spec.Id);
        if (Existing.Contains(SlotId)) continue;
        if (auto* Slot = World->SpawnActor<AHideoutFortificationSlot>(Spec.Location, Spec.Rotation, Params))
            Slot->InitializeSlot(SlotId, FText::FromString(Spec.Name), Spec.Kind);
    }
}

AHideoutFortificationSlot* AHideoutManagerActor::FindFortificationSlot(const APawn& Pawn) const
{
    AHideoutFortificationSlot* Best = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();
    for (TActorIterator<AHideoutFortificationSlot> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || !It->CanInteract(Pawn)) continue;
        const double DistSq = FVector::DistSquared2D(It->GetActorLocation(), Pawn.GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            Best = *It;
        }
    }
    return Best;
}

void AHideoutManagerActor::ApplyHideoutTier(int32 Tier)
{
    Tier = FMath::Clamp(Tier, 1, 3);
    auto Show = [](const TArray<TObjectPtr<AActor>>& Actors, bool bVisible)
    {
        for (AActor* Actor : Actors)
        {
            if (!IsValid(Actor))
                continue;
            Actor->SetActorHiddenInGame(!bVisible);
            Actor->SetActorEnableCollision(bVisible);
            if (auto* Light = Actor->FindComponentByClass<ULightComponent>())
                Light->SetVisibility(bVisible);
        }
    };
    Show(TierOneOnly, Tier == 1);
    Show(TierTwoPlus, Tier >= 2);
    Show(TierThree, Tier == 3);
    UE_LOG(LogTemp, Display, TEXT("M1 hideout tier %d: tier1=%d tier2=%d tier3=%d"), Tier,
        Tier == 1 ? TierOneOnly.Num() : 0, Tier >= 2 ? TierTwoPlus.Num() : 0, Tier == 3 ? TierThree.Num() : 0);
}

EHideoutStation AHideoutManagerActor::FindStation(const APawn& Pawn) const
{
    EHideoutStation Station = EHideoutStation::None;
    double Best = FMath::Square(InteractionRadius);
    auto Check = [&](EHideoutStation Candidate, const FVector& Anchor)
    {
        const FVector Offset = GetActorTransform().TransformPosition(Anchor) - Pawn.GetActorLocation();
        const double Distance = Offset.SizeSquared2D();
        if (Distance < Best && FMath::Abs(Offset.Z) < 200.f)
        {
            Best = Distance;
            Station = Candidate;
        }
    };
    Check(EHideoutStation::Stash, StashAnchor);
    Check(EHideoutStation::Forge, ForgeAnchor);
    Check(EHideoutStation::ExpeditionBoard, BoardAnchor);
    return Station;
}

#include "Hideout/HideoutManagerActor.h"
#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Core/DarkerGameInstance.h"
#include "GameFramework/Pawn.h"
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

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HideoutManagerActor.generated.h"

enum class EHideoutStation : uint8 { None, Stash, Forge, ExpeditionBoard };

class AHideoutFortificationSlot;

UCLASS()
class DARKERRUN_API AHideoutManagerActor : public AActor
{
    GENERATED_BODY()
public:
    AHideoutManagerActor();
    void ApplyHideoutTier(int32 Tier);
    EHideoutStation FindStation(const APawn& Pawn) const;
    AHideoutFortificationSlot* FindFortificationSlot(const APawn& Pawn) const;

protected:
    void BeginPlay() override;

private:
    void EnsureStage2CampScenery();
    void EnsureFortificationSlots();
    UPROPERTY(EditInstanceOnly, Category="Hideout") TArray<TObjectPtr<AActor>> TierOneOnly;
    UPROPERTY(EditInstanceOnly, Category="Hideout") TArray<TObjectPtr<AActor>> TierTwoPlus;
    UPROPERTY(EditInstanceOnly, Category="Hideout") TArray<TObjectPtr<AActor>> TierThree;
    UPROPERTY(EditInstanceOnly, Category="Hideout") FVector StashAnchor = FVector(175, -235, 0);
    UPROPERTY(EditInstanceOnly, Category="Hideout") FVector ForgeAnchor = FVector(235, 0, 0);
    UPROPERTY(EditInstanceOnly, Category="Hideout") FVector BoardAnchor = FVector(175, 235, 0);
    UPROPERTY(EditInstanceOnly, Category="Hideout") float InteractionRadius = 205.f;
};

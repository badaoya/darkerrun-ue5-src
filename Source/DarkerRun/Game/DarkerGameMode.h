#pragma once

#include "VillagePlayer.h"
#include "Items/DarkerInventoryContainer.h"
#include "DarkerGameMode.generated.h"

UCLASS()
class DARKERRUN_API ADarkerGameMode : public AVillageGameMode
{
    GENERATED_BODY()
public:
    ADarkerGameMode();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void StartPlay() override;
    AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    void PrepareExpedition(const APawn& Pawn);
    void PrepareMonsters(const APawn& Pawn);
    bool PlaceCorpse(FName SpawnId, const FDarkerCorpseLoot& LootData);
    class ALootContainerActor* FindLoot(const APawn& Pawn) const;
    class AMonsterCharacter* FindEnemy(const APawn& Pawn) const;
    class AMonsterCharacter* FindEngagedBoss(const APawn& Pawn) const;
    class AMonsterCharacter* GetMonster(FName Id) const { return Monsters.FindRef(Id); }
    bool HasCorpseBox(FName Id) const { return CorpseActors.Contains(Id); }
    class ALootContainerActor* GetLoot() const { return Loot; }
    class AExtractionZoneActor* GetExit() const { return Exit; }

protected:
    bool UsesLegacyTavern() const override { return false; }

private:
    UPROPERTY() TObjectPtr<class ALootContainerActor> Loot;
    UPROPERTY() TObjectPtr<class AExtractionZoneActor> Exit;
    UPROPERTY() TMap<FName, TObjectPtr<class AMonsterCharacter>> Monsters;
    UPROPERTY() TMap<FName, TObjectPtr<class ALootContainerActor>> CorpseActors;
    bool bPlacedMonsters = false;
    bool bSetEncounterAnchor = false;
    FVector EncounterAnchor = FVector::ZeroVector;
    FVector EncounterForward = FVector::ForwardVector;
    float NextCorpseRetry = 0.f;
    float NextPlacementAttempt = 0.f;
    bool bReportedPlacementDelay = false;
};

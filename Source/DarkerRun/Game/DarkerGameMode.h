#pragma once

#include "VillagePlayer.h"
#include "DarkerGameMode.generated.h"

UCLASS()
class DARKERRUN_API ADarkerGameMode : public AVillageGameMode
{
    GENERATED_BODY()
public:
    ADarkerGameMode();
    void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    void PrepareExpedition(const APawn& Pawn);
    class ALootContainerActor* GetLoot() const { return Loot; }
    class AExtractionZoneActor* GetExit() const { return Exit; }

protected:
    bool UsesLegacyTavern() const override { return false; }

private:
    UPROPERTY() TObjectPtr<class ALootContainerActor> Loot;
    UPROPERTY() TObjectPtr<class AExtractionZoneActor> Exit;
    float NextPlacementAttempt = 0.f;
    bool bReportedPlacementDelay = false;
};

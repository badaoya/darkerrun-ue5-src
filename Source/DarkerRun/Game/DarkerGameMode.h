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

protected:
    bool UsesLegacyTavern() const override { return false; }
};

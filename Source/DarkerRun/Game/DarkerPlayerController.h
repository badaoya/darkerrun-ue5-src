#pragma once

#include "Core/DarkerGameInstance.h"
#include "VillagePlayer.h"
#include "DarkerPlayerController.generated.h"

class UDarkerBattleHUDWidget;
class UUserWidget;
enum class EHideoutStation : uint8;

UCLASS()
class DARKERRUN_API ADarkerPlayerController : public AVillagePlayerController
{
    GENERATED_BODY()
public:
    void BeginPlay() override;
    void PlayerTick(float DeltaSeconds) override;
    void ClosePanel();
    void Depart(EDarkerMap Map);
    void PreviewTier(int32 Tier);
    FString GetInteractionPrompt() const;
    float GetStaminaFraction() const { return Stamina; }

protected:
    void UseDeparture() override;
    void QuitPractice() override;

private:
    void OpenPanel(UUserWidget* Widget);
    void Travel(EDarkerMap Map);
    EDarkerReturn GetDuelResult() const;
    EHideoutStation FindStation() const;

    UPROPERTY() TObjectPtr<UDarkerBattleHUDWidget> BattleHUD;
    UPROPERTY() TObjectPtr<UUserWidget> Panel;
    float Stamina = 1.f;
    bool bChangingMap = false;

#if !UE_BUILD_SHIPPING
    void TickM1QA(float DeltaSeconds);
    float QAElapsed = 0.f;
    int32 QAStep = 0;
#endif
};

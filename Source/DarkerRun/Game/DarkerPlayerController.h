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
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void SetupInputComponent() override;
    void PlayerTick(float DeltaSeconds) override;
    void ClosePanel();
    void Depart(EDarkerMap Map);
    void PreviewTier(int32 Tier);
    FString GetInteractionPrompt() const;
    float GetStaminaFraction() const { return Stamina; }
    float GetExtractionProgress() const { return ExtractionElapsed / 3.f; }
    int32 GetPlayerHealth() const;
    bool UseBandage(EDarkerContainer From, FGuid Id, FString& Error);
    bool AcknowledgeSummary(FString& Error);
    bool UpgradeHideout(FString& Error);

protected:
    void UseDeparture() override;
    void QuitPractice() override;

private:
    void OpenPanel(UUserWidget* Widget);
    void Travel(EDarkerMap Map);
    void OpenInventory(bool bExternal, EDarkerContainer External);
    void ToggleInventory();
    void UseShortcutBandage();
    void UpdateRun(float DeltaSeconds);
    void UpdateRunAfterActors(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    void ShowStatus(const FString& Message);
    EDarkerReturn GetDuelResult() const;
    EHideoutStation FindStation() const;

    UPROPERTY() TObjectPtr<UDarkerBattleHUDWidget> BattleHUD;
    UPROPERTY() TObjectPtr<UUserWidget> Panel;
    float Stamina = 1.f;
    float ExtractionElapsed = 0.f;
    float RetryDelay = 0.f;
    float StatusSeconds = 0.f;
    FString Status;
    bool bChangingMap = false;
    bool bInitializedDuelHealth = false;
    FDelegateHandle RunTickHandle;

#if !UE_BUILD_SHIPPING
    void TickM1QA(float DeltaSeconds);
    void TickM2QA(float DeltaSeconds);
    float QAElapsed = 0.f;
    int32 QAStep = 0;
#endif
};

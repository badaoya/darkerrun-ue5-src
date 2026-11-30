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
    void OpenBestiary(EDarkerMap Map);
    void Depart(EDarkerMap Map);
    void PreviewTier(int32 Tier);
    FString GetInteractionPrompt() const;
    const UCombatAttributeComponent* GetCombatAttributes() const;
    float GetExtractionProgress() const { return ExtractionElapsed / 3.f; }
    const FDarkerGridEntry* GetQuickHeal(EDarkerContainer& From) const;
    int32 GetPlayerHealth() const;
    bool UseBandage(EDarkerContainer From, FGuid Id, FString& Error);
    bool UseConsumable(EDarkerContainer From, FGuid Id, FString& Error);
    bool AcknowledgeSummary(FString& Error);
    bool UpgradeHideout(FString& Error);

protected:
    bool UsesModernCombat() const override;
    bool CanStartCombatInput() const override { return !Panel && !bChangingMap; }
    void UseDeparture() override;
    void QuitPractice() override;

private:
    void OpenPanel(UUserWidget* Widget);
    void Travel(EDarkerMap Map);
    void OpenInventory(bool bExternal, EDarkerContainer External);
    void ToggleInventory();
    void ToggleBestiary();
    void UseShortcutBandage();
    void RefreshCombatEquipment();
    void UpdateRun(float DeltaSeconds);
    void UpdateRunAfterActors(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    void ShowStatus(const FString& Message);
    EDarkerReturn GetDuelResult() const;
    EHideoutStation FindStation() const;

    UPROPERTY() TObjectPtr<UDarkerBattleHUDWidget> BattleHUD;
    UPROPERTY() TObjectPtr<UUserWidget> Panel;
    float ExtractionElapsed = 0.f;
    float RetryDelay = 0.f;
    float StatusSeconds = 0.f;
    FString Status;
    bool bChangingMap = false;
    bool bInitializedDuelHealth = false;
    FDelegateHandle RunTickHandle;
    TWeakObjectPtr<ADarkSwordCharacter> CombatLoadoutPawn;
    int64 EquipmentRevision = INDEX_NONE;
    float LastCarriedWeight = -1.f;

#if !UE_BUILD_SHIPPING
    void TickM1QA(float DeltaSeconds);
    void TickM2QA(float DeltaSeconds);
    void TickM3QA(float DeltaSeconds);
    void TickM4QA(float DeltaSeconds);
    void TickM7QA(float DeltaSeconds);
    void TickM8QA(float DeltaSeconds);
    FString M8Output;
    double M8StepStarted = 0.;
    double M8LastFrame = 0.;
    int32 M8VideoFrame = 0;
    bool bM8Combat = false;
    bool bM8BossWasHit = false;
    bool bM8PlayerWasHit = false;
    float M8BossStartHP = 0.f;
    FGuid M8WeaponId;
    FString M7Output, M7Scenario;
    double M7Warmup = 0.;
    float M7PhaseTellTime = 0.f;
    int32 M7Frame = 0, M7VideoFrame = 0;
    bool bM7Resume = false;
    bool bM7PlayerHit = false, bM7BossHit = false, bM7PhaseTell = false;
    FString M4Output, M4Phase;
    int32 M4Frame = 0, M4VideoFrame = 0;
    float M4StepSeconds = 0.f;
    double M4RenderWarmupStart = 0.;
    bool bM4BossCapture = false;
    TWeakObjectPtr<AActor> M6GuardSample;
    FString M3Output;
    FString M3Phase;
    int32 M3Frame = 0;
    int32 M3VideoFrame = 0;
    float M3ActionTime = 0.f;
    float M3LastHP = 0.f;
    bool bM3CapturedHit = false, bM3SawBreak = false;
    FGuid M3Picked;
    float QAElapsed = 0.f;
    int32 QAStep = 0;
#endif
};

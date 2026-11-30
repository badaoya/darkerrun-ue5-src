#pragma once

#include "Blueprint/UserWidget.h"
#include "DarkerBattleHUDWidget.generated.h"

class ADarkerPlayerController;
class UBorder;
class UHorizontalBox;
class UOverlay;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

struct FDarkerHUDTrail
{
    float Target = -1.f;
    float Start = 0.f;
    double ChangedAt = 0.;
    float Update(float Value, double Time);
};

UCLASS()
class UDarkerBattleHUDWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Refresh(const ADarkerPlayerController& Controller);

protected:
    void NativeOnInitialized() override;

private:
    void RefreshEquipment(const ADarkerPlayerController& Controller);
    UPROPERTY() TObjectPtr<UProgressBar> Vitality;
    UPROPERTY() TObjectPtr<UProgressBar> VitalityTrail;
    UPROPERTY() TObjectPtr<UProgressBar> EnemyVitality;
    UPROPERTY() TObjectPtr<UProgressBar> EnemyTrail;
    UPROPERTY() TObjectPtr<UTextBlock> EnemyName;
    UPROPERTY() TObjectPtr<UTextBlock> EnemyNumber;
    UPROPERTY() TObjectPtr<UTextBlock> VitalityText;
    UPROPERTY() TObjectPtr<UTextBlock> TierText;
    UPROPERTY() TObjectPtr<UVerticalBox> EnemyPanel;
    UPROPERTY() TObjectPtr<UHorizontalBox> Talismans;
    UPROPERTY() TObjectPtr<UOverlay> CrossSlots[3];
    UPROPERTY() TObjectPtr<UBorder> CooldownShade;
    UPROPERTY() TObjectPtr<UTextBlock> CooldownCount;
    UPROPERTY() TObjectPtr<UTextBlock> WeaponTitle;
    UPROPERTY() TObjectPtr<UTextBlock> SkillText;
    UPROPERTY() TObjectPtr<UTextBlock> HealText;
    UPROPERTY() TObjectPtr<UVerticalBox> StatusRows[3];
    UPROPERTY() TObjectPtr<UProgressBar> StatusMeters[3];
    UPROPERTY() TObjectPtr<UTextBlock> StatusLabels[3];
    UPROPERTY() TObjectPtr<UBorder> EventPanel;
    UPROPERTY() TObjectPtr<UTextBlock> EventText;
    UPROPERTY() TObjectPtr<UBorder> PromptPanel;
    UPROPERTY() TObjectPtr<UVerticalBox> ExitPanel;
    UPROPERTY() TObjectPtr<UProgressBar> ExitProgress;
    UPROPERTY() TObjectPtr<UTextBlock> ExitText;
    UPROPERTY() TObjectPtr<UTextBlock> PromptText;
    FDarkerHUDTrail PlayerDamage;
    FDarkerHUDTrail EnemyDamage;
    TWeakObjectPtr<const AActor> LastEnemy;
    FString SlotKeys[3];
    FName LastTalismans[2];
    FString LastEvent;
    FString LastPrompt;
};

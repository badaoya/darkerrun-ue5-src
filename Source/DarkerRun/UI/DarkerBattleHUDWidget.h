#pragma once

#include "Blueprint/UserWidget.h"
#include "DarkerBattleHUDWidget.generated.h"

class ADarkerPlayerController;
class UBorder;
class UProgressBar;
class USizeBox;
class UTextBlock;
class UWidget;

UCLASS()
class UDarkerBattleHUDWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Refresh(const ADarkerPlayerController& Controller);

protected:
    void NativeOnInitialized() override;

private:
    UPROPERTY() TObjectPtr<UProgressBar> Vitality;
    UPROPERTY() TObjectPtr<UProgressBar> Exertion;
    UPROPERTY() TObjectPtr<UProgressBar> EnemyVitality;
    UPROPERTY() TObjectPtr<USizeBox> EnemyBarSize;
    UPROPERTY() TObjectPtr<UTextBlock> EnemyName;
    UPROPERTY() TObjectPtr<UTextBlock> EnemySubtitle;
    UPROPERTY() TObjectPtr<UTextBlock> VitalityText;
    UPROPERTY() TObjectPtr<UTextBlock> StaminaText;
    UPROPERTY() TObjectPtr<UTextBlock> TierText;
    UPROPERTY() TObjectPtr<UWidget> EnemyPanel;
    UPROPERTY() TObjectPtr<UBorder> EventPanel;
    UPROPERTY() TObjectPtr<UTextBlock> EventText;
    UPROPERTY() TObjectPtr<UBorder> PromptPanel;
    UPROPERTY() TObjectPtr<UBorder> ExitPanel;
    UPROPERTY() TObjectPtr<UProgressBar> ExitProgress;
    UPROPERTY() TObjectPtr<UTextBlock> ExitText;
    UPROPERTY() TObjectPtr<UTextBlock> PromptText;
    int32 LastHealth = INDEX_NONE;
    int32 LastMaxHealth = INDEX_NONE;
    int32 LastStamina = INDEX_NONE;
    int32 LastTier = INDEX_NONE;
    FString LastEvent;
    FString LastPrompt;
};

#pragma once

#include "UI/DarkerModalWidget.h"
#include "DarkerStationPanelWidget.generated.h"

enum class EHideoutStation : uint8;
class UTextBlock;
class UButton;

UCLASS()
class UDarkerStationPanelWidget : public UDarkerModalWidget
{
    GENERATED_BODY()
public:
    void SetStation(EHideoutStation Station);

protected:
    void NativeOnInitialized() override;

private:
    void UpdateTier();
    UFUNCTION() void PreviewOne();
    UFUNCTION() void PreviewTwo();
    UFUNCTION() void PreviewThree();
    UFUNCTION() void RealUpgrade();
    UFUNCTION() void ClaimStarter();

    UPROPERTY() TObjectPtr<UTextBlock> Title;
    UPROPERTY() TObjectPtr<UTextBlock> TierLabel;
    UPROPERTY() TObjectPtr<UTextBlock> Details;
    UPROPERTY() TObjectPtr<UTextBlock> UpgradeLabel;
    UPROPERTY() TObjectPtr<UTextBlock> Status;
    UPROPERTY() TObjectPtr<UButton> UpgradeButton;
    UPROPERTY() TObjectPtr<UButton> StarterButton;
    UPROPERTY() TObjectPtr<class UWidget> RealActions;
};

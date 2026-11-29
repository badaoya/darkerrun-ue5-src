#pragma once

#include "UI/DarkerModalWidget.h"
#include "DarkerStationPanelWidget.generated.h"

enum class EHideoutStation : uint8;
class UTextBlock;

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

    UPROPERTY() TObjectPtr<UTextBlock> Title;
    UPROPERTY() TObjectPtr<UTextBlock> TierLabel;
    UPROPERTY() TObjectPtr<UTextBlock> Details;
};

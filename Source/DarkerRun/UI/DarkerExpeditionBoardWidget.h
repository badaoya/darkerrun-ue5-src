#pragma once

#include "Core/DarkerGameInstance.h"
#include "UI/DarkerModalWidget.h"
#include "DarkerExpeditionBoardWidget.generated.h"

class UButton;

UCLASS()
class UDarkerExpeditionBoardWidget : public UDarkerModalWidget
{
    GENERATED_BODY()

protected:
    void NativeOnInitialized() override;

private:
    void Select(EDarkerMap Map);
    UFUNCTION() void SelectDepths();
    UFUNCTION() void SelectVillage();
    UFUNCTION() void SelectMultistory();
    UFUNCTION() void SelectPrison();
    UFUNCTION() void Depart();
    UFUNCTION() void OpenBestiary();

    UPROPERTY() TObjectPtr<UButton> DepthsCard;
    UPROPERTY() TObjectPtr<UButton> VillageCard;
    UPROPERTY() TObjectPtr<UButton> MultistoryCard;
    UPROPERTY() TObjectPtr<UButton> PrisonCard;
    UPROPERTY() TObjectPtr<UButton> DepartButton;
    EDarkerMap Selection = EDarkerMap::Unknown;
};

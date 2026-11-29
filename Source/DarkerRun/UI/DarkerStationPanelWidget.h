#pragma once

#include "Components/Button.h"
#include "UI/DarkerModalWidget.h"
#include "DarkerStationPanelWidget.generated.h"

enum class EHideoutStation : uint8;
class UBorder;
class UTextBlock;
class UVerticalBox;

UCLASS()
class UDarkerForgeButton : public UButton
{
    GENERATED_BODY()
public:
    void BindRecipe(FSimpleDelegate Action);

private:
    UFUNCTION() void Forge();
    FSimpleDelegate RecipeAction;
};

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
    void BuildRecipes(UVerticalBox& Rows);
    void ForgeItem(FName Product);
    UFUNCTION() void ShowUpgrade();
    UFUNCTION() void ShowForge();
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
    UPROPERTY() TObjectPtr<class UWidget> UpgradePage;
    UPROPERTY() TObjectPtr<class UWidget> ForgePage;
    UPROPERTY() TObjectPtr<class UWidget> PageTabs;
    UPROPERTY() TObjectPtr<UButton> UpgradeTab;
    UPROPERTY() TObjectPtr<UButton> ForgeTab;
    UPROPERTY() TObjectPtr<UTextBlock> OreCountText;
    UPROPERTY() TObjectPtr<UTextBlock> GoldCountText;
    UPROPERTY() TObjectPtr<UTextBlock> HearthCountText;
    UPROPERTY() TObjectPtr<UTextBlock> WardCountText;
    UPROPERTY() TObjectPtr<UTextBlock> ForgeStatus;
    UPROPERTY() TArray<TObjectPtr<UBorder>> TierStepCards;
    UPROPERTY() TArray<TObjectPtr<UButton>> RecipeButtons;
    UPROPERTY() TArray<TObjectPtr<UTextBlock>> RecipeAvailability;
};

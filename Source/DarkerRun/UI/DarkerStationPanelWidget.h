#pragma once

#include "Components/Button.h"
#include "UI/DarkerModalWidget.h"
#include "DarkerStationPanelWidget.generated.h"

enum class EHideoutStation : uint8;
enum class EDarkerInfusion : uint8;
enum class EDarkerForgePage : uint8 { Hideout, Craft, Upgrade, Remembrance };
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
    void ShowPage(EDarkerForgePage Page);
    void BuildWeaponPage(UVerticalBox& Rows);
    void UpdateWeaponPage();
    void ApplyInfusion(EDarkerInfusion Infusion);
    void ShowWeaponFeedback(bool bSuccess, const FString& Message);
    UFUNCTION() void ShowWeaponUpgrade();
    UFUNCTION() void ShowRemembrance();
    UFUNCTION() void CommitWeaponUpgrade();
    UFUNCTION() void SacrificeWhetblade();
    UFUNCTION() void SacrificeRemembrance();
    UFUNCTION() void RecastBossWeapon();
    void BuildRecipes(UVerticalBox& Rows, UVerticalBox& Stock);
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
    UPROPERTY() TObjectPtr<UButton> WeaponTab;
    UPROPERTY() TObjectPtr<UButton> RemembranceTab;
    UPROPERTY() TObjectPtr<UVerticalBox> WeaponPage;
    UPROPERTY() TObjectPtr<UVerticalBox> WeaponList;
    UPROPERTY() TObjectPtr<UVerticalBox> WeaponPreview;
    UPROPERTY() TObjectPtr<UVerticalBox> WeaponCosts;
    UPROPERTY() TObjectPtr<UTextBlock> WeaponFeedback;
    UPROPERTY() TObjectPtr<UButton> WeaponCommit;
    UPROPERTY() TObjectPtr<UButton> WhetbladeCommit;
    UPROPERTY() TObjectPtr<UButton> RemembranceCommit;
    UPROPERTY() TObjectPtr<UButton> RecastCommit;
    UPROPERTY() TObjectPtr<UTextBlock> StoneCounts[3];
    UPROPERTY() TObjectPtr<UVerticalBox> StockStrip;
    EDarkerForgePage ActivePage = EDarkerForgePage::Hideout;
    FGuid SelectedWeapon;
    FGuid SelectedSacrifice;
    FName SelectedBlueprint;
    UPROPERTY() TObjectPtr<UTextBlock> OreCountText;
    UPROPERTY() TObjectPtr<UTextBlock> GoldCountText;
    UPROPERTY() TObjectPtr<UTextBlock> HearthCountText;
    UPROPERTY() TObjectPtr<UTextBlock> WardCountText;
    UPROPERTY() TObjectPtr<UTextBlock> ForgeStatus;
    UPROPERTY() TArray<TObjectPtr<UBorder>> TierStepCards;
    UPROPERTY() TArray<TObjectPtr<UButton>> RecipeButtons;
    UPROPERTY() TArray<TObjectPtr<UTextBlock>> RecipeAvailability;
};

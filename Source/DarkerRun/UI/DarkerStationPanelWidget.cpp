#include "UI/DarkerStationPanelWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/DarkerSaveGame.h"
#include "Game/DarkerPlayerController.h"
#include "Hideout/HideoutManagerActor.h"

void UDarkerStationPanelWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Rows = MakePanel(530);
    Title = DarkerUI::Text(*WidgetTree, TEXT(""), 29, DarkerUI::Gold);
    Rows->AddChildToVerticalBox(Title)->SetPadding(FMargin(0, 0, 0, 14));

    auto* Sheet = DarkerUI::Frame(*WidgetTree, FMargin(16, 12), FLinearColor(.12f, .088f, .053f));
    auto* Info = WidgetTree->ConstructWidget<UVerticalBox>();
    Sheet->AddChild(Info);
    Rows->AddChild(Sheet);
    TierLabel = DarkerUI::Text(*WidgetTree, TEXT(""), 22);
    Info->AddChild(TierLabel);
    Details = DarkerUI::Text(*WidgetTree, TEXT(""), 16, DarkerUI::Ink);
    Info->AddChildToVerticalBox(Details)->SetPadding(FMargin(0, 9, 0, 0));

    auto* Actions = WidgetTree->ConstructWidget<UVerticalBox>();
    RealActions = Actions;
    Rows->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0,13,0,0));
    UpgradeLabel = DarkerUI::Text(*WidgetTree, TEXT(""), 16);
    Actions->AddChild(UpgradeLabel);
    auto* ActionButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
    Actions->AddChildToVerticalBox(ActionButtons)->SetPadding(FMargin(0,8,0,0));
    UpgradeButton = DarkerUI::Button(*WidgetTree, TEXT("升级营地"), true);
    UpgradeButton->Rename(TEXT("M2Upgrade"));
    UpgradeButton->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::RealUpgrade);
    ActionButtons->AddChildToHorizontalBox(UpgradeButton)->SetPadding(FMargin(0,0,8,0));
    StarterButton = DarkerUI::Button(*WidgetTree, TEXT("领取 T1 保底铁剑盾"));
    StarterButton->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ClaimStarter);
    ActionButtons->AddChild(StarterButton);
    Status = DarkerUI::Text(*WidgetTree, TEXT(""), 15, DarkerUI::Gold);
    Actions->AddChild(Status);

#if !UE_BUILD_SHIPPING
    Rows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, TEXT("开发预览 · 仅当前营地"), 14, DarkerUI::Muted))
        ->SetPadding(FMargin(0, 15, 0, 7));
    auto* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChild(Buttons);
    auto* One = DarkerUI::Button(*WidgetTree, TEXT("预览 Lv1"));
    auto* Two = DarkerUI::Button(*WidgetTree, TEXT("预览 Lv2"));
    auto* Three = DarkerUI::Button(*WidgetTree, TEXT("预览 Lv3"));
    Two->Rename(TEXT("PreviewTierTwo"));
    Three->Rename(TEXT("PreviewTierThree"));
    One->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::PreviewOne);
    Two->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::PreviewTwo);
    Three->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::PreviewThree);
    for (auto* Item : {One, Two, Three})
        Buttons->AddChildToHorizontalBox(Item)->SetPadding(FMargin(0, 0, 9, 0));
#endif

    auto* CloseButton = DarkerUI::Button(*WidgetTree, TEXT("关闭 (Esc)"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::Close);
    auto* CloseSlot = Rows->AddChildToVerticalBox(CloseButton);
    CloseSlot->SetHorizontalAlignment(HAlign_Right);
    CloseSlot->SetPadding(FMargin(0, 16, 0, 0));
}

void UDarkerStationPanelWidget::SetStation(EHideoutStation Station)
{
    const bool bShowActions = Station == EHideoutStation::Forge
        && !Controller()->GetGameInstance<UDarkerGameInstance>()->IsLegacyQA();
    RealActions->SetVisibility(bShowActions ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Title->SetText(FText::FromString(Station == EHideoutStation::Stash ? TEXT("永久仓箱") : TEXT("三级打造台")));
    UpdateTier();
}

void UDarkerStationPanelWidget::UpdateTier()
{
    const auto* Instance = Controller()->GetGameInstance<UDarkerGameInstance>();
    const int32 Tier = Instance->GetHideoutTier();
    TierLabel->SetText(FText::FromString(DarkerUI::TierName(Tier)));
    Details->SetText(FText::FromString(FString::Printf(TEXT("%s  ·  对应装备 T%d\n打造配方将在后续里程碑开放。"),
        *DarkerUI::Pouch(Instance->GetSafePouchDimensions()), Tier)));
    const auto& Save = Instance->GetProgress();
    const FIntPoint Cost = UDarkerSaveGame::UpgradeCost(Save.HideoutTier);
    UpgradeLabel->SetText(FText::FromString(Cost.X > 0
        ? FString::Printf(TEXT("Lv%d → Lv%d  ·  %d 枚铭纹 + %d 金币\n持有 %d 枚铭纹 · %d 金币"),
            Save.HideoutTier, Save.HideoutTier + 1, Cost.X, Cost.Y, Save.Sigils, Save.Gold)
        : TEXT("营地已升至 Lv3。")));
    UpgradeButton->SetIsEnabled(Cost.X > 0 && Save.Sigils >= Cost.X && Save.Gold >= Cost.Y);
    StarterButton->SetIsEnabled(!Save.Inventory.HasMainHand());
}

void UDarkerStationPanelWidget::RealUpgrade()
{
    FString Error;
    const bool bUpgraded = Controller()->UpgradeHideout(Error);
    Status->SetText(FText::FromString(bUpgraded ? TEXT("营地已升级，安全袋已扩容。") : Error));
    UpdateTier();
}

void UDarkerStationPanelWidget::ClaimStarter()
{
    FString Error;
    const bool bGranted = Controller()->GetGameInstance<UDarkerGameInstance>()->ClaimStarter(Error);
    Status->SetText(FText::FromString(bGranted ? TEXT("已领取一套铁剑盾。") : Error));
    UpdateTier();
}

void UDarkerStationPanelWidget::PreviewOne() { Controller()->PreviewTier(1); UpdateTier(); }
void UDarkerStationPanelWidget::PreviewTwo() { Controller()->PreviewTier(2); UpdateTier(); }
void UDarkerStationPanelWidget::PreviewThree() { Controller()->PreviewTier(3); UpdateTier(); }

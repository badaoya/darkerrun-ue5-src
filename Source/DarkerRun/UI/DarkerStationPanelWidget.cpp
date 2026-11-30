#include "UI/DarkerStationPanelWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/DarkerSaveGame.h"
#include "Game/DarkerPlayerController.h"
#include "Hideout/HideoutManagerActor.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Items/DarkerItemCatalog.h"

void UDarkerForgeButton::BindRecipe(FSimpleDelegate Action)
{
    RecipeAction = MoveTemp(Action);
    OnClicked.AddDynamic(this, &UDarkerForgeButton::Forge);
}

void UDarkerForgeButton::Forge() { RecipeAction.ExecuteIfBound(); }

void UDarkerStationPanelWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Rows = MakePanel(1440.f, 860.f);

    // Header row: sculpted title + top tabs + close button
    auto* TopBar = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChildToVerticalBox(TopBar)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

    auto* Brand = WidgetTree->ConstructWidget<UVerticalBox>();
    Title = DarkerUI::DisplayText(*WidgetTree, TEXT("秘 铸 锻 造 台"), 26.f, DarkerUI::PaleGold);
    Brand->AddChild(Title);
    Brand->AddChild(DarkerUI::Text(*WidgetTree, TEXT("FORGE  ·  UPGRADE  ·  INFUSION  ·  REMEMBRANCE"), 11, DarkerUI::Muted));
    auto* TitleSlot = TopBar->AddChildToHorizontalBox(Brand);
    TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    TitleSlot->SetVerticalAlignment(VAlign_Center);

    auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    PageTabs = Tabs;
    UpgradeTab = DarkerUI::Button(*WidgetTree, TEXT("永久升级"));
    ForgeTab = DarkerUI::Button(*WidgetTree, TEXT("装备锻造"));
    ForgeTab->Rename(TEXT("M4ForgeTab"));
    UpgradeTab->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ShowUpgrade);
    ForgeTab->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ShowForge);
    Tabs->AddChildToHorizontalBox(UpgradeTab)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
    Tabs->AddChildToHorizontalBox(ForgeTab)->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
    WeaponTab = DarkerUI::Button(*WidgetTree, TEXT("强化 (+5) 与质变"));
    WeaponTab->Rename(TEXT("M8UpgradeTab"));
    WeaponTab->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ShowWeaponUpgrade);
    Tabs->AddChildToHorizontalBox(WeaponTab)->SetPadding(FMargin(0,0,8,0));
    RemembranceTab = DarkerUI::Button(*WidgetTree, TEXT("首领追忆神兵"));
    RemembranceTab->Rename(TEXT("M8RemembranceTab"));
    RemembranceTab->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ShowRemembrance);
    Tabs->AddChildToHorizontalBox(RemembranceTab)->SetPadding(FMargin(0,0,14,0));
    TopBar->AddChildToHorizontalBox(Tabs)->SetVerticalAlignment(VAlign_Center);

    auto* CloseButton = DarkerUI::Button(*WidgetTree, TEXT("关闭 (Esc)"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::Close);
    TopBar->AddChildToHorizontalBox(CloseButton)->SetVerticalAlignment(VAlign_Center);

    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 14.f))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

    StockStrip = WidgetTree->ConstructWidget<UVerticalBox>();
    Rows->AddChild(StockStrip);

    // ================= TAB 1: 永久升级 =================
    auto* UpgradeRows = WidgetTree->ConstructWidget<UVerticalBox>();
    Rows->AddChild(UpgradeRows);
    UpgradePage = UpgradeRows;

    // 3-Tier Visual Progression Track
    auto* Track = WidgetTree->ConstructWidget<UHorizontalBox>();
    UpgradeRows->AddChildToVerticalBox(Track)->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
    const TCHAR* TierTitles[] = {TEXT("Lv1 · 石炉初燃"), TEXT("Lv2 · 精钢锻室"), TEXT("Lv3 · 铭纹圣域")};
    const TCHAR* TierPerks[] = {
        TEXT("强化 +1  ·  安全袋 2×2  ·  T1 铁质装备"),
        TEXT("强化 +3  ·  安全袋 2×3  ·  T2 精钢重武"),
        TEXT("强化 +5  ·  安全袋 3×3  ·  T3 铭纹装备")
    };
    for (int32 T = 0; T < 3; ++T)
    {
        auto* StepCard = DarkerUI::InsetPanel(*WidgetTree, FMargin(16.f, 12.f));
        auto* StepSlot = Track->AddChildToHorizontalBox(StepCard);
        StepSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        StepSlot->SetPadding(FMargin(0.f, 0.f, T < 2 ? 12.f : 0.f, 0.f));
        auto* Inner = WidgetTree->ConstructWidget<UVerticalBox>();
        StepCard->AddChild(Inner);
        Inner->AddChild(DarkerUI::DisplayText(*WidgetTree, TierTitles[T], 17.f, DarkerUI::BrightGold));
        Inner->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, TierPerks[T], 13.f, DarkerUI::Ink))
            ->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
        TierStepCards.Add(StepCard);
    }

    auto* Sheet = DarkerUI::InsetPanel(*WidgetTree, FMargin(18.f, 14.f));
    auto* Info = WidgetTree->ConstructWidget<UVerticalBox>();
    Sheet->AddChild(Info);
    UpgradeRows->AddChild(Sheet);
    TierLabel = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 22.f, DarkerUI::BrightGold);
    Info->AddChild(TierLabel);
    Details = DarkerUI::Text(*WidgetTree, TEXT(""), 15.f, DarkerUI::Ink);
    Info->AddChildToVerticalBox(Details)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

    auto* Actions = WidgetTree->ConstructWidget<UVerticalBox>();
    RealActions = Actions;
    UpgradeRows->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
    UpgradeLabel = DarkerUI::Text(*WidgetTree, TEXT(""), 15.f, DarkerUI::Ink);
    Actions->AddChild(UpgradeLabel);
    auto* ActionButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
    Actions->AddChildToVerticalBox(ActionButtons)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    UpgradeButton = DarkerUI::Button(*WidgetTree, TEXT("升级营地"), true);
    UpgradeButton->Rename(TEXT("M2Upgrade"));
    UpgradeButton->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::RealUpgrade);
    ActionButtons->AddChildToHorizontalBox(UpgradeButton)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
    StarterButton = DarkerUI::Button(*WidgetTree, TEXT("领取 T1 保底铁剑盾"));
    StarterButton->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ClaimStarter);
    ActionButtons->AddChild(StarterButton);
    Status = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 14.f, DarkerUI::BrightGold);
    Actions->AddChildToVerticalBox(Status)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

#if !UE_BUILD_SHIPPING
    UpgradeRows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 10.f))
        ->SetPadding(FMargin(0.f, 14.f, 0.f, 8.f));
    auto* DevRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    UpgradeRows->AddChild(DevRow);
    auto* DevLabel = DarkerUI::Text(*WidgetTree, TEXT("营地外观预览  "), 13.f, DarkerUI::Muted);
    DevRow->AddChildToHorizontalBox(DevLabel)->SetVerticalAlignment(VAlign_Center);
    auto* One = DarkerUI::Button(*WidgetTree, TEXT("预览 Lv1"));
    auto* Two = DarkerUI::Button(*WidgetTree, TEXT("预览 Lv2"));
    auto* Three = DarkerUI::Button(*WidgetTree, TEXT("预览 Lv3"));
    Two->Rename(TEXT("PreviewTierTwo"));
    Three->Rename(TEXT("PreviewTierThree"));
    One->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::PreviewOne);
    Two->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::PreviewTwo);
    Three->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::PreviewThree);
    for (auto* Item : {One, Two, Three})
        DevRow->AddChildToHorizontalBox(Item)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
#endif

    // ================= TAB 2: 锻造单件 =================
    auto* ForgeRows = WidgetTree->ConstructWidget<UVerticalBox>();
    ForgePage = ForgeRows;
    Rows->AddChild(ForgeRows);
    BuildRecipes(*ForgeRows, *StockStrip);
    BuildWeaponPage(*Rows);
    ShowUpgrade();
}

void UDarkerStationPanelWidget::SetStation(EHideoutStation Station)
{
    const bool bShowActions = Station == EHideoutStation::Forge
        && !Controller()->GetGameInstance<UDarkerGameInstance>()->IsLegacyQA();
    RealActions->SetVisibility(bShowActions ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PageTabs->SetVisibility(bShowActions ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Title->SetText(FText::FromString(Station == EHideoutStation::Stash ? TEXT("永 久 仓 箱") : TEXT("秘 铸 锻 造 台")));
    ShowUpgrade();
}

void UDarkerStationPanelWidget::ShowUpgrade() { ShowPage(EDarkerForgePage::Hideout); }
void UDarkerStationPanelWidget::ShowForge() { ShowPage(EDarkerForgePage::Craft); }
void UDarkerStationPanelWidget::ShowWeaponUpgrade() { ShowPage(EDarkerForgePage::Upgrade); }
void UDarkerStationPanelWidget::ShowRemembrance() { ShowPage(EDarkerForgePage::Remembrance); }

void UDarkerStationPanelWidget::ShowPage(EDarkerForgePage Page)
{
    ActivePage = Page;
    StockStrip->SetVisibility(Page == EDarkerForgePage::Hideout ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    UpgradePage->SetVisibility(Page == EDarkerForgePage::Hideout ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ForgePage->SetVisibility(Page == EDarkerForgePage::Craft ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    const bool bWeaponPage = Page == EDarkerForgePage::Upgrade || Page == EDarkerForgePage::Remembrance;
    WeaponPage->SetVisibility(bWeaponPage ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    UButton* Tabs[] = {UpgradeTab, ForgeTab, WeaponTab, RemembranceTab};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tabs); ++Index)
        Tabs[Index]->SetStyle(DarkerUI::ButtonStyle(false, Index == static_cast<int32>(Page)));
    if (Controller())
    {
        UpdateTier();
        if (bWeaponPage)
        {
            WeaponFeedback->SetText(FText::GetEmpty());
            UpdateWeaponPage();
        }
    }
}

void UDarkerStationPanelWidget::BuildRecipes(UVerticalBox& Rows, UVerticalBox& Stock)
{
    // Resource Ribbon with inline real item icons!
    auto* ResRibbon = DarkerUI::InsetPanel(*WidgetTree, FMargin(16.f, 8.f));
    Stock.AddChildToVerticalBox(ResRibbon)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    auto* ResRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    ResRibbon->AddChild(ResRow);

    auto AddResource = [&](FName ItemId, const TCHAR* Name, TObjectPtr<UTextBlock>& OutValue, bool bLast = false)
    {
        ResRow->AddChildToHorizontalBox(DarkerUI::ItemIconTile(*WidgetTree, ItemId, 24.f, false))
            ->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
        auto* NameTxt = DarkerUI::Text(*WidgetTree, Name, 14.f, DarkerUI::Muted);
        auto* NameSlot = ResRow->AddChildToHorizontalBox(NameTxt);
        NameSlot->SetVerticalAlignment(VAlign_Center);
        NameSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
        OutValue = DarkerUI::DisplayText(*WidgetTree, TEXT("0"), 16.f, DarkerUI::BrightGold);
        auto* ValSlot = ResRow->AddChildToHorizontalBox(OutValue);
        ValSlot->SetVerticalAlignment(VAlign_Center);
        ValSlot->SetPadding(FMargin(0.f, 0.f, bLast ? 0.f : 26.f, 0.f));
    };
    AddResource(TEXT("mat_iron_ore"), TEXT("铁矿"), OreCountText);
    AddResource(TEXT("currency_gold"), TEXT("金币"), GoldCountText);
    AddResource(TEXT("stone_1"), TEXT("锻造石 [1]"), StoneCounts[0]);
    AddResource(TEXT("stone_2"), TEXT("锻造石 [2]"), StoneCounts[1]);
    AddResource(TEXT("stone_3"), TEXT("失色 [3]"), StoneCounts[2]);
    AddResource(TEXT("sigil_hearth"), TEXT("炉火铭纹"), HearthCountText);
    AddResource(TEXT("sigil_ward"), TEXT("守护铭纹"), WardCountText, true);

    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows.AddChild(Columns);

    const TCHAR* ColHeaders[] = {TEXT("T1  ·  铁质基础（Lv1）"), TEXT("T2  ·  精钢重武（Lv2）"), TEXT("T3  ·  铭纹神兵（Lv3）")};
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        auto* ColFrame = DarkerUI::InsetPanel(*WidgetTree, FMargin(10.f, 10.f));
        auto* ColumnSlot = Columns->AddChildToHorizontalBox(ColFrame);
        ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ColumnSlot->SetPadding(FMargin(0.f, 0.f, Tier < 3 ? 10.f : 0.f, 0.f));

        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        ColFrame->AddChild(Column);
        auto* Header = DarkerUI::DisplayText(*WidgetTree, ColHeaders[Tier - 1], 16.f,
            Tier == 3 ? DarkerUI::BrightGold : DarkerUI::Gold);
        Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(2.f, 0.f, 0.f, 8.f));

        for (const auto& Recipe : DarkerCrafting::Recipes())
        {
            if (Recipe.Tier != Tier) continue;
            auto* Button = WidgetTree->ConstructWidget<UDarkerForgeButton>(UDarkerForgeButton::StaticClass(),
                FName(*FString::Printf(TEXT("Forge_%s"), *Recipe.Product.ToString())));
            Button->SetStyle(DarkerUI::ButtonStyle(false));
            Button->BindRecipe(FSimpleDelegate::CreateWeakLambda(this, [this, Product = Recipe.Product] { ForgeItem(Product); }));

            auto* HCard = WidgetTree->ConstructWidget<UHorizontalBox>();
            auto* Content = CastChecked<UButtonSlot>(Button->AddChild(HCard));
            Content->SetPadding(FMargin(8.f, 4.f));
            Content->SetHorizontalAlignment(HAlign_Fill);

            auto* IconWidget = DarkerUI::ItemIconTile(*WidgetTree, Recipe.Product, 36.f, true);
            auto* IconSlot = HCard->AddChildToHorizontalBox(IconWidget);
            IconSlot->SetVerticalAlignment(VAlign_Center);
            IconSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));

            auto* InfoCol = WidgetTree->ConstructWidget<UVerticalBox>();
            auto* InfoSlot = HCard->AddChildToHorizontalBox(InfoCol);
            InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            InfoSlot->SetVerticalAlignment(VAlign_Center);

            const auto* Def = DarkerItems::Find(Recipe.Product);
            const FLinearColor Rarity = Def ? DarkerItems::RarityColor(Def->Rarity) : DarkerUI::Ink;
            auto* TopLine = WidgetTree->ConstructWidget<UHorizontalBox>();
            InfoCol->AddChild(TopLine);
            auto* Label = DarkerUI::DisplayText(*WidgetTree, DarkerItems::Name(Recipe.Product), 15.f, Rarity);
            auto* LabelSlot = TopLine->AddChildToHorizontalBox(Label);
            LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            LabelSlot->SetVerticalAlignment(VAlign_Center);
            auto* Availability = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 11.f, DarkerUI::Gold);
            auto* AvailSlot = TopLine->AddChildToHorizontalBox(Availability);
            AvailSlot->SetVerticalAlignment(VAlign_Center);
            AvailSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));

            FString Cost = FString::Printf(TEXT("铁矿 %d  ·  金币 %d"), Recipe.Ore, Recipe.Gold);
            if (!Recipe.Sigil.IsNone())
                Cost += TEXT("  ·  ") + DarkerItems::Name(Recipe.Sigil) + TEXT("×1");
            InfoCol->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, Cost, 12.f, DarkerUI::Ink))
                ->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));

            if (!Recipe.Affix.Id.IsNone())
            {
                InfoCol->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree,
                    TEXT("◆ ") + DarkerCrafting::AffixText(Recipe.Affix), 12.f, DarkerUI::BrightGold))
                    ->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
            }

            Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
            RecipeButtons.Add(Button);
            RecipeAvailability.Add(Availability);
        }
    }

    ForgeStatus = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 15.f, DarkerUI::BrightGold);
    Rows.AddChildToVerticalBox(ForgeStatus)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
}

void UDarkerStationPanelWidget::UpdateTier()
{
    const auto* Instance = Controller()->GetGameInstance<UDarkerGameInstance>();
    const int32 Tier = Instance->GetHideoutTier();
    TierLabel->SetText(FText::FromString(FString::Printf(TEXT("当前等级：%s"), *DarkerUI::TierName(Tier))));
    Details->SetText(FText::FromString(FString::Printf(TEXT("%s   ◆   已解锁至 T%d 锻造配方"),
        *DarkerUI::Pouch(Instance->GetSafePouchDimensions()), Tier)));

    for (int32 T = 0; T < TierStepCards.Num(); ++T)
    {
        const bool bReached = (T + 1) <= Tier;
        TierStepCards[T]->SetBrush(DarkerUI::ButtonStyle(false, bReached).Normal);
    }

    const auto& Save = Instance->GetProgress();
    const FIntPoint Cost = UDarkerSaveGame::UpgradeCost(Save.HideoutTier);
    UpgradeLabel->SetText(FText::FromString(Cost.X > 0
        ? FString::Printf(TEXT("下一阶段：%s  ·  解锁 T%d 锻造  ·  %s → %s\n升级所需：%d 枚铭纹 + %d 金币   （当前持有 %d 枚铭纹 / %d 金币）"),
            *DarkerUI::TierName(Save.HideoutTier + 1),
            Save.HideoutTier + 1, *DarkerUI::Pouch(Save.GetSafePouchDimensions()), *DarkerUI::Pouch(Save.GetSafePouchDimensions(Save.HideoutTier + 1)),
            Cost.X, Cost.Y, Save.Sigils, Save.Gold)
        : TEXT("营地已升至最高等级 Lv3 铭纹圣域，全部 T1–T3 配方与 3×3 安全袋已解锁。")));
    UpgradeButton->SetIsEnabled(Cost.X > 0 && Save.Sigils >= Cost.X && Save.Gold >= Cost.Y);
    StarterButton->SetIsEnabled(!Save.Inventory.HasMainHand());

    const auto Count = [&Save](FName Name) { return DarkerCrafting::CountMaterials(Save.Inventory, Name); };
    OreCountText->SetText(FText::AsNumber(Count(TEXT("mat_iron_ore"))));
    GoldCountText->SetText(FText::AsNumber(Count(TEXT("currency_gold"))));
    HearthCountText->SetText(FText::AsNumber(Count(TEXT("sigil_hearth"))));
    WardCountText->SetText(FText::AsNumber(Count(TEXT("sigil_ward"))));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(StoneCounts); ++Index)
        StoneCounts[Index]->SetText(FText::AsNumber(Count(FName(*FString::Printf(TEXT("stone_%d"), Index + 1)))));

    const auto Catalog = DarkerCrafting::Recipes();
    for (int32 Index = 0; Index < Catalog.Num(); ++Index)
    {
        const FString Missing = DarkerCrafting::MissingMaterials(Catalog[Index], Save.Inventory, Save.HideoutTier);
        const bool bReady = Missing.IsEmpty();
        const FString Label = bReady ? FString(TEXT("锻造")) : Catalog[Index].Tier > Save.HideoutTier
            ? FString::Printf(TEXT("需 Lv%d"), Catalog[Index].Tier) : FString(TEXT("材料不足"));
        RecipeAvailability[Index]->SetText(FText::FromString(Label));
        RecipeAvailability[Index]->SetColorAndOpacity(bReady ? DarkerUI::BrightGold : DarkerUI::Crimson);
        DarkerUI::SetTooltip(*WidgetTree, *RecipeButtons[Index], Missing);
        RecipeButtons[Index]->SetIsEnabled(bReady);
    }
}

void UDarkerStationPanelWidget::ForgeItem(FName Product)
{
    FString Error;
    const bool bCrafted = Controller()->GetGameInstance<UDarkerGameInstance>()->ForgeItem(Product, Error);
    ForgeStatus->SetText(FText::FromString(bCrafted ? TEXT("◆ 锻造成功：") + DarkerItems::Name(Product) : Error));
    ForgeStatus->SetColorAndOpacity(bCrafted ? DarkerUI::BrightGold : DarkerUI::Crimson);
    UpdateTier();
}

void UDarkerStationPanelWidget::RealUpgrade()
{
    FString Error;
    const bool bUpgraded = Controller()->UpgradeHideout(Error);
    Status->SetText(FText::FromString(bUpgraded ? TEXT("◆ 营地已晋升，安全袋已扩容。") : Error));
    Status->SetColorAndOpacity(bUpgraded ? DarkerUI::BrightGold : DarkerUI::Crimson);
    UpdateTier();
}

void UDarkerStationPanelWidget::ClaimStarter()
{
    FString Error;
    const bool bGranted = Controller()->GetGameInstance<UDarkerGameInstance>()->ClaimStarter(Error);
    Status->SetText(FText::FromString(bGranted ? TEXT("◆ 已领取一套 T1 保底铁剑盾。") : Error));
    Status->SetColorAndOpacity(bGranted ? DarkerUI::BrightGold : DarkerUI::Crimson);
    UpdateTier();
}

void UDarkerStationPanelWidget::PreviewOne() { Controller()->PreviewTier(1); UpdateTier(); }
void UDarkerStationPanelWidget::PreviewTwo() { Controller()->PreviewTier(2); UpdateTier(); }
void UDarkerStationPanelWidget::PreviewThree() { Controller()->PreviewTier(3); UpdateTier(); }

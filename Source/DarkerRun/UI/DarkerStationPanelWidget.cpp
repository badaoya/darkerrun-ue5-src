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

void UDarkerForgeButton::BindRecipe(FSimpleDelegate Action)
{
    RecipeAction = MoveTemp(Action);
    OnClicked.AddDynamic(this, &UDarkerForgeButton::Forge);
}

void UDarkerForgeButton::Forge() { RecipeAction.ExecuteIfBound(); }

void UDarkerStationPanelWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Rows = MakePanel(1010);
    Title = DarkerUI::Text(*WidgetTree, TEXT(""), 29, DarkerUI::Gold);
    Rows->AddChildToVerticalBox(Title)->SetPadding(FMargin(0, 0, 0, 14));

    auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    PageTabs = Tabs;
    Rows->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0, 0, 0, 13));
    UpgradeTab = DarkerUI::Button(*WidgetTree, TEXT("永久升级"));
    ForgeTab = DarkerUI::Button(*WidgetTree, TEXT("锻造单件"));
    ForgeTab->Rename(TEXT("M4ForgeTab"));
    UpgradeTab->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ShowUpgrade);
    ForgeTab->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::ShowForge);
    Tabs->AddChildToHorizontalBox(UpgradeTab)->SetPadding(FMargin(0, 0, 8, 0));
    Tabs->AddChild(ForgeTab);

    auto* UpgradeRows = WidgetTree->ConstructWidget<UVerticalBox>();
    Rows->AddChild(UpgradeRows);
    UpgradePage = UpgradeRows;
    auto* Sheet = DarkerUI::Frame(*WidgetTree, FMargin(16, 12), FLinearColor(.12f, .088f, .053f));
    auto* Info = WidgetTree->ConstructWidget<UVerticalBox>();
    Sheet->AddChild(Info);
    UpgradeRows->AddChild(Sheet);
    TierLabel = DarkerUI::Text(*WidgetTree, TEXT(""), 22);
    Info->AddChild(TierLabel);
    Details = DarkerUI::Text(*WidgetTree, TEXT(""), 16, DarkerUI::Ink);
    Info->AddChildToVerticalBox(Details)->SetPadding(FMargin(0, 9, 0, 0));

    auto* Actions = WidgetTree->ConstructWidget<UVerticalBox>();
    RealActions = Actions;
    UpgradeRows->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0,13,0,0));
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
    UpgradeRows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, TEXT("开发预览 · 仅当前营地"), 14, DarkerUI::Muted))
        ->SetPadding(FMargin(0, 15, 0, 7));
    auto* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
    UpgradeRows->AddChild(Buttons);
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

    auto* ForgeRows = WidgetTree->ConstructWidget<UVerticalBox>();
    ForgePage = ForgeRows;
    Rows->AddChild(ForgeRows);
    BuildRecipes(*ForgeRows);
    ShowUpgrade();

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
    PageTabs->SetVisibility(bShowActions ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Title->SetText(FText::FromString(Station == EHideoutStation::Stash ? TEXT("永久仓箱") : TEXT("三级打造台")));
    ShowUpgrade();
}

void UDarkerStationPanelWidget::ShowUpgrade()
{
    UpgradePage->SetVisibility(ESlateVisibility::Visible);
    ForgePage->SetVisibility(ESlateVisibility::Collapsed);
    UpgradeTab->SetStyle(DarkerUI::ButtonStyle(false, true));
    ForgeTab->SetStyle(DarkerUI::ButtonStyle(false));
    if (Controller()) UpdateTier();
}

void UDarkerStationPanelWidget::ShowForge()
{
    UpgradePage->SetVisibility(ESlateVisibility::Collapsed);
    ForgePage->SetVisibility(ESlateVisibility::Visible);
    UpgradeTab->SetStyle(DarkerUI::ButtonStyle(false));
    ForgeTab->SetStyle(DarkerUI::ButtonStyle(false, true));
    UpdateTier();
}

void UDarkerStationPanelWidget::BuildRecipes(UVerticalBox& Rows)
{
    ForgeMaterials = DarkerUI::Text(*WidgetTree, TEXT(""), 17, DarkerUI::Gold);
    Rows.AddChildToVerticalBox(ForgeMaterials)->SetPadding(FMargin(0, 0, 0, 12));
    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows.AddChild(Columns);
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* ColumnSlot = Columns->AddChildToHorizontalBox(Column);
        ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ColumnSlot->SetPadding(FMargin(0, 0, Tier < 3 ? 10 : 0, 0));
        Column->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree,
            FString::Printf(TEXT("T%d  ·  营地 Lv%d"), Tier, Tier), 19, DarkerUI::Gold))->SetPadding(FMargin(0, 0, 0, 5));
        for (const auto& Recipe : DarkerCrafting::Recipes())
        {
            if (Recipe.Tier != Tier) continue;
            auto* Button = WidgetTree->ConstructWidget<UDarkerForgeButton>(UDarkerForgeButton::StaticClass(),
                FName(*FString::Printf(TEXT("Forge_%s"), *Recipe.Product.ToString())));
            Button->SetStyle(DarkerUI::ButtonStyle(false));
            Button->BindRecipe(FSimpleDelegate::CreateWeakLambda(this, [this, Product = Recipe.Product] { ForgeItem(Product); }));
            auto* Card = WidgetTree->ConstructWidget<UVerticalBox>();
            auto* Content = CastChecked<UButtonSlot>(Button->AddChild(Card));
            Content->SetPadding(FMargin(10, 6));
            Content->SetHorizontalAlignment(HAlign_Fill);
            auto* Label = DarkerUI::Text(*WidgetTree, DarkerItems::Name(Recipe.Product), 17);
            FString Cost = FString::Printf(TEXT("铁矿 %d  ·  金币 %d"), Recipe.Ore, Recipe.Gold);
            if (!Recipe.Sigil.IsNone())
                Cost += TEXT("  ·  ") + DarkerItems::Name(Recipe.Sigil) + TEXT(" ×1");
            Card->AddChild(Label);
            Card->AddChild(DarkerUI::Text(*WidgetTree, Cost, 13, DarkerUI::Ink));
            if (!Recipe.Affix.Id.IsNone())
                Card->AddChild(DarkerUI::Text(*WidgetTree, DarkerCrafting::AffixText(Recipe.Affix), 14, DarkerUI::Gold));
            auto* Availability = DarkerUI::Text(*WidgetTree, TEXT(""), 13, DarkerUI::Muted);
            Card->AddChild(Availability);
            Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 0, 0, 5));
            RecipeButtons.Add(Button);
            RecipeAvailability.Add(Availability);
        }
    }
    ForgeStatus = DarkerUI::Text(*WidgetTree, TEXT(""), 16, DarkerUI::Gold);
    Rows.AddChildToVerticalBox(ForgeStatus)->SetPadding(FMargin(0, 9, 0, 0));
}

void UDarkerStationPanelWidget::UpdateTier()
{
    const auto* Instance = Controller()->GetGameInstance<UDarkerGameInstance>();
    const int32 Tier = Instance->GetHideoutTier();
    TierLabel->SetText(FText::FromString(DarkerUI::TierName(Tier)));
    Details->SetText(FText::FromString(FString::Printf(TEXT("%s  ·  解锁至 T%d 配方"),
        *DarkerUI::Pouch(Instance->GetSafePouchDimensions()), Tier)));
    const auto& Save = Instance->GetProgress();
    const FIntPoint Cost = UDarkerSaveGame::UpgradeCost(Save.HideoutTier);
    UpgradeLabel->SetText(FText::FromString(Cost.X > 0
        ? FString::Printf(TEXT("%s  ·  解锁 T%d 锻造\n%s → %s\n%d 枚铭纹 + %d 金币  ·  持有 %d 枚铭纹 / %d 金币"),
            *DarkerUI::TierName(Save.HideoutTier + 1),
            Save.HideoutTier + 1, *DarkerUI::Pouch(Save.GetSafePouchDimensions()), *DarkerUI::Pouch(Save.GetSafePouchDimensions(Save.HideoutTier + 1)),
            Cost.X, Cost.Y, Save.Sigils, Save.Gold)
        : TEXT("营地已升至 Lv3。")));
    UpgradeButton->SetIsEnabled(Cost.X > 0 && Save.Sigils >= Cost.X && Save.Gold >= Cost.Y);
    StarterButton->SetIsEnabled(!Save.Inventory.HasMainHand());
    const auto Count = [&Save](FName Name) { return DarkerCrafting::CountMaterials(Save.Inventory, Name); };
    ForgeMaterials->SetText(FText::FromString(FString::Printf(
        TEXT("仓库 / 背包  ·  铁矿 %d  ·  金币 %d  ·  炉火铭纹 %d  ·  守护铭纹 %d"),
        Count(TEXT("mat_iron_ore")), Count(TEXT("currency_gold")), Count(TEXT("sigil_hearth")), Count(TEXT("sigil_ward")))));
    const auto Catalog = DarkerCrafting::Recipes();
    for (int32 Index = 0; Index < Catalog.Num(); ++Index)
    {
        const FString Missing = DarkerCrafting::MissingMaterials(Catalog[Index], Save.Inventory, Save.HideoutTier);
        RecipeAvailability[Index]->SetText(FText::FromString(Missing.IsEmpty() ? TEXT("打造") : Missing));
        RecipeAvailability[Index]->SetColorAndOpacity(Missing.IsEmpty() ? DarkerUI::Gold : DarkerUI::Muted);
        RecipeButtons[Index]->SetIsEnabled(Missing.IsEmpty());
    }
}

void UDarkerStationPanelWidget::ForgeItem(FName Product)
{
    FString Error;
    const bool bCrafted = Controller()->GetGameInstance<UDarkerGameInstance>()->ForgeItem(Product, Error);
    ForgeStatus->SetText(FText::FromString(bCrafted ? TEXT("已打造 ") + DarkerItems::Name(Product) : Error));
    UpdateTier();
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

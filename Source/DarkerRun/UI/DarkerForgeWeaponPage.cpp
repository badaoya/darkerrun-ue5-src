#include "UI/DarkerStationPanelWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Algo/Find.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/DarkerSaveGame.h"
#include "Game/DarkerPlayerController.h"
#include "Items/DarkerCraftingCatalog.h"

namespace
{
const FDarkerGridEntry* FindOwned(const FDarkerInventoryState& Inventory, FName Id)
{
    for (const auto* Container : {&Inventory.Backpack, &Inventory.Pouch, &Inventory.Stash})
        if (const auto* Entry = Algo::FindBy(Container->Entries, Id, [](const auto& Row) { return Row.Item.ItemId; }))
            return Entry;
    return nullptr;
}

void SetLabel(UButton& Button, const FString& Text)
{
    CastChecked<UTextBlock>(Button.GetChildAt(0))->SetText(FText::FromString(Text));
}

void Shown(UWidget& Widget, bool bShow)
{
    Widget.SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

FString StatusReadout(const FCombatEquipment& Stats)
{
    return Stats.WeaponStatus == ECombatStatus::None ? TEXT("—")
        : FString::Printf(TEXT("%s %.0f"), *DarkerUI::StatusName(Stats.WeaponStatus), Stats.WeaponStatusBuildup);
}

void PreviewRow(UWidgetTree& Tree, UVerticalBox& Rows, const TCHAR* Name, const FString& Current, const FString& Next = {})
{
    auto* Row = Tree.ConstructWidget<UHorizontalBox>();
    Rows.AddChildToVerticalBox(Row)->SetPadding(FMargin(0,6,0,6));
    Row->AddChildToHorizontalBox(DarkerUI::Text(Tree, Name, 14, DarkerUI::Muted))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Row->AddChild(DarkerUI::Text(Tree, Next.IsEmpty() ? Current : Current + TEXT("   →   ") + Next, 14, DarkerUI::PaleGold));
}

FString BossAffix(const FDarkerItemDefinition& Definition)
{
    FDarkerInventoryState Empty;
    const auto Stats = DarkerCrafting::WeaponPreview(Empty, DarkerItems::Create(Definition.ItemId));
    if (Stats.CounterDamageMultiplier > 1.f)
        return FString::Printf(TEXT("反击伤害 +%.0f%%"), (Stats.CounterDamageMultiplier - 1.f) * 100.f);
    if (Stats.HealOnBleed > 0.f)
        return FString::Printf(TEXT("触发出血时回复 %.0f%% 最大生命"), Stats.HealOnBleed * 100.f);
    if (Stats.WeaponStatus != ECombatStatus::None)
        return TEXT("固有异常 · ") + StatusReadout(Stats);
    return Definition.Description;
}
}

void UDarkerStationPanelWidget::BuildWeaponPage(UVerticalBox& Rows)
{
    auto& Tree = *WidgetTree;
    WeaponPage = Tree.ConstructWidget<UVerticalBox>();
    Rows.AddChild(WeaponPage);
    auto* Body = Tree.ConstructWidget<UHorizontalBox>();
    WeaponPage->AddChild(Body);
    auto* ListBox = Tree.ConstructWidget<USizeBox>();
    ListBox->SetWidthOverride(350);
    ListBox->SetHeightOverride(680);
    Body->AddChildToHorizontalBox(ListBox)->SetPadding(FMargin(0,0,26,0));
    auto* Scroll = Tree.ConstructWidget<UScrollBox>();
    ListBox->AddChild(Scroll);
    WeaponList = Tree.ConstructWidget<UVerticalBox>();
    Scroll->AddChild(WeaponList);

    auto* Preview = DarkerUI::InsetPanel(Tree, FMargin(20,18));
    auto* PreviewSlot = Body->AddChildToHorizontalBox(Preview);
    PreviewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    PreviewSlot->SetPadding(FMargin(0,0,26,0));
    Preview->SetVerticalAlignment(VAlign_Center);
    WeaponPreview = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("M8WeaponPreview"));
    Preview->AddChild(WeaponPreview);

    auto* CostsBox = Tree.ConstructWidget<USizeBox>();
    CostsBox->SetWidthOverride(375);
    Body->AddChild(CostsBox);
    auto* CostsPanel = DarkerUI::InsetPanel(Tree, FMargin(18,16));
    CostsBox->AddChild(CostsPanel);
    auto* Right = Tree.ConstructWidget<UVerticalBox>();
    CostsPanel->AddChild(Right);
    WeaponCosts = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("M8WeaponCosts"));
    Right->AddChildToVerticalBox(WeaponCosts)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    auto Action = [&](const TCHAR* Name, const TCHAR* Label, bool bPrimary)
    {
        auto* Button = DarkerUI::Button(Tree, Label, bPrimary);
        Button->Rename(Name);
        Right->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,8,0,0));
        Shown(*Button, false);
        return Button;
    };
    WeaponCommit = Action(TEXT("M8UpgradeCommit"), TEXT("强化"), true);
    WeaponCommit->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::CommitWeaponUpgrade);
    WhetbladeCommit = Action(TEXT("M8SacrificeWhetblade"), TEXT("献祭手中砥石"), false);
    WhetbladeCommit->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::SacrificeWhetblade);
    RemembranceCommit = Action(TEXT("M8SacrificeRemembrance"), TEXT("献祭追忆 · 永久解锁"), true);
    RemembranceCommit->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::SacrificeRemembrance);
    RecastCommit = Action(TEXT("M8RecastBossWeapon"), TEXT("重铸追忆神兵"), true);
    RecastCommit->OnClicked.AddDynamic(this, &UDarkerStationPanelWidget::RecastBossWeapon);

    WeaponFeedback = DarkerUI::Text(Tree, TEXT(""), 13, DarkerUI::PaleGold);
    WeaponFeedback->SetAutoWrapText(true);
    Right->AddChildToVerticalBox(WeaponFeedback)->SetPadding(FMargin(0,9,0,0));
}

void UDarkerStationPanelWidget::UpdateWeaponPage()
{
    auto& Tree = *WidgetTree;
    const auto* Game = Controller()->GetGameInstance<UDarkerGameInstance>();
    const auto& Save = Game->GetProgress();
    const auto& Inventory = Save.Inventory;
    const int32 Tier = Save.HideoutTier;
    WeaponList->ClearChildren();
    WeaponPreview->ClearChildren();
    WeaponCosts->ClearChildren();
    SelectedSacrifice.Invalidate();
    for (auto* Button : {WeaponCommit.Get(), WhetbladeCommit.Get(), RemembranceCommit.Get(), RecastCommit.Get()})
        Shown(*Button, false);

    auto ListEntry = [&](FName Item, const FString& Name, const FString& Detail, bool bPicked, FSimpleDelegate SelectAction)
    {
        auto* RowButton = Tree.ConstructWidget<UDarkerForgeButton>();
        RowButton->SetStyle(DarkerUI::ButtonStyle(false, bPicked));
        RowButton->BindRecipe(MoveTemp(SelectAction));
        auto* Row = Tree.ConstructWidget<UHorizontalBox>();
        auto* LayoutSlot = CastChecked<UButtonSlot>(RowButton->AddChild(Row));
        LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
        LayoutSlot->SetPadding(FMargin(8,7));
        Row->AddChildToHorizontalBox(DarkerUI::ItemIconTile(Tree, Item, 46))->SetPadding(FMargin(0,0,10,0));
        auto* Labels = Tree.ConstructWidget<UVerticalBox>();
        Row->AddChildToHorizontalBox(Labels)->SetVerticalAlignment(VAlign_Center);
        Labels->AddChild(DarkerUI::DisplayText(Tree, Name, 16, DarkerUI::PaleGold));
        Labels->AddChild(DarkerUI::Text(Tree, Detail, 12, DarkerUI::Muted));
        WeaponList->AddChildToVerticalBox(RowButton)->SetPadding(FMargin(0,0,0,7));
    };
    auto Heading = [&](UVerticalBox& Column, const FString& Title)
    {
        Column.AddChildToVerticalBox(DarkerUI::DisplayText(Tree, Title, 18, DarkerUI::PaleGold))->SetPadding(FMargin(0,0,0,10));
    };
    auto Paragraph = [&](UVerticalBox& Column, const FString& Detail, FLinearColor Color = DarkerUI::Muted)
    {
        auto* Text = DarkerUI::Text(Tree, Detail, 14, Color);
        Text->SetAutoWrapText(true);
        Column.AddChildToVerticalBox(Text)->SetPadding(FMargin(0,2,0,10));
    };
    auto PreviewTitle = [&](const FDarkerItemInstance& Item, const FString& Detail)
    {
        WeaponPreview->AddChildToVerticalBox(DarkerUI::ItemIconTile(Tree, Item.ItemId, 144))
            ->SetHorizontalAlignment(HAlign_Center);
        const auto* Def = DarkerItems::Find(Item.ItemId);
        auto* Name = DarkerUI::DisplayText(Tree, DarkerUI::ItemTitle(Item), 24, DarkerItems::RarityColor(Def->Rarity));
        Name->SetJustification(ETextJustify::Center);
        WeaponPreview->AddChildToVerticalBox(Name)->SetPadding(FMargin(0,14,0,5));
        auto* Description = DarkerUI::Text(Tree, Detail, 13, DarkerUI::Muted);
        Description->SetAutoWrapText(true);
        Description->SetJustification(ETextJustify::Center);
        WeaponPreview->AddChildToVerticalBox(Description)->SetPadding(FMargin(6,0,6,12));
        WeaponPreview->AddChild(DarkerUI::FiligreeDivider(Tree, 14));
    };
    auto StatLines = [&](const FDarkerItemInstance& Item, const FDarkerItemInstance* Next)
    {
        const auto Current = DarkerCrafting::WeaponPreview(Inventory, Item);
        const auto Future = Next ? DarkerCrafting::WeaponPreview(Inventory, *Next) : Current;
        auto Float = [](float Value) { return FString::Printf(TEXT("%.1f"), Value); };
        auto Seconds = [](float Value) { return FString::Printf(TEXT("%.1fs"), Value); };
        const auto* Def = DarkerItems::Find(Item.ItemId);
        const FString Weight = FString::Printf(TEXT("%.1f kg"), Def->WeightKg + DarkerCrafting::Infusion(Item.Infusion).WeightDelta);
        PreviewRow(Tree, *WeaponPreview, TEXT("主手伤害"), Float(Current.Damage), Next ? Float(Future.Damage) : FString());
        PreviewRow(Tree, *WeaponPreview, TEXT("削韧"), Float(Current.PoiseDamage), Next ? Float(Future.PoiseDamage) : FString());
        PreviewRow(Tree, *WeaponPreview, TEXT("Q 战技冷却"), Seconds(Current.SkillCooldown), Next ? Seconds(Future.SkillCooldown) : FString());
        PreviewRow(Tree, *WeaponPreview, TEXT("重量"), Weight, Next ? Weight : FString());
        PreviewRow(Tree, *WeaponPreview, TEXT("异常累积"), StatusReadout(Current), Next ? StatusReadout(Future) : FString());
    };
    auto Cost = [&](FName Item, int32 Required)
    {
        const int32 Count = DarkerCrafting::CountMaterials(Inventory, Item);
        auto* Row = Tree.ConstructWidget<UHorizontalBox>();
        WeaponCosts->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,4,0,4));
        Row->AddChildToHorizontalBox(DarkerUI::ItemIconTile(Tree, Item, 32))->SetPadding(FMargin(0,0,9,0));
        auto* Name = Row->AddChildToHorizontalBox(DarkerUI::Text(Tree, DarkerItems::Name(Item), 14));
        Name->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Name->SetVerticalAlignment(VAlign_Center);
        Row->AddChildToHorizontalBox(DarkerUI::Text(Tree, FString::Printf(TEXT("%d / %d"), Count, Required), 14,
            Count >= Required ? DarkerUI::PaleGold : DarkerUI::Crimson))->SetVerticalAlignment(VAlign_Center);
        return Count >= Required;
    };

    if (ActivePage == EDarkerForgePage::Upgrade)
    {
        Heading(*WeaponList, TEXT("所持武器"));
        const FDarkerGridEntry* Selected = nullptr;
        TArray<TPair<const FDarkerGridEntry*, const TCHAR*>> Weapons;
        if (const auto* Main = Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand))
            Weapons.Emplace(Main, TEXT("已装备"));
        for (const auto Kind : {EDarkerContainer::Backpack, EDarkerContainer::Stash})
            for (const auto& Entry : Inventory.Get(Kind).Entries)
            {
                const auto* Def = DarkerItems::Find(Entry.Item.ItemId);
                if (Def && Def->Category == EDarkerItemCategory::Weapon)
                    Weapons.Emplace(&Entry, Kind == EDarkerContainer::Backpack ? TEXT("背囊") : TEXT("永久仓库"));
            }
        if (!Weapons.IsEmpty())
        {
            Selected = Weapons[0].Key;
            for (const auto& Row : Weapons)
                if (Row.Key->Item.InstanceId == SelectedWeapon) Selected = Row.Key;
            SelectedWeapon = Selected->Item.InstanceId;
            for (const auto& Row : Weapons)
            {
                const auto& Item = Row.Key->Item;
                ListEntry(Item.ItemId, DarkerUI::ItemTitle(Item), Row.Value, Row.Key == Selected,
                    FSimpleDelegate::CreateWeakLambda(this, [this, Id = Item.InstanceId]
                    {
                        SelectedWeapon = Id;
                        WeaponFeedback->SetText(FText::GetEmpty());
                        UpdateWeaponPage();
                    }));
            }
        }
        Heading(*WeaponCosts, TEXT("强化耗材"));
        if (Selected)
        {
            const auto& Item = Selected->Item;
            const auto& Def = *DarkerItems::Find(Item.ItemId);
            const auto* Level = DarkerCrafting::Upgrade(Item.UpgradeLevel + 1);
            const bool bTierReady = Level && Tier >= Level->Tier;
            FDarkerItemInstance Next = Item;
            ++Next.UpgradeLevel;
            PreviewTitle(Item, TEXT("战技 [Q] ") + Def.SkillName);
            Heading(*WeaponPreview, Level ? FString::Printf(TEXT("当前 +%d  →  下一阶 +%d"), Item.UpgradeLevel, Next.UpgradeLevel)
                : TEXT("已强化至 +5"));
            StatLines(Item, Level ? &Next : nullptr);
            WeaponPreview->AddChild(DarkerUI::FiligreeDivider(Tree, 24));
            Heading(*WeaponPreview, TEXT("武器质变"));
            auto* Infusions = Tree.ConstructWidget<UHorizontalBox>();
            WeaponPreview->AddChildToVerticalBox(Infusions)->SetHorizontalAlignment(HAlign_Center);
            const bool bCanPayInfusion = DarkerCrafting::CountMaterials(Inventory, TEXT("mat_iron_ore")) >= DarkerCrafting::InfusionOreCost
                && DarkerCrafting::CountMaterials(Inventory, TEXT("currency_gold")) >= DarkerCrafting::InfusionGoldCost;
            for (int32 Index = 0; Index <= static_cast<int32>(EDarkerInfusion::Frost); ++Index)
            {
                const auto Id = static_cast<EDarkerInfusion>(Index);
                const auto& Rule = DarkerCrafting::Infusion(Id);
                const bool bLearned = Rule.Whetblade.IsNone() || Save.UnlockedWhetblades.Contains(Rule.Whetblade);
                const bool bCurrent = Id == Item.Infusion;
                auto* Choice = Tree.ConstructWidget<UDarkerForgeButton>();
                Choice->SetStyle(DarkerUI::ButtonStyle(false, bCurrent));
                Choice->SetIsEnabled(Def.bCanInfuse && !bCurrent && bLearned && Tier >= Rule.Tier && bCanPayInfusion);
                auto* Labels = Tree.ConstructWidget<UVerticalBox>();
                CastChecked<UButtonSlot>(Choice->AddChild(Labels))->SetPadding(FMargin(8,6));
                Labels->AddChild(DarkerUI::Text(Tree, DarkerUI::InfusionName(Id), 14, DarkerUI::InfusionColor(Id)));
                Labels->AddChild(DarkerUI::Text(Tree, !Def.bCanInfuse ? TEXT("专属") : bCurrent ? TEXT("当前")
                    : !bLearned ? TEXT("缺砥石") : FString::Printf(TEXT("Lv%d"), Rule.Tier), 11, DarkerUI::Muted));
                if (!bLearned) DarkerUI::SetTooltip(Tree, *Choice, DarkerItems::Name(Rule.Whetblade));
                Choice->BindRecipe(FSimpleDelegate::CreateWeakLambda(this, [this, Id] { ApplyInfusion(Id); }));
                Infusions->AddChildToHorizontalBox(Choice)->SetPadding(FMargin(0,0,6,0));
            }
            Paragraph(*WeaponPreview, Def.bCanInfuse
                ? FString::Printf(TEXT("每次质变消耗 %d 铁矿与 %d 金币。"), DarkerCrafting::InfusionOreCost, DarkerCrafting::InfusionGoldCost)
                : TEXT("追忆神兵保留固有属性，无法质变。"));
            if (Level)
            {
                const int32 Gold = DarkerCrafting::UpgradeGoldCost(*Level, Save.UnlockedWhetblades.Contains(TEXT("whetblade_somber")));
                const bool bStone = Cost(Level->Stone, Level->StoneCount);
                const bool bGold = Cost(TEXT("currency_gold"), Gold);
                if (Gold != Level->Gold) Paragraph(*WeaponCosts, TEXT("失色古砥石 · 金币费用 −25%"), DarkerUI::BrightGold);
                if (!bTierReady)
                    Paragraph(*WeaponCosts, FString::Printf(TEXT("需营地 Lv%d · 当前 Lv%d"), Level->Tier, Tier), DarkerUI::Crimson);
                SetLabel(*WeaponCommit, FString::Printf(TEXT("强化至 +%d"), Next.UpgradeLevel));
                WeaponCommit->SetIsEnabled(bTierReady && bStone && bGold);
                Shown(*WeaponCommit, true);
            }
        }
        else Paragraph(*WeaponPreview, TEXT("将武器带入营地后即可强化。"));

        for (auto Id : {TEXT("whetblade_iron"), TEXT("whetblade_blood"), TEXT("whetblade_frost"), TEXT("whetblade_somber")})
            if (!Save.UnlockedWhetblades.Contains(Id))
                if (const auto* Entry = FindOwned(Inventory, Id))
                {
                    SelectedSacrifice = Entry->Item.InstanceId;
                    Shown(*WhetbladeCommit, true);
                    SetLabel(*WhetbladeCommit, TEXT("献祭砥石 · ") + DarkerItems::Name(Id));
                    break;
                }
        return;
    }

    Heading(*WeaponList, TEXT("首领神兵"));
    const auto Blueprints = DarkerCrafting::BossBlueprints();
    const auto* Blueprint = Algo::FindBy(Blueprints, SelectedBlueprint, &FDarkerBossBlueprint::Weapon);
    if (!Blueprint) Blueprint = &Blueprints[0];
    SelectedBlueprint = Blueprint->Weapon;
    for (const auto& Entry : Blueprints)
    {
        const bool bUnlocked = Save.UnlockedBossBlueprints.Contains(Entry.Weapon);
        ListEntry(Entry.Weapon, DarkerItems::Name(Entry.Weapon), bUnlocked ? TEXT("已永久解锁") : TEXT("图纸锁定"),
            Entry.Weapon == SelectedBlueprint, FSimpleDelegate::CreateWeakLambda(this, [this, Id = Entry.Weapon]
            {
                SelectedBlueprint = Id;
                WeaponFeedback->SetText(FText::GetEmpty());
                UpdateWeaponPage();
            }));
    }
    const auto& Def = *DarkerItems::Find(Blueprint->Weapon);
    const auto Weapon = DarkerItems::Create(Def.ItemId);
    const bool bUnlocked = Save.UnlockedBossBlueprints.Contains(Def.ItemId);
    PreviewTitle(Weapon, Def.Description);
    StatLines(Weapon, nullptr);
    WeaponPreview->AddChild(DarkerUI::FiligreeDivider(Tree, 24));
    Heading(*WeaponPreview, TEXT("专属战技 [Q] ") + Def.SkillName);
    Paragraph(*WeaponPreview, BossAffix(Def), DarkerUI::BrightGold);

    if (bUnlocked)
    {
        Heading(*WeaponCosts, TEXT("重铸耗材 · 永久图纸"));
        const bool bStone = Cost(Blueprint->Stone, Blueprint->StoneCount);
        const bool bOre = Cost(TEXT("mat_iron_ore"), Blueprint->Ore);
        const bool bGold = Cost(TEXT("currency_gold"), Blueprint->Gold);
        RecastCommit->SetIsEnabled(bStone && bOre && bGold);
        Shown(*RecastCommit, true);
    }
    else
    {
        Heading(*WeaponCosts, TEXT("献祭首领追忆"));
        WeaponCosts->AddChild(DarkerUI::ItemIconTile(Tree, Blueprint->Remembrance, 56));
        Paragraph(*WeaponCosts, DarkerItems::Name(Blueprint->Remembrance) + TEXT(" ×1"), DarkerUI::PaleGold);
        Paragraph(*WeaponCosts, TEXT("献祭后获得首把神兵，并永久解锁重铸图纸。"));
        if (const auto* Entry = FindOwned(Inventory, Blueprint->Remembrance))
            SelectedSacrifice = Entry->Item.InstanceId;
        RemembranceCommit->SetIsEnabled(SelectedSacrifice.IsValid());
        Shown(*RemembranceCommit, true);
    }
}

void UDarkerStationPanelWidget::ShowWeaponFeedback(bool bSuccess, const FString& Message)
{
    WeaponFeedback->SetText(FText::FromString(Message));
    WeaponFeedback->SetColorAndOpacity(bSuccess ? DarkerUI::PaleGold : DarkerUI::Crimson);
    UpdateTier();
    UpdateWeaponPage();
}

void UDarkerStationPanelWidget::CommitWeaponUpgrade()
{
    FString Error;
    const bool bDone = Controller()->GetGameInstance<UDarkerGameInstance>()->UpgradeItem(SelectedWeapon, Error);
    ShowWeaponFeedback(bDone, bDone ? TEXT("强化成功。") : Error);
}

void UDarkerStationPanelWidget::ApplyInfusion(EDarkerInfusion Infusion)
{
    FString Error;
    const bool bDone = Controller()->GetGameInstance<UDarkerGameInstance>()->InfuseItem(SelectedWeapon, Infusion, Error);
    ShowWeaponFeedback(bDone, bDone ? TEXT("已质变为") + DarkerUI::InfusionName(Infusion) + TEXT("。") : Error);
}

void UDarkerStationPanelWidget::SacrificeWhetblade()
{
    FString Error;
    const bool bDone = Controller()->GetGameInstance<UDarkerGameInstance>()->SacrificeWhetblade(SelectedSacrifice, Error);
    ShowWeaponFeedback(bDone, bDone ? TEXT("砥石已永久解锁。") : Error);
}

void UDarkerStationPanelWidget::SacrificeRemembrance()
{
    FString Error;
    const bool bDone = Controller()->GetGameInstance<UDarkerGameInstance>()->SacrificeRemembrance(SelectedSacrifice, Error);
    ShowWeaponFeedback(bDone, bDone ? TEXT("已获得神兵并永久解锁图纸。") : Error);
}

void UDarkerStationPanelWidget::RecastBossWeapon()
{
    FString Error;
    const bool bDone = Controller()->GetGameInstance<UDarkerGameInstance>()->RecastBossWeapon(SelectedBlueprint, Error);
    ShowWeaponFeedback(bDone, bDone ? TEXT("追忆神兵已重铸。") : Error);
}

#include "UI/DarkerBestiaryWidget.h"
#include "UI/DarkerStationPanelWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/Texture2D.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Monsters/MonsterDefinition.h"

TConstArrayView<FDarkerRegionUI> DarkerRegions()
{
    static const FDarkerRegionUI Regions[] = {
        {EDarkerMap::DepthsBelow, TEXT("幽暗地牢"), TEXT("DEPTHS BELOW"), TEXT("T1"),
            TEXT("/Game/Hideout/UI/Expedition/map_depths.map_depths"), TEXT("出血 · 墓廊守卫"),
            ECombatStatus::Bleed, {TEXT("whetblade_iron"), TEXT("rem_tomb_knight"), TEXT("reliquary_iron"), TEXT("tali_curved_counter")}},
        {EDarkerMap::ChurchVillage, TEXT("山地教堂村庄"), TEXT("CHURCH VILLAGE"), TEXT("T2"),
            TEXT("/Game/Hideout/UI/Expedition/map_village.map_village"), TEXT("出血 · 猩红腐败"),
            ECombatStatus::Bleed, {TEXT("whetblade_blood"), TEXT("rem_blood_prelate"), TEXT("boss_blood_mask"), TEXT("tali_blood_exult")}},
        {EDarkerMap::Multistory, TEXT("多层地牢"), TEXT("MULTISTORY DUNGEON"), TEXT("T2–T3"),
            TEXT("/Game/Hideout/UI/Expedition/map_multistory.map_multistory"), TEXT("冻伤 · 寒霜秘库"),
            ECombatStatus::Frostbite, {TEXT("whetblade_frost"), TEXT("rem_ghost_king"), TEXT("reliquary_silver"), TEXT("tali_greatshield")}},
        {EDarkerMap::Prison, TEXT("暗黑监狱"), TEXT("DARK PRISON"), TEXT("T3"),
            TEXT("/Game/Hideout/UI/Expedition/map_prison.map_prison"), TEXT("猩红腐败 · 腐化囚徒"),
            ECombatStatus::ScarletRot, {TEXT("whetblade_somber"), TEXT("rem_cave_troll"), TEXT("stone_3"), TEXT("reliquary_gold")}},
    };
    return MakeArrayView(Regions);
}

namespace
{
UWidget* Portrait(UWidgetTree& Tree, FName Id, float Size)
{
    static const TMap<FName, FName> Images = {
        {TEXT("m_skeleton"), TEXT("elite_crypt_warden")},
        {TEXT("m_shield_guard"), TEXT("boss_tomb_knight")},
        {TEXT("m_crossbow"), TEXT("elite_crypt_warden")},
        {TEXT("m_crypt_warden"), TEXT("elite_crypt_warden")},
        {TEXT("b_tomb_knight"), TEXT("boss_tomb_knight")},
        {TEXT("m_raider"), TEXT("elite_executioner")},
        {TEXT("m_blood_zealot"), TEXT("boss_blood_prelate")},
        {TEXT("m_plague_hound"), TEXT("elite_executioner")},
        {TEXT("m_executioner"), TEXT("elite_executioner")},
        {TEXT("b_blood_prelate"), TEXT("boss_blood_prelate")},
        {TEXT("m_heavy_axe"), TEXT("elite_bladehand")},
        {TEXT("m_frost_lancer"), TEXT("boss_ghost_king")},
        {TEXT("m_banshee"), TEXT("mob_banshee")},
        {TEXT("m_bladehand"), TEXT("elite_bladehand")},
        {TEXT("b_ghost_king"), TEXT("boss_ghost_king")},
        {TEXT("m_jailer"), TEXT("elite_cyclops")},
        {TEXT("m_rot_prisoner"), TEXT("mob_lich")},
        {TEXT("m_hellhound"), TEXT("boss_cave_troll")},
        {TEXT("m_cyclops"), TEXT("elite_cyclops")},
        {TEXT("b_cave_troll"), TEXT("boss_cave_troll")},
    };
    const auto* Name = Images.Find(Id);
    auto* Icon = Tree.ConstructWidget<UImage>();
    if (Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/Hideout/UI/Portraits/%s.%s"), *Name->ToString(), *Name->ToString());
        if (auto* Texture = LoadObject<UTexture2D>(nullptr, *Path))
        {
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.ImageSize = FVector2D(Size, Size);
            Icon->SetBrush(Brush);
        }
    }
    Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Icon;
}

FLinearColor RankColor(EMonsterRank Rank)
{
    return Rank == EMonsterRank::Boss ? DarkerUI::BrightGold
        : Rank == EMonsterRank::Elite ? DarkerUI::Hex(0x9b7ec4) : DarkerUI::Muted;
}

const TCHAR* RankName(EMonsterRank Rank)
{
    return Rank == EMonsterRank::Boss ? TEXT("区域首领") : Rank == EMonsterRank::Elite ? TEXT("精英") : TEXT("普通");
}
}

void UDarkerBestiaryWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto& Tree = *WidgetTree;
    auto* Rows = MakePanel(1500, 890);
    auto* Header = Tree.ConstructWidget<UHorizontalBox>();
    Rows->AddChild(Header);
    auto* Title = Tree.ConstructWidget<UVerticalBox>();
    Title->AddChild(DarkerUI::DisplayText(Tree, TEXT("暗 域 图 鉴"), 26, DarkerUI::PaleGold));
    Title->AddChild(DarkerUI::Text(Tree, TEXT("BESTIARY  ·  20 MONSTERS"), 11, DarkerUI::Muted));
    Header->AddChildToHorizontalBox(Title)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    for (const auto& Region : DarkerRegions())
    {
        auto* Button = Tree.ConstructWidget<UDarkerForgeButton>(UDarkerForgeButton::StaticClass(),
            FName(*FString::Printf(TEXT("M8BestiaryMap_%d"), static_cast<int32>(Region.Map))));
        Button->AddChild(DarkerUI::Text(Tree, FString::Printf(TEXT("%s  %s"), Region.Title, Region.Tier), 14, DarkerUI::PaleGold));
        CastChecked<UButtonSlot>(Button->GetChildAt(0)->Slot)->SetPadding(FMargin(12,8));
        Button->BindRecipe(FSimpleDelegate::CreateWeakLambda(this, [this, Map = Region.Map] { SelectMap(Map); }));
        auto* LayoutSlot = Header->AddChildToHorizontalBox(Button);
        LayoutSlot->SetVerticalAlignment(VAlign_Center);
        LayoutSlot->SetPadding(FMargin(0,0,8,0));
        Tabs.Add(Button);
    }
    auto* CloseButton = DarkerUI::Button(Tree, TEXT("关闭 (Esc)"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerBestiaryWidget::Close);
    Header->AddChildToHorizontalBox(CloseButton)->SetVerticalAlignment(VAlign_Center);

    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(Tree, 20))->SetPadding(FMargin(0,9,0,12));
    auto* Body = Tree.ConstructWidget<UHorizontalBox>();
    Rows->AddChild(Body);
    auto* ListBox = Tree.ConstructWidget<USizeBox>();
    ListBox->SetWidthOverride(420);
    ListBox->SetHeightOverride(686);
    Body->AddChildToHorizontalBox(ListBox)->SetPadding(FMargin(0,0,28,0));
    List = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("M8MonsterList"));
    ListBox->AddChild(List);
    auto* Frame = DarkerUI::InsetPanel(Tree, FMargin(26,22));
    Body->AddChildToHorizontalBox(Frame)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Dossier = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("M8MonsterDossier"));
    Frame->AddChild(Dossier);
    SelectMap(EDarkerMap::DepthsBelow);
}

void UDarkerBestiaryWidget::SelectMap(EDarkerMap Map)
{
    const auto Ids = UMonsterDefinition::RegionalIds(Map);
    if (Ids.IsEmpty()) return;
    auto& Tree = *WidgetTree;
    List->ClearChildren();
    Monsters.Reset();
    Choices.Reset();
    const auto Regions = DarkerRegions();
    for (int32 Index = 0; Index < Regions.Num(); ++Index)
        Tabs[Index]->SetStyle(DarkerUI::ButtonStyle(false, Regions[Index].Map == Map));

    for (const FName Id : Ids)
    {
        auto* Monster = UMonsterDefinition::CreateNative(this, Id, false);
        const int32 Index = Monsters.Add(Monster);
        auto* Button = Tree.ConstructWidget<UDarkerForgeButton>();
        auto* Row = Tree.ConstructWidget<UHorizontalBox>();
        auto* ButtonSlot = CastChecked<UButtonSlot>(Button->AddChild(Row));
        Row->AddChildToHorizontalBox(Portrait(Tree, Monster->Id, 48))->SetPadding(FMargin(0,0,12,0));
        auto* Labels = Tree.ConstructWidget<UVerticalBox>();
        Row->AddChildToHorizontalBox(Labels)->SetVerticalAlignment(VAlign_Center);
        ButtonSlot->SetPadding(FMargin(16,12));
        ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
        Labels->AddChild(DarkerUI::Text(Tree, RankName(Monster->Rank), 12, RankColor(Monster->Rank)));
        Labels->AddChild(DarkerUI::DisplayText(Tree, Monster->DisplayName.ToString(), 18, DarkerUI::Ink));
        Labels->AddChild(DarkerUI::Text(Tree, Monster->EnglishName.ToString(), 11, DarkerUI::Muted));
        Button->BindRecipe(FSimpleDelegate::CreateWeakLambda(this, [this, Index] { SelectMonster(Index); }));
        List->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,0,0,9));
        Choices.Add(Button);
    }
    SelectMonster(0);
}

void UDarkerBestiaryWidget::SelectMonster(int32 Index)
{
    if (!Monsters.IsValidIndex(Index)) return;
    auto& Tree = *WidgetTree;
    const auto& Monster = *Monsters[Index];
    for (int32 Choice = 0; Choice < Choices.Num(); ++Choice)
        Choices[Choice]->SetStyle(DarkerUI::ButtonStyle(false, Choice == Index));
    Dossier->ClearChildren();

    auto* BannerSize = Tree.ConstructWidget<USizeBox>();
    BannerSize->SetHeightOverride(204);
    Dossier->AddChildToVerticalBox(BannerSize)->SetPadding(FMargin(0,0,0,12));
    auto* Banner = DarkerUI::Frame(Tree, FMargin(1), DarkerUI::Hex(0x070605), DarkerUI::Hairline);
    BannerSize->AddChild(Banner);
    auto* BannerLayers = Tree.ConstructWidget<UOverlay>();
    BannerLayers->SetClipping(EWidgetClipping::ClipToBounds);
    Banner->AddChild(BannerLayers);
    auto* PortraitSlot = BannerLayers->AddChildToOverlay(Portrait(Tree, Monster.Id, 230));
    PortraitSlot->SetHorizontalAlignment(HAlign_Right);
    PortraitSlot->SetVerticalAlignment(VAlign_Center);
    PortraitSlot->SetPadding(FMargin(0,0,28,0));
    auto* Heading = Tree.ConstructWidget<UVerticalBox>();
    auto* HeadingSlot = BannerLayers->AddChildToOverlay(Heading);
    HeadingSlot->SetHorizontalAlignment(HAlign_Left);
    HeadingSlot->SetVerticalAlignment(VAlign_Bottom);
    HeadingSlot->SetPadding(FMargin(18,0,18,15));
    Heading->AddChild(DarkerUI::Text(Tree, RankName(Monster.Rank), 13, RankColor(Monster.Rank)));
    Heading->AddChildToVerticalBox(DarkerUI::DisplayText(Tree, Monster.DisplayName.ToString(), 30, DarkerUI::PaleGold))
        ->SetPadding(FMargin(0,4,0,2));
    Heading->AddChild(DarkerUI::Text(Tree, Monster.EnglishName.ToString(), 12, DarkerUI::Muted));

    auto* Metrics = Tree.ConstructWidget<UHorizontalBox>();
    Dossier->AddChildToVerticalBox(Metrics)->SetPadding(FMargin(0,0,0,16));
    auto Metric = [&](const TCHAR* Name, const FString& Value, FLinearColor Color, bool bLast = false)
    {
        auto* Card = DarkerUI::Frame(Tree, FMargin(13,10), DarkerUI::Obsidian, DarkerUI::Hairline);
        auto* Content = Tree.ConstructWidget<UVerticalBox>();
        Card->AddChild(Content);
        auto* LayoutSlot = Metrics->AddChildToHorizontalBox(Card);
        LayoutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        LayoutSlot->SetPadding(FMargin(0,0,bLast ? 0 : 10,0));
        Content->AddChild(DarkerUI::Text(Tree, Name, 12, DarkerUI::Muted));
        Content->AddChild(DarkerUI::DisplayText(Tree, Value, 19, Color));
    };
    Metric(TEXT("生命值 · HP"), FString::Printf(TEXT("%.0f"), Monster.MaxHP), DarkerUI::PaleGold);
    Metric(TEXT("韧性破防阈值"), FString::Printf(TEXT("%.0f"), Monster.MaxPoise), DarkerUI::PaleGold);
    Metric(TEXT("招牌异常"), Monster.StatusThreatText.ToString(), DarkerUI::StatusColor(Monster.StatusType), true);

    auto Section = [&](const TCHAR* Title, const FText& Value)
    {
        if (Value.IsEmpty()) return;
        Dossier->AddChild(DarkerUI::DisplayText(Tree, Title, 16, DarkerUI::BrightGold));
        auto* Text = DarkerUI::Text(Tree, Value.ToString(), 15);
        Text->SetAutoWrapText(true);
        Dossier->AddChildToVerticalBox(Text)->SetPadding(FMargin(0,4,0,14));
    };
    Section(TEXT("招式"), Monster.MovesetText);
    Section(TEXT("二阶段 · 机制变化"), Monster.Phase2Summary);
    Section(TEXT("弱点与反制"), Monster.WeaknessText);
    Dossier->AddChild(DarkerUI::DisplayText(Tree, TEXT("战利品"), 16, DarkerUI::BrightGold));
    auto* Drops = Tree.ConstructWidget<UUniformGridPanel>();
    Drops->SetSlotPadding(FMargin(0,0,8,6));
    int32 DropIndex = 0;
    Dossier->AddChildToVerticalBox(Drops)->SetPadding(FMargin(0,8,0,0));
    for (const auto* Table : {&Monster.GuaranteedDrops, &Monster.AdditionalDrops})
        for (const auto& Drop : *Table)
        {
            const auto* Item = DarkerItems::Find(Drop.Item);
            if (!Item) continue;
            auto* Card = DarkerUI::InsetPanel(Tree, FMargin(6,8));
            auto* Contents = Tree.ConstructWidget<UHorizontalBox>();
            Card->AddChild(Contents);
            Contents->AddChildToHorizontalBox(DarkerUI::ItemIconTile(Tree, Drop.Item, 34))->SetPadding(FMargin(0,0,9,0));
            auto* Name = DarkerUI::Text(Tree, Item->DisplayName, 12, DarkerItems::RarityColor(Item->Rarity));
            Contents->AddChildToHorizontalBox(Name)->SetVerticalAlignment(VAlign_Center);
            DarkerUI::SetTooltip(Tree, *Card, Item->Description);
            auto* DropSlot = Drops->AddChildToUniformGrid(Card, DropIndex / 2, DropIndex % 2);
            DropSlot->SetHorizontalAlignment(HAlign_Fill);
            ++DropIndex;
        }
}

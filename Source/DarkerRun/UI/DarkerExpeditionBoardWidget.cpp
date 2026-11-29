#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Game/DarkerPlayerController.h"

namespace
{
struct FDestinationCard
{
    EDarkerMap Map;
    const TCHAR* Title;
    const TCHAR* Badge;
    const TCHAR* Lore;
    const TCHAR* Texture;
    bool bBossZone;
};

constexpr FDestinationCard Destinations[] = {
    {EDarkerMap::DepthsBelow, TEXT("幽暗地牢"), TEXT("T1 · 入门"), TEXT("石廊盾卫 · 铁封匣与基础矿料"), TEXT("/Game/Hideout/UI/T_DepthsBelow.T_DepthsBelow"), false},
    {EDarkerMap::ChurchVillage, TEXT("山地教堂村庄"), TEXT("T2 · 进阶"), TEXT("游荡匪徒 · 教堂祭坛封匣"), TEXT("/Game/Hideout/UI/T_ChurchVillage.T_ChurchVillage"), false},
    {EDarkerMap::Multistory, TEXT("多层地牢"), TEXT("T2–T3 · 精英"), TEXT("重装斧手 · 上层银封匣"), TEXT("/Game/Hideout/UI/T_Multistory.T_Multistory"), false},
    {EDarkerMap::Prison, TEXT("暗黑监狱"), TEXT("T3 · BOSS 高危"), TEXT("洞穴巨魔 Boss · 银封匣与巨魔断牙"), TEXT("/Game/Hideout/UI/T_Prison.T_Prison"), true},
};
}

void UDarkerExpeditionBoardWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Rows = MakePanel(960.f);

    Rows->AddChildToVerticalBox(DarkerUI::HeaderBanner(*WidgetTree, TEXT("探  险  出  击"), 28.f, DarkerUI::BrightGold))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 14.f))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

    auto* Grid = WidgetTree->ConstructWidget<UGridPanel>();
    Grid->SetColumnFill(0, 1.f);
    Grid->SetColumnFill(1, 1.f);
    Rows->AddChild(Grid);

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Destinations); ++Index)
    {
        const auto& Entry = Destinations[Index];
        const bool bOpen = DarkerMaps::IsOpen(Entry.Map);

        auto* Card = WidgetTree->ConstructWidget<UButton>();
        Card->SetStyle(DarkerUI::ButtonStyle(false));
        Card->SetIsEnabled(bOpen);
        auto* GridSlot = Grid->AddChildToGrid(Card, Index / 2, Index % 2);
        GridSlot->SetPadding(FMargin(7.f, 7.f));
        GridSlot->SetHorizontalAlignment(HAlign_Fill);
        GridSlot->SetVerticalAlignment(VAlign_Fill);

        auto* PreviewSize = WidgetTree->ConstructWidget<USizeBox>();
        PreviewSize->SetWidthOverride(426.f);
        PreviewSize->SetHeightOverride(226.f);
        PreviewSize->SetClipping(EWidgetClipping::ClipToBounds);
        auto* CardSlot = CastChecked<UButtonSlot>(Card->AddChild(PreviewSize));
        CardSlot->SetHorizontalAlignment(HAlign_Fill);
        CardSlot->SetVerticalAlignment(VAlign_Fill);
        CardSlot->SetPadding(FMargin(6.f));

        auto* Stack = WidgetTree->ConstructWidget<UOverlay>();
        PreviewSize->AddChild(Stack);

        // Layer 0: Full-bleed live map portrait
        auto* Picture = WidgetTree->ConstructWidget<UImage>();
        Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (Entry.Texture)
        {
            if (auto* Texture = Cast<UTexture2D>(FSoftObjectPath(Entry.Texture).TryLoad()))
            {
#if WITH_EDITOR
                Texture->BlockOnAnyAsyncBuild();
#endif
                Texture->WaitForStreaming();
                Picture->SetBrushFromTexture(Texture, true);
            }
            else
                Picture->SetColorAndOpacity(FLinearColor(0.06f, 0.055f, 0.05f));
        }
        auto* Framing = WidgetTree->ConstructWidget<UScaleBox>();
        Framing->SetStretch(EStretch::ScaleToFill);
        Framing->AddChild(Picture);
        auto* PicSlot = Stack->AddChildToOverlay(Framing);
        PicSlot->SetHorizontalAlignment(HAlign_Fill);
        PicSlot->SetVerticalAlignment(VAlign_Fill);

        // Layer 1: Bottom-up smoky cinematic scrim
        auto* Scrim = WidgetTree->ConstructWidget<UImage>();
        Scrim->SetBrush(DarkerUI::ImageBrush(TEXT("T_UI_Card_Scrim")));
        Scrim->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* ScrimSlot = Stack->AddChildToOverlay(Scrim);
        ScrimSlot->SetHorizontalAlignment(HAlign_Fill);
        ScrimSlot->SetVerticalAlignment(VAlign_Fill);

        // Layer 2: Top-left engraved danger crest badge
        auto* BadgeFrame = DarkerUI::InsetPanel(*WidgetTree, FMargin(10.f, 4.f),
            Entry.bBossZone ? FLinearColor(0.85f, 0.32f, 0.28f, 0.95f) : FLinearColor(0.95f, 0.88f, 0.76f, 0.95f));
        auto* BadgeLabel = DarkerUI::DisplayText(*WidgetTree, Entry.Badge, 12.f,
            Entry.bBossZone ? FLinearColor(1.f, 0.78f, 0.62f) : DarkerUI::BrightGold);
        BadgeFrame->AddChild(BadgeLabel);
        auto* BadgeSlot = Stack->AddChildToOverlay(BadgeFrame);
        BadgeSlot->SetHorizontalAlignment(HAlign_Left);
        BadgeSlot->SetVerticalAlignment(VAlign_Top);
        BadgeSlot->SetPadding(FMargin(10.f, 10.f, 0.f, 0.f));

        // Layer 3: Bottom-left classical serif title & lore subtitle
        auto* Caption = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* TitleText = DarkerUI::DisplayText(*WidgetTree, Entry.Title, 22.f, DarkerUI::Ink);
        auto* LoreText = DarkerUI::Text(*WidgetTree, bOpen ? Entry.Lore : TEXT("区域封锁 · 敬请期待"), 13.f,
            Entry.bBossZone ? DarkerUI::BrightGold : DarkerUI::Gold);
        Caption->AddChild(TitleText);
        Caption->AddChildToVerticalBox(LoreText)->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
        auto* CapSlot = Stack->AddChildToOverlay(Caption);
        CapSlot->SetHorizontalAlignment(HAlign_Left);
        CapSlot->SetVerticalAlignment(VAlign_Bottom);
        CapSlot->SetPadding(FMargin(14.f, 0.f, 14.f, 12.f));

        if (Entry.Map == EDarkerMap::DepthsBelow)
        {
            Card->Rename(TEXT("DepthsCard"));
            DepthsCard = Card;
            Card->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::SelectDepths);
        }
        else if (Entry.Map == EDarkerMap::ChurchVillage)
        {
            Card->Rename(TEXT("VillageCard"));
            VillageCard = Card;
            Card->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::SelectVillage);
        }
        else if (Entry.Map == EDarkerMap::Multistory)
        {
            Card->Rename(TEXT("MultistoryCard"));
            MultistoryCard = Card;
            Card->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::SelectMultistory);
        }
        else
        {
            Card->Rename(TEXT("PrisonCard"));
            PrisonCard = Card;
            Card->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::SelectPrison);
        }
    }

    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 12.f))
        ->SetPadding(FMargin(0.f, 12.f, 0.f, 10.f));

    auto* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChild(Footer);
    auto* FootHint = DarkerUI::Text(*WidgetTree, TEXT("选定目的地后点击出发  ·  阵亡将失去随身装备，仅保安全袋内物品"), 13.f, DarkerUI::Muted);
    auto* HintSlot = Footer->AddChildToHorizontalBox(FootHint);
    HintSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    HintSlot->SetVerticalAlignment(VAlign_Center);

    auto* CloseButton = DarkerUI::Button(*WidgetTree, TEXT("返回营地 (Esc)"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::Close);
    Footer->AddChildToHorizontalBox(CloseButton)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));

    DepartButton = DarkerUI::Button(*WidgetTree, TEXT("踏入暗域"), true);
    DepartButton->Rename(TEXT("DepartButton"));
    DepartButton->SetIsEnabled(false);
    DepartButton->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::Depart);
    Footer->AddChild(DepartButton);
}

void UDarkerExpeditionBoardWidget::Select(EDarkerMap Map)
{
    if (!DarkerMaps::IsOpen(Map))
        return;
    Selection = Map;
    auto StyleFor = [Map](EDarkerMap Target)
    {
        return DarkerUI::ButtonStyle(Map == Target, Map == Target);
    };
    DepthsCard->SetStyle(StyleFor(EDarkerMap::DepthsBelow));
    VillageCard->SetStyle(StyleFor(EDarkerMap::ChurchVillage));
    MultistoryCard->SetStyle(StyleFor(EDarkerMap::Multistory));
    PrisonCard->SetStyle(StyleFor(EDarkerMap::Prison));
    DepartButton->SetIsEnabled(true);
    UE_LOG(LogTemp, Display, TEXT("M1 selected %s"), *DarkerMaps::Package(Map).ToString());
}

void UDarkerExpeditionBoardWidget::SelectDepths() { Select(EDarkerMap::DepthsBelow); }
void UDarkerExpeditionBoardWidget::SelectVillage() { Select(EDarkerMap::ChurchVillage); }
void UDarkerExpeditionBoardWidget::SelectMultistory() { Select(EDarkerMap::Multistory); }
void UDarkerExpeditionBoardWidget::SelectPrison() { Select(EDarkerMap::Prison); }
void UDarkerExpeditionBoardWidget::Depart() { Controller()->Depart(Selection); }

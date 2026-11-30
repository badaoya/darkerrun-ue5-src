#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerUIStyle.h"
#include "UI/DarkerBestiaryWidget.h"
#include "Monsters/MonsterDefinition.h"
#include "Components/WrapBox.h"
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

void UDarkerExpeditionBoardWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Rows = MakePanel(1540.f);

    Rows->AddChildToVerticalBox(DarkerUI::HeaderBanner(*WidgetTree, TEXT("探  险  出  击"), 28.f, DarkerUI::BrightGold))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    auto* Subtitle = DarkerUI::Text(*WidgetTree, TEXT("EXPEDITION BOARD  ·  FOUR REGIONS"), 12, DarkerUI::Muted);
    Subtitle->SetJustification(ETextJustify::Center);
    Rows->AddChild(Subtitle);
    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 14.f))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

    auto* Grid = WidgetTree->ConstructWidget<UGridPanel>();
    for (int32 Column = 0; Column < 4; ++Column) Grid->SetColumnFill(Column, 1.f);
    Rows->AddChild(Grid);

    const auto Regions = DarkerRegions();
    for (int32 Index = 0; Index < Regions.Num(); ++Index)
    {
        const auto& Entry = Regions[Index];
        const bool bOpen = DarkerMaps::IsOpen(Entry.Map);

        auto* Card = WidgetTree->ConstructWidget<UButton>();
        Card->SetStyle(DarkerUI::ButtonStyle(false));
        Card->SetIsEnabled(bOpen);
        auto* GridSlot = Grid->AddChildToGrid(Card, 0, Index);
        GridSlot->SetPadding(FMargin(11,8));
        GridSlot->SetHorizontalAlignment(HAlign_Fill);
        GridSlot->SetVerticalAlignment(VAlign_Fill);

        auto* PreviewSize = WidgetTree->ConstructWidget<USizeBox>();
        PreviewSize->SetWidthOverride(345.f);
        PreviewSize->SetHeightOverride(540.f);
        PreviewSize->SetClipping(EWidgetClipping::ClipToBounds);
        auto* CardSlot = CastChecked<UButtonSlot>(Card->AddChild(PreviewSize));
        CardSlot->SetHorizontalAlignment(HAlign_Fill);
        CardSlot->SetVerticalAlignment(VAlign_Fill);
        CardSlot->SetPadding(FMargin(1.f));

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

        auto* Caption = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* CapSlot = Stack->AddChildToOverlay(Caption);
        CapSlot->SetHorizontalAlignment(HAlign_Fill);
        CapSlot->SetVerticalAlignment(VAlign_Bottom);
        CapSlot->SetPadding(FMargin(17,0,17,20));

        auto* Badge = DarkerUI::Frame(*WidgetTree, FMargin(8,3), DarkerUI::Iron, DarkerUI::Gold);
        Badge->AddChild(DarkerUI::Text(*WidgetTree, Entry.Tier, 11, DarkerUI::BrightGold));
        auto* BadgeSlot = Caption->AddChildToVerticalBox(Badge);
        BadgeSlot->SetHorizontalAlignment(HAlign_Left);
        BadgeSlot->SetPadding(FMargin(0,0,0,8));
        Caption->AddChild(DarkerUI::DisplayText(*WidgetTree, Entry.Title, 24, DarkerUI::PaleGold));
        Caption->AddChild(DarkerUI::Text(*WidgetTree, Entry.English, 11, DarkerUI::Muted));

        const auto MonsterIds = UMonsterDefinition::RegionalIds(Entry.Map);
        if (!MonsterIds.IsEmpty())
        {
            const auto* Boss = UMonsterDefinition::CreateNative(this, MonsterIds[0], false);
            Caption->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree,
                TEXT("首领  ·  ") + Boss->DisplayName.ToString(), 14, DarkerUI::BrightGold))
                ->SetPadding(FMargin(0,14,0,3));
        }
        Caption->AddChild(DarkerUI::Text(*WidgetTree, Entry.Threat, 13, DarkerUI::StatusColor(Entry.Status)));
        auto* Drops = WidgetTree->ConstructWidget<UWrapBox>();
        auto* DropArea = WidgetTree->ConstructWidget<USizeBox>();
        DropArea->SetHeightOverride(47);
        auto* DropSlot = Caption->AddChildToVerticalBox(DropArea);
        DropSlot->SetPadding(FMargin(0,12,0,0));
        DropArea->AddChild(Drops);
        Drops->SetInnerSlotPadding({5,5});
        for (FName Id : Entry.KeyDrops)
        {
            const auto* Def = DarkerItems::Find(Id);
            if (!Def) continue;
            auto* Chip = DarkerUI::Frame(*WidgetTree, FMargin(5,2), DarkerUI::Iron, DarkerUI::Hairline);
            Chip->AddChild(DarkerUI::Text(*WidgetTree, Def->DisplayName, 11, DarkerItems::RarityColor(Def->Rarity)));
            Drops->AddChildToWrapBox(Chip);
        }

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

    auto* Bestiary = DarkerUI::Button(*WidgetTree, TEXT("查阅暗域图鉴"));
    Bestiary->Rename(TEXT("M8OpenBestiary"));
    Bestiary->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::OpenBestiary);
    Footer->AddChildToHorizontalBox(Bestiary)->SetPadding(FMargin(0,0,10,0));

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

void UDarkerExpeditionBoardWidget::OpenBestiary() { Controller()->OpenBestiary(Selection); }

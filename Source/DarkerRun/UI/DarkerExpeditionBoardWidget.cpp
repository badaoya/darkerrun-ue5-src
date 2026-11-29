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
    const TCHAR* Rank;
    const TCHAR* Texture;
};
constexpr FDestinationCard Destinations[] = {
    {EDarkerMap::DepthsBelow, TEXT("幽暗地牢"), TEXT("T1 推荐"), TEXT("/Game/Hideout/UI/T_DepthsBelow.T_DepthsBelow")},
    {EDarkerMap::ChurchVillage, TEXT("山地教堂村庄"), TEXT("T2 推荐"), TEXT("/Game/Hideout/UI/T_ChurchVillage.T_ChurchVillage")},
    {EDarkerMap::Multistory, TEXT("多层地牢"), TEXT("T2–T3"), TEXT("/Game/Hideout/UI/T_Multistory.T_Multistory")},
    {EDarkerMap::Prison, TEXT("暗黑监狱"), TEXT("T3 高危"), TEXT("/Game/Hideout/UI/T_Prison.T_Prison")},
};
}

void UDarkerExpeditionBoardWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* Rows = MakePanel(880);
    auto* Heading = DarkerUI::Text(*WidgetTree, TEXT("探险出击板"), 32, DarkerUI::Gold);
    auto* TitlePlate = DarkerUI::Frame(*WidgetTree, FMargin(11, 5), FLinearColor(.075f, .050f, .031f, .95f));
    TitlePlate->AddChild(Heading);
    Rows->AddChildToVerticalBox(TitlePlate)->SetPadding(FMargin(5, 0, 5, 13));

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
        GridSlot->SetPadding(FMargin(5, 5));
        GridSlot->SetHorizontalAlignment(HAlign_Fill);
        GridSlot->SetVerticalAlignment(VAlign_Fill);

        auto* Body = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* CardSlot = CastChecked<UButtonSlot>(Card->AddChild(Body));
        CardSlot->SetHorizontalAlignment(HAlign_Fill);
        CardSlot->SetPadding(FMargin(6));

        auto* Preview = WidgetTree->ConstructWidget<USizeBox>();
        Preview->SetWidthOverride(391.f);
        Preview->SetHeightOverride(219.f);
        Preview->SetClipping(EWidgetClipping::ClipToBounds);
        if (Entry.Texture)
        {
            auto* Picture = WidgetTree->ConstructWidget<UImage>();
            // The editor import script creates these textures from GPU captures of the playable maps.
            if (auto* Texture = Cast<UTexture2D>(FSoftObjectPath(Entry.Texture).TryLoad()))
            {
#if WITH_EDITOR
                Texture->BlockOnAnyAsyncBuild();
#endif
                Texture->WaitForStreaming();
                Picture->SetBrushFromTexture(Texture, true);
            }
            else
                Picture->SetColorAndOpacity(FLinearColor(.06f, .055f, .05f));
            auto* Framing = WidgetTree->ConstructWidget<UScaleBox>();
            Framing->SetStretch(EStretch::ScaleToFill);
            Framing->AddChild(Picture);
            Preview->AddChild(Framing);
        }
        else
        {
            auto* Seal = DarkerUI::Frame(*WidgetTree, FMargin(0), FLinearColor(.030f, .030f, .033f),
                FLinearColor(.095f, .092f, .090f));
            Seal->SetHorizontalAlignment(HAlign_Center);
            Seal->SetVerticalAlignment(VAlign_Center);
            Seal->AddChild(DarkerUI::Text(*WidgetTree, TEXT("封锁"), 19, DarkerUI::Ink));
            Preview->AddChild(Seal);
        }
        Body->AddChild(Preview);
        auto* Caption = WidgetTree->ConstructWidget<UVerticalBox>();
        Body->AddChildToVerticalBox(Caption)->SetPadding(FMargin(7, 7, 7, 6));
        Caption->AddChild(DarkerUI::Text(*WidgetTree, Entry.Title, 20));
        const FString Status = FString::Printf(TEXT("%s  ·  %s"), Entry.Rank, bOpen ? TEXT("可出击") : TEXT("M4 即将开放"));
        Caption->AddChild(DarkerUI::Text(*WidgetTree, Status, 14, bOpen ? DarkerUI::Gold : DarkerUI::Ink));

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

    auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
    auto* ActionsSlot = Rows->AddChildToVerticalBox(Actions);
    ActionsSlot->SetPadding(FMargin(5, 16, 5, 0));
    ActionsSlot->SetHorizontalAlignment(HAlign_Right);
    auto* CloseButton = DarkerUI::Button(*WidgetTree, TEXT("关闭 (Esc)"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::Close);
    Actions->AddChildToHorizontalBox(CloseButton)->SetPadding(FMargin(0, 0, 9, 0));
    DepartButton = DarkerUI::Button(*WidgetTree, TEXT("出发探险"), true);
    DepartButton->Rename(TEXT("DepartButton"));
    DepartButton->SetIsEnabled(false);
    DepartButton->OnClicked.AddDynamic(this, &UDarkerExpeditionBoardWidget::Depart);
    Actions->AddChild(DepartButton);
}

void UDarkerExpeditionBoardWidget::Select(EDarkerMap Map)
{
    if (!DarkerMaps::IsOpen(Map))
        return;
    Selection = Map;
    DepthsCard->SetStyle(DarkerUI::ButtonStyle(false, Map == EDarkerMap::DepthsBelow));
    VillageCard->SetStyle(DarkerUI::ButtonStyle(false, Map == EDarkerMap::ChurchVillage));
    MultistoryCard->SetStyle(DarkerUI::ButtonStyle(false, Map == EDarkerMap::Multistory));
    PrisonCard->SetStyle(DarkerUI::ButtonStyle(false, Map == EDarkerMap::Prison));
    DepartButton->SetIsEnabled(true);
    UE_LOG(LogTemp, Display, TEXT("M1 selected %s"), *DarkerMaps::Package(Map).ToString());
}

void UDarkerExpeditionBoardWidget::SelectDepths() { Select(EDarkerMap::DepthsBelow); }
void UDarkerExpeditionBoardWidget::SelectVillage() { Select(EDarkerMap::ChurchVillage); }
void UDarkerExpeditionBoardWidget::SelectMultistory() { Select(EDarkerMap::Multistory); }
void UDarkerExpeditionBoardWidget::SelectPrison() { Select(EDarkerMap::Prison); }
void UDarkerExpeditionBoardWidget::Depart() { Controller()->Depart(Selection); }

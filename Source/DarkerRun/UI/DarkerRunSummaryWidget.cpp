#include "UI/DarkerRunSummaryWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/DarkerSaveGame.h"
#include "Game/DarkerPlayerController.h"

void UDarkerRunSummaryWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    const auto& Receipt = Controller()->GetGameInstance<UDarkerGameInstance>()->GetProgress().LastReceipt;
    const bool bVictory = Receipt.Result == EDarkerReturn::Victory;
    auto* Rows = MakePanel(bVictory ? 880.f : 980.f);

    Rows->AddChildToVerticalBox(DarkerUI::HeaderBanner(*WidgetTree,
        bVictory ? TEXT("撤  离  成  功") : TEXT("陨 落 失 物"), 46.f,
        bVictory ? DarkerUI::BrightGold : DarkerUI::Crimson))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

    auto* RunMeta = DarkerUI::Text(*WidgetTree,
        bVictory ? TEXT("EXTRACTED") : TEXT("YOU DIED"), 12.f, DarkerUI::Muted);
    RunMeta->SetJustification(ETextJustify::Center);
    Rows->AddChildToVerticalBox(RunMeta)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 14.f))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

    auto* Limit = WidgetTree->ConstructWidget<USizeBox>();
    Limit->SetMaxDesiredHeight(420.f);
    Rows->AddChild(Limit);
    auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    Limit->AddChild(Scroll);
    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Scroll->AddChild(Columns);

    auto AddItemList = [&](const TCHAR* Title, const TArray<FDarkerItemInstance>& Items, FLinearColor Accent, bool bLast)
    {
        auto* Card = DarkerUI::InsetPanel(*WidgetTree, FMargin(16.f, 14.f));
        auto* Slot = Columns->AddChildToHorizontalBox(Card);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetPadding(FMargin(0.f, 0.f, bLast ? 0.f : 12.f, 0.f));

        auto* Contents = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->AddChild(Contents);
        Contents->AddChildToVerticalBox(DarkerUI::DisplayText(*WidgetTree, Title, 18.f, Accent))
            ->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

        if (Items.IsEmpty())
        {
            Contents->AddChild(DarkerUI::Text(*WidgetTree, TEXT("无"), 15.f, DarkerUI::Muted));
            return;
        }
        TMap<FName, int32> Counts;
        for (const auto& Item : Items)
            Counts.FindOrAdd(Item.ItemId) += Item.StackCount;
        Counts.KeySort(FNameLexicalLess());

        for (const auto& Pair : Counts)
        {
            const auto* Def = DarkerItems::Find(Pair.Key);
            const FLinearColor Rarity = Def ? DarkerItems::RarityColor(Def->Rarity) : DarkerUI::Ink;
            auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
            auto* RowSlot = Contents->AddChildToVerticalBox(Row);
            RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

            Row->AddChildToHorizontalBox(DarkerUI::ItemIconTile(*WidgetTree, Pair.Key, 40.f, true))
                ->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));

            auto* NameLabel = DarkerUI::DisplayText(*WidgetTree, DarkerItems::Name(Pair.Key), 15.f, Rarity);
            auto* NameSlot = Row->AddChildToHorizontalBox(NameLabel);
            NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            NameSlot->SetVerticalAlignment(VAlign_Center);

            auto* QtyLabel = DarkerUI::DisplayText(*WidgetTree, FString::Printf(TEXT("× %d"), Pair.Value), 15.f, DarkerUI::Ink);
            auto* QtySlot = Row->AddChildToHorizontalBox(QtyLabel);
            QtySlot->SetVerticalAlignment(VAlign_Center);
        }
    };

    if (bVictory)
    {
        AddItemList(TEXT("带回战利品"), Receipt.BroughtBack, DarkerUI::BrightGold, true);
        auto* SummaryRibbon = DarkerUI::RibbonFrame(*WidgetTree, FMargin(20.f, 8.f));
        auto* SummaryBox = WidgetTree->ConstructWidget<UVerticalBox>();
        SummaryRibbon->AddChild(SummaryBox);
        auto* Totals = DarkerUI::DisplayText(*WidgetTree, FString::Printf(TEXT("整封匣  %d    ◆    总估值  %d 金"),
            Receipt.SealedCount, Receipt.TotalValue), 18.f, DarkerUI::BrightGold);
        Totals->SetJustification(ETextJustify::Center);
        SummaryBox->AddChild(Totals);
        if (Receipt.SealedCount > 0)
        {
            auto* Tip = DarkerUI::Text(*WidgetTree, TEXT("在营地仓库选中整封匣开启，可完整保留稀有铭纹与珍宝"), 13.f, DarkerUI::Ink);
            Tip->SetJustification(ETextJustify::Center);
            SummaryBox->AddChildToVerticalBox(Tip)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
        }
        if (Receipt.BackpackRemainder > 0)
        {
            auto* Rem = DarkerUI::Text(*WidgetTree, FString::Printf(TEXT("仓库已满，%d 堆物品暂留在普通背包中"),
                Receipt.BackpackRemainder), 13.f, DarkerUI::Muted);
            Rem->SetJustification(ETextJustify::Center);
            SummaryBox->AddChildToVerticalBox(Rem)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
        }
        Rows->AddChildToVerticalBox(SummaryRibbon)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    }
    else
    {
        AddItemList(TEXT("丢失装备与战利品"), Receipt.Lost, DarkerUI::Crimson, false);
        AddItemList(TEXT("安全袋保住的物品"), Receipt.Protected, DarkerUI::BrightGold, true);
    }

    Status = DarkerUI::Text(*WidgetTree, TEXT(""), 14.f, DarkerUI::Crimson);
    Rows->AddChildToVerticalBox(Status)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

    auto* Button = DarkerUI::Button(*WidgetTree, bVictory ? TEXT("确认回营") : TEXT("魂归营地"), true);
    Button->Rename(TEXT("M2SummaryConfirm"));
    Button->OnClicked.AddDynamic(this, &UDarkerRunSummaryWidget::Confirm);
    auto* ConfirmSlot = Rows->AddChildToVerticalBox(Button);
    ConfirmSlot->SetHorizontalAlignment(HAlign_Right);
    ConfirmSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
}

void UDarkerRunSummaryWidget::Confirm()
{
    FString Error;
    if (!Controller()->AcknowledgeSummary(Error))
        Status->SetText(FText::FromString(Error));
}

FReply UDarkerRunSummaryWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape)
    {
        Confirm();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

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

namespace
{
FString Describe(const TArray<FDarkerItemInstance>& Items)
{
    if (Items.IsEmpty())
        return TEXT("无");
    TMap<FName, int32> Counts;
    for (const auto& Item : Items)
        Counts.FindOrAdd(Item.ItemId) += Item.StackCount;
    Counts.KeySort(FNameLexicalLess());
    TArray<FString> Lines;
    for (const auto& Count : Counts)
        Lines.Add(FString::Printf(TEXT("%s   ×%d"), *DarkerItems::Name(Count.Key), Count.Value));
    return FString::Join(Lines, TEXT("\n"));
}
}

void UDarkerRunSummaryWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    const auto& Receipt = Controller()->GetGameInstance<UDarkerGameInstance>()->GetProgress().LastReceipt;
    const bool bVictory = Receipt.Result == EDarkerReturn::Victory;
    auto* Rows = MakePanel(690.f);
    Rows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, bVictory ? TEXT("撤离结算卡") : TEXT("阵亡损失结算卡"), 32,
        bVictory ? DarkerUI::Gold : FLinearColor(.72f,.22f,.15f)))
        ->SetPadding(FMargin(0,0,0,7));
    Rows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, FString::Printf(TEXT("RunID  %s"), *Receipt.RunId.ToString()), 13, DarkerUI::Muted))
        ->SetPadding(FMargin(0,0,0,13));

    auto* Limit = WidgetTree->ConstructWidget<USizeBox>();
    Limit->SetMaxDesiredHeight(430.f);
    Rows->AddChild(Limit);
    auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    Limit->AddChild(Scroll);
    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Scroll->AddChild(Columns);

    auto List = [&](const TCHAR* Title, const TArray<FDarkerItemInstance>& Items, FLinearColor Accent)
    {
        auto* Card = DarkerUI::Frame(*WidgetTree, FMargin(15,12), FLinearColor(.095f,.064f,.039f), Accent);
        auto* Slot = Columns->AddChildToHorizontalBox(Card);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetPadding(FMargin(0,0,8,0));
        auto* Contents = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->AddChild(Contents);
        Contents->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, Title, 20, Accent))->SetPadding(FMargin(0,0,0,8));
        Contents->AddChild(DarkerUI::Text(*WidgetTree, Describe(Items), 17));
    };
    if (bVictory)
    {
        List(TEXT("带回物品"), Receipt.BroughtBack, DarkerUI::Gold);
        Rows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, FString::Printf(TEXT("整封匣 %d   ·   总价值 %d"),
            Receipt.SealedCount, Receipt.TotalValue), 19, DarkerUI::Gold))->SetPadding(FMargin(0,12,0,0));
        if (Receipt.SealedCount > 0)
            Rows->AddChild(DarkerUI::Text(*WidgetTree, TEXT("在营地选中整封匣开启，可保留铭纹与珍宝。"), 15));
        if (Receipt.BackpackRemainder > 0)
            Rows->AddChild(DarkerUI::Text(*WidgetTree, FString::Printf(TEXT("仓库空间不足，%d 个物品堆留在普通背包。"),
                Receipt.BackpackRemainder), 15));
    }
    else
    {
        List(TEXT("丢失装备与战利品"), Receipt.Lost, FLinearColor(.68f,.24f,.18f));
        List(TEXT("安全袋保住的物品"), Receipt.Protected, DarkerUI::Gold);
    }

    Status = DarkerUI::Text(*WidgetTree, TEXT(""), 15, DarkerUI::Gold);
    Rows->AddChild(Status);
    auto* Button = DarkerUI::Button(*WidgetTree, TEXT("确认回营"), true);
    Button->Rename(TEXT("M2SummaryConfirm"));
    Button->OnClicked.AddDynamic(this, &UDarkerRunSummaryWidget::Confirm);
    auto* ConfirmSlot = Rows->AddChildToVerticalBox(Button);
    ConfirmSlot->SetHorizontalAlignment(HAlign_Right);
    ConfirmSlot->SetPadding(FMargin(0,12,0,0));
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

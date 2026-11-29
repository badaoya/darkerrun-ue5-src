#include "UI/DarkerModalWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Game/DarkerPlayerController.h"

UVerticalBox* UDarkerModalWidget::MakePanel(float Width)
{
    SetIsFocusable(true);
    auto* Root = WidgetTree->ConstructWidget<UOverlay>();
    WidgetTree->RootWidget = Root;
    auto* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(FLinearColor(.006f, .004f, .003f, .69f));
    auto* ShadeSlot = Root->AddChildToOverlay(Shade);
    ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
    ShadeSlot->SetVerticalAlignment(VAlign_Fill);

    auto* Size = WidgetTree->ConstructWidget<USizeBox>();
    Size->SetWidthOverride(Width);
    auto* CenterSlot = Root->AddChildToOverlay(Size);
    CenterSlot->SetHorizontalAlignment(HAlign_Center);
    CenterSlot->SetVerticalAlignment(VAlign_Center);
    auto* Border = DarkerUI::Frame(*WidgetTree, FMargin(25, 22), FLinearColor(.030f, .026f, .024f, .99f));
    Size->AddChild(Border);
    auto* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
    Border->AddChild(Rows);
    return Rows;
}

ADarkerPlayerController* UDarkerModalWidget::Controller() const
{
    return GetOwningPlayer<ADarkerPlayerController>();
}

void UDarkerModalWidget::Close()
{
    if (auto* Player = Controller())
        Player->ClosePanel();
}

FReply UDarkerModalWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape)
    {
        Close();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

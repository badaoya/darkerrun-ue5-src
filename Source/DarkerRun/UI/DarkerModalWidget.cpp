#include "UI/DarkerModalWidget.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Components/VerticalBox.h"
#include "Game/DarkerPlayerController.h"

UVerticalBox* UDarkerModalWidget::MakePanel(float Width, float MinHeight)
{
    SetIsFocusable(true);
    auto* Root = WidgetTree->ConstructWidget<UOverlay>();
    WidgetTree->RootWidget = Root;

    auto* Vignette = DarkerUI::Frame(*WidgetTree, FMargin(0), DarkerUI::Hex(0x040303, 173), FLinearColor::Transparent);
    auto* ShadeSlot = Root->AddChildToOverlay(Vignette);
    ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
    ShadeSlot->SetVerticalAlignment(VAlign_Fill);

    auto* Size = WidgetTree->ConstructWidget<USizeBox>();
    Size->SetWidthOverride(Width);
    Size->SetMinDesiredHeight(MinHeight);
    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    Scale->AddChild(Size);
    auto* CenterSlot = Root->AddChildToOverlay(Scale);
    CenterSlot->SetHorizontalAlignment(HAlign_Fill);
    CenterSlot->SetVerticalAlignment(VAlign_Fill);
    CenterSlot->SetPadding(FMargin(18.f));

    auto* Border = DarkerUI::ObsidianPanel(*WidgetTree, FMargin(28.f, 22.f));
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

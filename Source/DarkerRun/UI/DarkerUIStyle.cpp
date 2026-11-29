#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

namespace DarkerUI
{
const FLinearColor Iron(.055f, .055f, .070f, .88f);
const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(0xC8, 0xA2, 0x5A));
const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(0xEF, 0xE7, 0xD6));
const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(0xA6, 0x9D, 0x8E));
const FLinearColor Health = FLinearColor::FromSRGBColor(FColor(0x9E, 0x2A, 0x2B));
const FLinearColor Stamina = FLinearColor::FromSRGBColor(FColor(0xC9, 0x97, 0x3E));

FSlateFontInfo Font(float Size)
{
    static const FString ChineseFont = []()
    {
#if PLATFORM_WINDOWS
        const FString Windows = FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"));
        for (const TCHAR* File : {TEXT("msyh.ttc"), TEXT("simhei.ttf"), TEXT("simsun.ttc")})
        {
            const FString Path = Windows / TEXT("Fonts") / File;
            if (IFileManager::Get().FileExists(*Path))
            {
                UE_LOG(LogTemp, Display, TEXT("DarkerRun UI font: %s"), *Path);
                return Path;
            }
        }
#endif
        const FString Fallback = FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf");
        if (IFileManager::Get().FileExists(*Fallback))
        {
            UE_LOG(LogTemp, Display, TEXT("DarkerRun UI font: %s"), *Fallback);
            return Fallback;
        }
        UE_LOG(LogTemp, Error, TEXT("DarkerRun UI: no supported Chinese font found"));
        return FString();
    }();
    if (!ChineseFont.IsEmpty())
        return FSlateFontInfo(ChineseFont, Size);
    return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
}

UTextBlock* Text(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetText(FText::FromString(Label));
    Widget->SetFont(Font(Size));
    Widget->SetColorAndOpacity(FSlateColor(Color));
    return Widget;
}

UBorder* Frame(UWidgetTree& Tree, FMargin Padding, FLinearColor Fill, FLinearColor Outline, float Radius)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(FSlateRoundedBoxBrush(Fill, Radius, Outline, 1.5f));
    Widget->SetPadding(Padding);
    return Widget;
}

FButtonStyle ButtonStyle(bool bPrimary, bool bSelected)
{
    const FLinearColor Dark(.034f, .027f, .022f, .98f);
    const FLinearColor Base = bPrimary ? Gold : (bSelected ? FLinearColor(.19f, .117f, .047f) : Dark);
    const FLinearColor Hover = bPrimary ? Ink : FLinearColor(.29f, .177f, .072f);
    return FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(Base, 3.f, bSelected ? Ink : Gold, bSelected ? 2.f : 1.5f))
        .SetHovered(FSlateRoundedBoxBrush(Hover, 3.f, Ink, 2.f))
        .SetPressed(FSlateRoundedBoxBrush(Base * .75f, 3.f, Gold, 2.f))
        .SetDisabled(FSlateRoundedBoxBrush(bPrimary ? FLinearColor(.26f, .21f, .14f, .85f) : Dark, 3.f, Muted * .55f, 1.5f))
        .SetNormalPadding(FMargin(1)).SetPressedPadding(FMargin(1));
}

UButton* Button(UWidgetTree& Tree, const FString& Label, bool bPrimary)
{
    auto* Widget = Tree.ConstructWidget<UButton>();
    Widget->SetStyle(ButtonStyle(bPrimary));
    auto* LabelWidget = Text(Tree, Label, 16, bPrimary ? FLinearColor(.026f, .017f, .01f) : Ink);
    auto* Slot = CastChecked<UButtonSlot>(Widget->AddChild(LabelWidget));
    Slot->SetPadding(FMargin(23, 10));
    Slot->SetHorizontalAlignment(HAlign_Center);
    Slot->SetVerticalAlignment(VAlign_Center);
    return Widget;
}

FProgressBarStyle BarStyle(FLinearColor Fill)
{
    return FProgressBarStyle()
        .SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(.017f, .014f, .015f), 2.f))
        .SetFillImage(FSlateRoundedBoxBrush(Fill, 2.f));
}

FString TierName(int32 Tier)
{
    switch (Tier)
    {
    case 2: return TEXT("Lv2 石砌铁匠铺");
    case 3: return TEXT("Lv3 秘铸密室");
    default: return TEXT("Lv1 简陋营地");
    }
}

FString Pouch(FIntPoint Dimensions)
{
    return FString::Printf(TEXT("安全袋 %d×%d"), Dimensions.X, Dimensions.Y);
}
}

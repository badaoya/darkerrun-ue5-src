#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

class UBorder;
class UButton;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;
class UWidgetTree;

namespace DarkerUI
{
    extern const FLinearColor Obsidian;
    extern const FLinearColor Iron;
    extern const FLinearColor Gold;
    extern const FLinearColor BrightGold;
    extern const FLinearColor Ink;
    extern const FLinearColor Muted;
    extern const FLinearColor Health;
    extern const FLinearColor Stamina;
    extern const FLinearColor Crimson;

    FSlateFontInfo DisplayFont(float Size);
    FSlateFontInfo BodyFont(float Size);
    UTexture2D* LoadThemeTexture(const TCHAR* Name);
    FSlateBrush BoxBrush(const TCHAR* TextureName, float Margin = 0.20f, FLinearColor Tint = FLinearColor::White);
    FSlateBrush ImageBrush(const TCHAR* TextureName, FVector2D Size = FVector2D::ZeroVector, FLinearColor Tint = FLinearColor::White);

    UTextBlock* DisplayText(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color = Gold);
    UTextBlock* Text(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color = Ink);
    UBorder* ObsidianPanel(UWidgetTree& Tree, FMargin Padding = FMargin(28.f, 24.f));
    UBorder* InsetPanel(UWidgetTree& Tree, FMargin Padding = FMargin(14.f, 12.f), FLinearColor Tint = FLinearColor::White);
    UBorder* RibbonFrame(UWidgetTree& Tree, FMargin Padding = FMargin(28.f, 8.f), FLinearColor Tint = FLinearColor::White);
    UBorder* Frame(UWidgetTree& Tree, FMargin Padding, FLinearColor Fill = Iron,
        FLinearColor Outline = Gold, float Radius = 4.f);
    UWidget* FiligreeDivider(UWidgetTree& Tree, float Height = 16.f);
    UWidget* HeaderBanner(UWidgetTree& Tree, const FString& TitleText, float FontSize = 28.f, FLinearColor Color = Gold);
    UWidget* ItemIconTile(UWidgetTree& Tree, FName ItemId, float SizePx, bool bShowRarityFrame = true);

    FButtonStyle ButtonStyle(bool bPrimary, bool bSelected = false, bool bDanger = false);
    UButton* Button(UWidgetTree& Tree, const FString& Label, bool bPrimary = false, bool bDanger = false);
    FProgressBarStyle BarStyle(FLinearColor Fill);
    FProgressBarStyle TexturedBarStyle(const TCHAR* FillTextureName);

    FString TierName(int32 Tier);
    FString Pouch(FIntPoint Dimensions);
}

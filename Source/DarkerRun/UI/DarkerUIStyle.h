#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

class UBorder;
class UButton;
class UTextBlock;
class UWidgetTree;

namespace DarkerUI
{
    extern const FLinearColor Iron;
    extern const FLinearColor Gold;
    extern const FLinearColor Ink;
    extern const FLinearColor Muted;
    extern const FLinearColor Health;
    extern const FLinearColor Stamina;

    UTextBlock* Text(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color = Ink);
    UBorder* Frame(UWidgetTree& Tree, FMargin Padding, FLinearColor Fill = Iron,
        FLinearColor Outline = Gold, float Radius = 4.f);
    UButton* Button(UWidgetTree& Tree, const FString& Label, bool bPrimary = false);
    FButtonStyle ButtonStyle(bool bPrimary, bool bSelected = false);
    FProgressBarStyle BarStyle(FLinearColor Fill);
    FString TierName(int32 Tier);
    FString Pouch(FIntPoint Dimensions);
}

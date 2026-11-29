#include "UI/DarkerUIStyle.h"
#include "Items/DarkerItemCatalog.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"

namespace DarkerUI
{
const FLinearColor Obsidian = FLinearColor::FromSRGBColor(FColor(0x0B, 0x0A, 0x0C, 0xEE));
const FLinearColor Iron = FLinearColor::FromSRGBColor(FColor(0x16, 0x14, 0x18, 0xE6));
const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(0xD4, 0xAF, 0x6A));
const FLinearColor BrightGold = FLinearColor::FromSRGBColor(FColor(0xF2, 0xD6, 0x94));
const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(0xEF, 0xE5, 0xCE));
const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(0x9E, 0x92, 0x7E));
const FLinearColor Health = FLinearColor::FromSRGBColor(FColor(0xB8, 0x29, 0x2F));
const FLinearColor Stamina = FLinearColor::FromSRGBColor(FColor(0xD4, 0x95, 0x35));
const FLinearColor Crimson = FLinearColor::FromSRGBColor(FColor(0xC8, 0x3A, 0x32));

namespace
{
FString ResolveFont(std::initializer_list<const TCHAR*> Candidates)
{
#if PLATFORM_WINDOWS
    const FString Windows = FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"));
    for (const TCHAR* File : Candidates)
    {
        const FString Path = Windows / TEXT("Fonts") / File;
        if (IFileManager::Get().FileExists(*Path))
            return Path;
    }
#endif
    const FString Fallback = FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf");
    if (IFileManager::Get().FileExists(*Fallback))
        return Fallback;
    return FString();
}

TMap<FName, TStrongObjectPtr<UTexture2D>>& ThemeCache()
{
    static TMap<FName, TStrongObjectPtr<UTexture2D>> Cache;
    return Cache;
}
}

FSlateFontInfo DisplayFont(float Size)
{
    static const FString Path = []
    {
        const FString Resolved = ResolveFont({
            TEXT("STZHONGS.TTF"),
            TEXT("STSONG.TTF"),
            TEXT("Noto Sans SC Bold (TrueType).otf"),
            TEXT("msyhbd.ttc"),
            TEXT("msyh.ttc")
        });
        UE_LOG(LogTemp, Display, TEXT("DarkerRun UI font: %s"), Resolved.IsEmpty() ? TEXT("CoreStyle") : *Resolved);
        return Resolved;
    }();
    if (!Path.IsEmpty())
        return FSlateFontInfo(Path, Size);
    return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
}

FSlateFontInfo BodyFont(float Size)
{
    static const FString Path = ResolveFont({
        TEXT("Noto Sans SC Medium (TrueType).otf"),
        TEXT("STZHONGS.TTF"),
        TEXT("msyh.ttc"),
        TEXT("simhei.ttf")
    });
    if (!Path.IsEmpty())
        return FSlateFontInfo(Path, Size);
    return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
}

UTexture2D* LoadThemeTexture(const TCHAR* Name)
{
    if (!Name || !*Name)
        return nullptr;
    const FName Key(Name);
    if (auto* Found = ThemeCache().Find(Key))
    {
        if (Found->IsValid())
            return Found->Get();
    }
    const FString AssetPath = FString::Printf(TEXT("/Game/Hideout/UI/Theme/%s.%s"), Name, Name);
    if (auto* Texture = Cast<UTexture2D>(FSoftObjectPath(AssetPath).TryLoad()))
    {
#if WITH_EDITOR
        Texture->BlockOnAnyAsyncBuild();
#endif
        Texture->WaitForStreaming();
        ThemeCache().Add(Key, TStrongObjectPtr<UTexture2D>(Texture));
        return Texture;
    }
    return nullptr;
}

FSlateBrush BoxBrush(const TCHAR* TextureName, float Margin, FLinearColor Tint)
{
    if (UTexture2D* Texture = LoadThemeTexture(TextureName))
    {
        FSlateBrush Brush;
        Brush.SetResourceObject(Texture);
        Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
        Brush.DrawAs = ESlateBrushDrawType::Box;
        Brush.Margin = FMargin(Margin);
        Brush.TintColor = FSlateColor(Tint);
        return Brush;
    }
    return FSlateRoundedBoxBrush(Obsidian, 4.f, Gold, 1.5f);
}

FSlateBrush ImageBrush(const TCHAR* TextureName, FVector2D Size, FLinearColor Tint)
{
    if (UTexture2D* Texture = LoadThemeTexture(TextureName))
    {
        FSlateBrush Brush;
        Brush.SetResourceObject(Texture);
        Brush.ImageSize = Size.IsNearlyZero() ? FVector2D(Texture->GetSizeX(), Texture->GetSizeY()) : Size;
        Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.TintColor = FSlateColor(Tint);
        return Brush;
    }
    return FSlateRoundedBoxBrush(Tint, 2.f);
}

UTextBlock* DisplayText(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetText(FText::FromString(Label));
    Widget->SetFont(DisplayFont(Size));
    Widget->SetColorAndOpacity(FSlateColor(Color));
    Widget->SetShadowOffset(FVector2D(1.5f, 2.0f));
    Widget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.90f));
    return Widget;
}

UTextBlock* Text(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetText(FText::FromString(Label));
    Widget->SetFont(BodyFont(Size));
    Widget->SetColorAndOpacity(FSlateColor(Color));
    Widget->SetShadowOffset(FVector2D(1.0f, 1.4f));
    Widget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.80f));
    return Widget;
}

UBorder* ObsidianPanel(UWidgetTree& Tree, FMargin Padding)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(BoxBrush(TEXT("T_UI_Panel_Obsidian"), 0.16f));
    Widget->SetPadding(Padding);
    return Widget;
}

UBorder* InsetPanel(UWidgetTree& Tree, FMargin Padding, FLinearColor Tint)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(BoxBrush(TEXT("T_UI_Panel_Inset"), 0.20f, Tint));
    Widget->SetPadding(Padding);
    return Widget;
}

UBorder* RibbonFrame(UWidgetTree& Tree, FMargin Padding, FLinearColor Tint)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(ImageBrush(TEXT("T_UI_Ribbon_Fade"), FVector2D::ZeroVector, Tint));
    Widget->SetPadding(Padding);
    return Widget;
}

UBorder* Frame(UWidgetTree& Tree, FMargin Padding, FLinearColor Fill, FLinearColor Outline, float Radius)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(FSlateRoundedBoxBrush(Fill, Radius, Outline, 1.5f));
    Widget->SetPadding(Padding);
    return Widget;
}

UWidget* FiligreeDivider(UWidgetTree& Tree, float Height)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetHeightOverride(Height);
    auto* Img = Tree.ConstructWidget<UImage>();
    Img->SetBrush(ImageBrush(TEXT("T_UI_Divider_Filigree")));
    Img->SetVisibility(ESlateVisibility::HitTestInvisible);
    Box->AddChild(Img);
    return Box;
}

UWidget* HeaderBanner(UWidgetTree& Tree, const FString& TitleText, float FontSize, FLinearColor Color)
{
    auto* Banner = Tree.ConstructWidget<UBorder>();
    Banner->SetBrush(ImageBrush(TEXT("T_UI_Header_Banner")));
    Banner->SetPadding(FMargin(28.f, 9.f));
    Banner->SetHorizontalAlignment(HAlign_Center);
    Banner->SetVerticalAlignment(VAlign_Center);
    auto* Label = DisplayText(Tree, TitleText, FontSize, Color);
    Label->SetJustification(ETextJustify::Center);
    Banner->AddChild(Label);
    return Banner;
}

UWidget* ItemIconTile(UWidgetTree& Tree, FName ItemId, float SizePx, bool bShowRarityFrame)
{
    const auto* Def = DarkerItems::Find(ItemId);
    auto* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetWidthOverride(SizePx);
    Box->SetHeightOverride(SizePx);

    auto* Root = Tree.ConstructWidget<UOverlay>();
    Box->AddChild(Root);

    if (bShowRarityFrame)
    {
        const FLinearColor Rarity = Def ? DarkerItems::RarityColor(Def->Rarity) : Muted;
        auto* Back = Tree.ConstructWidget<UBorder>();
        Back->SetBrush(ImageBrush(TEXT("T_UI_Tile_Glow"), FVector2D(SizePx, SizePx), Rarity * 0.80f));
        auto* BackSlot = Root->AddChildToOverlay(Back);
        BackSlot->SetHorizontalAlignment(HAlign_Fill);
        BackSlot->SetVerticalAlignment(VAlign_Fill);
    }

    if (Def)
    {
        const FName CacheKey(*FString::Printf(TEXT("ItemIcon_%s"), *ItemId.ToString()));
        UTexture2D* Texture = nullptr;
        if (auto* Found = ThemeCache().Find(CacheKey))
            Texture = Found->Get();
        if (!Texture)
        {
            Texture = Def->Icon.LoadSynchronous();
            if (Texture)
            {
                Texture->SetForceMipLevelsToBeResident(300.f);
                Texture->WaitForStreaming();
                ThemeCache().Add(CacheKey, TStrongObjectPtr<UTexture2D>(Texture));
            }
        }
        if (Texture)
        {
            const float Inner = SizePx - (bShowRarityFrame ? 8.f : 0.f);
            const FVector2D Pixels(FMath::Max(1, Texture->GetSizeX()), FMath::Max(1, Texture->GetSizeY()));
            const FVector2D Draw = Pixels * FMath::Min(Inner / Pixels.X, Inner / Pixels.Y);
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.ImageSize = Draw;
            Brush.DrawAs = ESlateBrushDrawType::Image;
            auto* Img = Tree.ConstructWidget<UImage>();
            Img->SetVisibility(ESlateVisibility::HitTestInvisible);
            Img->SetBrush(Brush);
            auto* ImgSlot = Root->AddChildToOverlay(Img);
            ImgSlot->SetHorizontalAlignment(HAlign_Center);
            ImgSlot->SetVerticalAlignment(VAlign_Center);
        }
    }
    return Box;
}

FButtonStyle ButtonStyle(bool bPrimary, bool bSelected, bool bDanger)
{
    const TCHAR* NormalTex = bDanger ? TEXT("T_UI_Btn_Crimson_Normal")
        : (bPrimary ? TEXT("T_UI_Btn_Gold_Normal")
        : (bSelected ? TEXT("T_UI_Btn_Iron_Hover") : TEXT("T_UI_Btn_Iron_Normal")));
    const TCHAR* HoverTex = bDanger ? TEXT("T_UI_Btn_Crimson_Hover")
        : (bPrimary ? TEXT("T_UI_Btn_Gold_Hover") : TEXT("T_UI_Btn_Iron_Hover"));
    const TCHAR* PressedTex = bDanger ? TEXT("T_UI_Btn_Crimson_Normal")
        : (bPrimary ? TEXT("T_UI_Btn_Gold_Pressed") : TEXT("T_UI_Btn_Iron_Pressed"));
    const TCHAR* DisabledTex = bPrimary ? TEXT("T_UI_Btn_Gold_Pressed") : TEXT("T_UI_Btn_Iron_Pressed");
    const FLinearColor DisabledTint = bPrimary ? FLinearColor(0.58f, 0.52f, 0.44f, 0.78f)
        : FLinearColor(0.55f, 0.52f, 0.50f, 0.72f);

    return FButtonStyle()
        .SetNormal(BoxBrush(NormalTex, 0.16f))
        .SetHovered(BoxBrush(HoverTex, 0.16f))
        .SetPressed(BoxBrush(PressedTex, 0.16f))
        .SetDisabled(BoxBrush(DisabledTex, 0.16f, DisabledTint))
        .SetNormalPadding(FMargin(1.f))
        .SetPressedPadding(FMargin(1.f, 2.f, 1.f, 0.f));
}

UButton* Button(UWidgetTree& Tree, const FString& Label, bool bPrimary, bool bDanger)
{
    auto* Widget = Tree.ConstructWidget<UButton>();
    Widget->SetStyle(ButtonStyle(bPrimary, false, bDanger));
    const FLinearColor TextColor = bPrimary ? FLinearColor(0.06f, 0.04f, 0.02f) : Ink;
    auto* LabelWidget = DisplayText(Tree, Label, 15.f, TextColor);
    if (bPrimary)
    {
        LabelWidget->SetShadowOffset(FVector2D(0.5f, 1.f));
        LabelWidget->SetShadowColorAndOpacity(FLinearColor(1.f, 0.92f, 0.72f, 0.35f));
    }
    auto* Slot = CastChecked<UButtonSlot>(Widget->AddChild(LabelWidget));
    Slot->SetPadding(FMargin(22.f, 9.f));
    Slot->SetHorizontalAlignment(HAlign_Center);
    Slot->SetVerticalAlignment(VAlign_Center);
    return Widget;
}

FProgressBarStyle BarStyle(FLinearColor Fill)
{
    const bool bIsHealth = Fill.R > Fill.G * 1.6f;
    const bool bIsGold = Fill.R > 0.75f && Fill.G > 0.60f;
    return TexturedBarStyle(bIsHealth ? TEXT("T_UI_Bar_Fill_Health")
        : (bIsGold ? TEXT("T_UI_Bar_Fill_Gold") : TEXT("T_UI_Bar_Fill_Stamina")));
}

FProgressBarStyle TexturedBarStyle(const TCHAR* FillTextureName)
{
    FSlateBrush Empty;
    Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
    return FProgressBarStyle()
        .SetBackgroundImage(Empty)
        .SetFillImage(ImageBrush(FillTextureName));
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

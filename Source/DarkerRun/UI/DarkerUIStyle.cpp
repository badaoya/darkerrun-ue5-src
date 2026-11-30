#include "UI/DarkerUIStyle.h"
#include "Items/DarkerItemCatalog.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateColorBrush.h"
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
FLinearColor Hex(uint32 RGB, uint8 Alpha)
{
    return FLinearColor::FromSRGBColor(FColor((RGB >> 16) & 255, (RGB >> 8) & 255, RGB & 255, Alpha));
}

const FLinearColor Obsidian = Hex(0x0a0908, 235);
const FLinearColor Iron = Hex(0x080706, 230);
const FLinearColor Gold = Hex(0x8a7448);
const FLinearColor BrightGold = Hex(0xc9b27a);
const FLinearColor PaleGold = Hex(0xe5d8b8);
const FLinearColor Hairline = Hex(0xc9b27a, 87);
const FLinearColor Ink = Hex(0xe6dfd1);
const FLinearColor Muted = Hex(0xa89f8f);
const FLinearColor Health = Hex(0xb3261e);
const FLinearColor DamageTrail = Hex(0xd6ba6b);
const FLinearColor Crimson = Hex(0xc44a3f);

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
    Widget->SetFont(DisplayFont(Size * .75f));
    Widget->SetColorAndOpacity(FSlateColor(Color));
    Widget->SetShadowOffset(FVector2D(1.5f, 2.0f));
    Widget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.90f));
    return Widget;
}

UTextBlock* Text(UWidgetTree& Tree, const FString& Label, float Size, FLinearColor Color)
{
    auto* Widget = Tree.ConstructWidget<UTextBlock>();
    Widget->SetText(FText::FromString(Label));
    Widget->SetFont(BodyFont(Size * .75f));
    Widget->SetColorAndOpacity(FSlateColor(Color));
    Widget->SetShadowOffset(FVector2D(1.0f, 1.4f));
    Widget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.80f));
    return Widget;
}

UBorder* ObsidianPanel(UWidgetTree& Tree, FMargin Padding)
{
    return Frame(Tree, Padding, Obsidian, Hairline);
}

UBorder* InsetPanel(UWidgetTree& Tree, FMargin Padding, FLinearColor Tint)
{
    return Frame(Tree, Padding, Iron * Tint, Hairline * Tint);
}

UBorder* RibbonFrame(UWidgetTree& Tree, FMargin Padding, FLinearColor Tint)
{
    return Frame(Tree, Padding, Hex(0x0a0908, 208) * Tint, Hairline * Tint);
}

UBorder* Frame(UWidgetTree& Tree, FMargin Padding, FLinearColor Fill, FLinearColor Outline, float Radius)
{
    auto* Widget = Tree.ConstructWidget<UBorder>();
    Widget->SetBrush(FSlateRoundedBoxBrush(Fill, Radius, Outline, 1.f));
    Widget->SetPadding(Padding);
    return Widget;
}

UWidget* FiligreeDivider(UWidgetTree& Tree, float Height)
{
    auto* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetHeightOverride(Height);
    auto* Overlay = Tree.ConstructWidget<UOverlay>();
    Box->AddChild(Overlay);
    auto* Line = Tree.ConstructWidget<USizeBox>();
    Line->SetHeightOverride(1.f);
    auto* Stroke = Tree.ConstructWidget<UImage>();
    Stroke->SetBrush(FSlateColorBrush(Hairline));
    Line->AddChild(Stroke);
    auto* LineSlot = Overlay->AddChildToOverlay(Line);
    LineSlot->SetHorizontalAlignment(HAlign_Fill);
    LineSlot->SetVerticalAlignment(VAlign_Center);
    auto* Mark = DisplayText(Tree, TEXT("◆"), 9.f, BrightGold);
    auto* MarkSlot = Overlay->AddChildToOverlay(Mark);
    MarkSlot->SetHorizontalAlignment(HAlign_Center);
    MarkSlot->SetVerticalAlignment(VAlign_Center);
    Box->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Box;
}

UWidget* HeaderBanner(UWidgetTree& Tree, const FString& TitleText, float FontSize, FLinearColor Color)
{
    auto* Label = DisplayText(Tree, TitleText, FontSize, Color);
    Label->SetJustification(ETextJustify::Center);
    return Label;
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
        Back->SetBrush(FSlateRoundedBoxBrush(Iron, 0.f, Rarity, 1.f));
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

FString InfusionName(EDarkerInfusion Infusion)
{
    static const TCHAR* Labels[] = {TEXT("标准"), TEXT("厚重"), TEXT("锋利"), TEXT("鲜血"), TEXT("寒冷")};
    return Labels[static_cast<int32>(Infusion)];
}

FLinearColor InfusionColor(EDarkerInfusion Infusion)
{
    static const uint32 Colors[] = {0xc8c2b4, 0xc0a480, 0x9eb8c3, 0xd15a55, 0x6eb3dc};
    return Hex(Colors[static_cast<int32>(Infusion)]);
}

FString StatusName(ECombatStatus Status)
{
    static const TCHAR* Labels[] = {TEXT("无"), TEXT("出血"), TEXT("冻伤"), TEXT("猩红腐败")};
    return Labels[static_cast<int32>(Status)];
}

FLinearColor StatusColor(ECombatStatus Status)
{
    static const uint32 Colors[] = {0xa89f8f, 0xb82d2a, 0x6eb3dc, 0xc46a38};
    return Hex(Colors[static_cast<int32>(Status)]);
}

FString Encumbrance(float Kg)
{
    return Kg < 14.f ? TEXT("轻载") : Kg > 24.f ? TEXT("沉重") : TEXT("适中");
}

FString ItemTitle(const FDarkerItemInstance& Item)
{
    FString Title = DarkerItems::Name(Item.ItemId);
    if (Item.Infusion != EDarkerInfusion::Standard)
        Title = InfusionName(Item.Infusion) + TEXT(" · ") + Title;
    if (Item.UpgradeLevel > 0)
        Title += FString::Printf(TEXT(" +%d"), Item.UpgradeLevel);
    return Title;
}

void SetTooltip(UWidgetTree& Tree, UWidget& Target, const FString& Message)
{
    if (Message.IsEmpty())
    {
        Target.SetToolTip(nullptr);
        return;
    }
    if (auto* Tip = Cast<UBorder>(Target.GetToolTip()))
    {
        CastChecked<UTextBlock>(Tip->GetContent())->SetText(FText::FromString(Message));
        return;
    }
    auto* Tip = Frame(Tree, FMargin(12,8), Obsidian, Gold);
    auto* Body = Text(Tree, Message, 13, Ink);
    Body->SetWrapTextAt(320);
    Tip->AddChild(Body);
    Target.SetToolTip(Tip);
}

void ItemBadges(UWidgetTree& Tree, UOverlay& Overlay, const FDarkerItemInstance& Item)
{
    auto AddBadge = [&](const FString& Label, FLinearColor Color, EHorizontalAlignment X, EVerticalAlignment Y)
    {
        auto* Back = Frame(Tree, FMargin(3.f, 0.f), Iron, Hairline);
        Back->AddChild(Text(Tree, Label, 10.f, Color));
        auto* Slot = Overlay.AddChildToOverlay(Back);
        Slot->SetHorizontalAlignment(X);
        Slot->SetVerticalAlignment(Y);
        Slot->SetPadding(FMargin(2.f));
    };
    if (Item.UpgradeLevel > 0)
        AddBadge(FString::Printf(TEXT("+%d"), Item.UpgradeLevel), PaleGold, HAlign_Right, VAlign_Top);
    if (Item.Infusion != EDarkerInfusion::Standard)
        AddBadge(InfusionName(Item.Infusion), InfusionColor(Item.Infusion), HAlign_Left, VAlign_Bottom);
    const auto* Definition = DarkerItems::Find(Item.ItemId);
    if (Item.StackCount > 1 || (Definition && Definition->MaxStack > 1))
        AddBadge(FString::FromInt(Item.StackCount), Ink, HAlign_Right, VAlign_Bottom);
}

FButtonStyle ButtonStyle(bool bPrimary, bool bSelected, bool bDanger)
{
    const FLinearColor Edge = bDanger ? Crimson : bSelected ? BrightGold : bPrimary ? Gold : Hairline;
    auto Brush = [](FLinearColor Fill, FLinearColor Outline) { return FSlateRoundedBoxBrush(Fill, 0.f, Outline, 1.f); };
    return FButtonStyle()
        .SetNormal(Brush(Hex(bSelected ? 0x292219 : bPrimary ? 0x201a11 : 0x0a0908, 235), Edge))
        .SetHovered(Brush(Hex(bDanger ? 0x391713 : 0x302719, 245), bDanger ? Crimson : BrightGold))
        .SetPressed(Brush(Hex(bDanger ? 0x461a17 : 0x382d1d), Edge))
        .SetDisabled(Brush(bSelected ? Hex(0x292219,235) : Iron, bSelected ? Gold : Hairline * .45f))
        .SetNormalPadding(FMargin(1.f))
        .SetPressedPadding(FMargin(1.f, 2.f, 1.f, 0.f));
}

UButton* Button(UWidgetTree& Tree, const FString& Label, bool bPrimary, bool bDanger)
{
    auto* Widget = Tree.ConstructWidget<UButton>();
    Widget->SetStyle(ButtonStyle(bPrimary, false, bDanger));
    auto* Slot = CastChecked<UButtonSlot>(Widget->AddChild(DisplayText(Tree, Label, 15.f, bPrimary ? PaleGold : Ink)));
    Slot->SetPadding(FMargin(16.f, 8.f));
    Slot->SetHorizontalAlignment(HAlign_Center);
    Slot->SetVerticalAlignment(VAlign_Center);
    return Widget;
}

FProgressBarStyle BarStyle(FLinearColor Fill)
{
    FSlateBrush Empty;
    Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
    return FProgressBarStyle().SetBackgroundImage(Empty).SetFillImage(FSlateRoundedBoxBrush(Fill, 0.f));
}

FString TierName(int32 Tier)
{
    switch (Tier)
    {
    case 2: return TEXT("Lv2 精钢锻室");
    case 3: return TEXT("Lv3 铭纹圣域");
    default: return TEXT("Lv1 石炉初燃");
    }
}

FString Pouch(FIntPoint Dimensions)
{
    return FString::Printf(TEXT("安全袋 %d×%d"), Dimensions.X, Dimensions.Y);
}
}

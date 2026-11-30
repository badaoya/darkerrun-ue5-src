#include "UI/DarkerInventoryScreenWidget.h"
#include "Items/DarkerCraftingCatalog.h"
#include "UI/DarkerUIStyle.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Game/DarkerPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
using K = EDarkerContainer;
constexpr int32 EquipmentColumns = 4;

FIntPoint VisualCell(K Kind, FIntPoint Cell)
{
    return Kind == K::Equipment ? FIntPoint(Cell.X % EquipmentColumns, Cell.X / EquipmentColumns) : Cell;
}

FString YieldText(const TArray<FDarkerItemYield>& Yields)
{
    TArray<FString> Names;
    for (const auto& Yield : Yields)
        Names.Add(FString::Printf(TEXT("%s ×%d"), *DarkerItems::Name(Yield.ItemId), Yield.Count));
    return FString::Join(Names, TEXT("、"));
}

void Dock(UCanvasPanel& Grid, UWidget& Widget, FVector2D Position, FVector2D Size, int32 Z)
{
    auto* Slot = Grid.AddChildToCanvas(&Widget);
    Slot->SetPosition(Position);
    Slot->SetSize(Size);
    Slot->SetZOrder(Z);
}
}

void UDarkerInventoryScreenWidget::Configure(bool bInExternal, EDarkerContainer InExternal)
{
    bExternal = bInExternal;
    External = InExternal;
    const bool bExpedition = Controller()->GetGameInstance<UDarkerGameInstance>()->IsExpedition();
    const FVector2D Viewport = UWidgetLayoutLibrary::GetViewportSize(this);
    const float Scale = FMath::Max(.1f, UWidgetLayoutLibrary::GetViewportScale(this));
    CellSize = FMath::Min(48.f, FMath::Max(22.f, float(Viewport.Y) / 19.5f)) / Scale;
    const float ExternalWidth = bExternal ? CellSize * Inventory().Get(External).Dimensions.X + 44.f : 0.f;
    const float EquipmentWidth = FMath::Max(224.f, EquipmentColumns * CellSize + 32.f);
    constexpr float BackpackWidth = 384.f;
    auto* Rows = MakePanel(ExternalWidth + EquipmentWidth + BackpackWidth + 72.f);

    // Header bar with classical title + currency counters + close button
    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    auto* Title = DarkerUI::DisplayText(*WidgetTree,
        bExternal && External == K::Loot ? TEXT("战 利 品 搜 刮") : TEXT("行 囊 与 装 备"), 27.f, DarkerUI::BrightGold);
    auto* TitleSlot = Header->AddChildToHorizontalBox(Title);
    TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    TitleSlot->SetVerticalAlignment(VAlign_Center);

    auto* CurrencyBox = WidgetTree->ConstructWidget<UHorizontalBox>();
    CurrencyBox->AddChildToHorizontalBox(DarkerUI::ItemIconTile(*WidgetTree, TEXT("currency_gold"), 22.f, false))
        ->SetPadding(FMargin(0.f, 0.f, 5.f, 0.f));
    GoldText = DarkerUI::DisplayText(*WidgetTree, TEXT("0"), 15.f, DarkerUI::BrightGold);
    CurrencyBox->AddChildToHorizontalBox(GoldText)->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
    CurrencyBox->AddChildToHorizontalBox(DarkerUI::ItemIconTile(*WidgetTree, TEXT("sigil_hearth"), 22.f, false))
        ->SetPadding(FMargin(0.f, 0.f, 5.f, 0.f));
    SigilText = DarkerUI::DisplayText(*WidgetTree, TEXT("0"), 15.f, DarkerUI::Gold);
    CurrencyBox->AddChildToHorizontalBox(SigilText)->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
    Header->AddChildToHorizontalBox(CurrencyBox)->SetVerticalAlignment(VAlign_Center);

    auto* CloseButton = DarkerUI::Button(*WidgetTree, TEXT("关闭 Esc / Tab"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::Close);
    Header->AddChildToHorizontalBox(CloseButton)->SetVerticalAlignment(VAlign_Center);

    Rows->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 12.f))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

    auto* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChild(Body);
    auto Column = [&](float Width, bool bLast = false)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(Width);
        Body->AddChildToHorizontalBox(Size)->SetPadding(FMargin(0.f, 0.f, bLast ? 0.f : 14.f, 0.f));
        auto* Frame = DarkerUI::InsetPanel(*WidgetTree, FMargin(14.f, 12.f));
        Size->AddChild(Frame);
        auto* Items = WidgetTree->ConstructWidget<UVerticalBox>();
        Frame->AddChild(Items);
        return Items;
    };

    if (bExternal)
    {
        auto* Left = Column(CellSize * Inventory().Get(External).Dimensions.X + 32.f);
        AddGrid(*Left, External, External == K::Stash ? TEXT("永久仓库  10 × 10")
            : (Inventory().SelectedCorpse.IsNone() ? TEXT("战利品宝箱  6 × 4") : TEXT("尸体战利品  6 × 4")));
        if (External == K::Stash)
        {
            Starter = DarkerUI::Button(*WidgetTree, TEXT("领取 T1 保底铁剑盾"), true);
            Starter->Rename(TEXT("M2Starter"));
            Starter->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::Claim);
            Left->AddChildToVerticalBox(Starter)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
        }
    }

    auto* Middle = Column(EquipmentWidth);
    AddGrid(*Middle, K::Equipment, TEXT("穿戴装备"));
    EquipmentLabels = DarkerUI::Text(*WidgetTree, TEXT(""), 12.f, DarkerUI::Muted);
    Middle->AddChildToVerticalBox(EquipmentLabels)->SetPadding(FMargin(2.f, 5.f, 0.f, 16.f));

    const auto Pouch = Inventory().Pouch.Dimensions;
    AddGrid(*Middle, K::Pouch, FString::Printf(TEXT("◆ 安全袋  %d × %d"), Pouch.X, Pouch.Y), true);
    Middle->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, TEXT("阵亡仍永久保留袋内物品"), 12.f, DarkerUI::Gold))
        ->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

    auto* Right = Column(BackpackWidth, true);
    Weight = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 14.f, DarkerUI::Gold);
    Weight->SetAutoWrapText(true);
    Right->AddChildToVerticalBox(Weight)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    AddGrid(*Right, K::Backpack, TEXT("普通背包  6 × 5"));

    // Rich Item Detail Card with 48x48 icon preview
    auto* DetailFrame = DarkerUI::InsetPanel(*WidgetTree, FMargin(12.f, 10.f));
    Right->AddChildToVerticalBox(DetailFrame)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    auto* DetailRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    DetailFrame->AddChild(DetailRow);

    SelectedIconHost = WidgetTree->ConstructWidget<UBorder>();
    SelectedIconHost->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
    SelectedIconHost->SetPadding(FMargin(0.f));
    auto* IconSlot = DetailRow->AddChildToHorizontalBox(SelectedIconHost);
    IconSlot->SetVerticalAlignment(VAlign_Top);
    IconSlot->SetPadding(FMargin(0.f, 2.f, 10.f, 0.f));

    auto* DetailText = WidgetTree->ConstructWidget<UVerticalBox>();
    DetailRow->AddChildToHorizontalBox(DetailText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    SelectedName = DarkerUI::DisplayText(*WidgetTree, TEXT("点击物品查看详情"), 17.f, DarkerUI::Muted);
    SelectedInfo = DarkerUI::Text(*WidgetTree, TEXT(""), 13.f, DarkerUI::Ink);
    SelectedInfo->SetAutoWrapText(true);
    DetailText->AddChild(SelectedName);
    DetailText->AddChildToVerticalBox(SelectedInfo)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

    // Visceral Blood-Crimson for Field Break vs Hammered Gold for Hideout Open
    Reliquary = DarkerUI::Button(*WidgetTree,
        bExpedition ? TEXT("战地强拆（毁铭纹取轻料）") : TEXT("营地开启封匣（保留铭纹）"),
        !bExpedition, bExpedition);
    Reliquary->Rename(TEXT("M2Reliquary"));
    Reliquary->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::ConfirmReliquary);
    Right->AddChildToVerticalBox(Reliquary)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

    auto* ConfirmFrame = DarkerUI::InsetPanel(*WidgetTree, FMargin(14.f, 10.f),
        bExpedition ? FLinearColor(1.f, 0.72f, 0.68f, 1.f) : FLinearColor(1.f, 0.94f, 0.80f, 1.f));
    Confirmation = ConfirmFrame;
    Rows->AddChildToVerticalBox(ConfirmFrame)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    auto* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    ConfirmFrame->AddChild(ConfirmRow);
    ConfirmText = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 15.f, DarkerUI::Ink);
    auto* ConfirmTextSlot = ConfirmRow->AddChildToHorizontalBox(ConfirmText);
    ConfirmTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    ConfirmTextSlot->SetVerticalAlignment(VAlign_Center);
    auto* Yes = DarkerUI::Button(*WidgetTree, bExpedition ? TEXT("确认强拆") : TEXT("确认开匣"), !bExpedition, bExpedition);
    Yes->Rename(TEXT("M2Confirm"));
    Yes->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::ResolveReliquary);
    auto* No = DarkerUI::Button(*WidgetTree, TEXT("取消"));
    No->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::CancelConfirmation);
    ConfirmRow->AddChildToHorizontalBox(Yes)->SetPadding(FMargin(10.f, 0.f, 8.f, 0.f));
    ConfirmRow->AddChild(No);
    CancelConfirmation();

    Message = DarkerUI::DisplayText(*WidgetTree, TEXT(""), 14.f, DarkerUI::BrightGold);
    Rows->AddChildToVerticalBox(Message)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    Rows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree,
        bExpedition ? TEXT("左键拖拽  ·  R 旋转  ·  右键快移 / 使用补给  ·  Shift + 右键直入安全袋")
                    : TEXT("左键拖拽  ·  R 旋转  ·  右键快移 / 换装  ·  Shift + 右键直入安全袋"), 12.f, DarkerUI::Muted))
        ->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
    Refresh();
}

UCanvasPanel* UDarkerInventoryScreenWidget::AddGrid(UVerticalBox& Column, K Kind, const FString& Title, bool bGold)
{
    Column.AddChildToVerticalBox(DarkerUI::DisplayText(*WidgetTree, Title, 16.f, bGold ? DarkerUI::BrightGold : DarkerUI::Gold))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    const FIntPoint Size = Kind == K::Equipment ? FIntPoint(EquipmentColumns, 2) : Inventory().Get(Kind).Dimensions;
    auto* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(CellSize * Size.X);
    Box->SetHeightOverride(CellSize * Size.Y);

    auto* Frame = WidgetTree->ConstructWidget<UBorder>();
    Frame->SetBrush(DarkerUI::BoxBrush(bGold ? TEXT("T_UI_Slot_Safe") : TEXT("T_UI_Panel_Inset"), 0.14f));
    Frame->SetPadding(FMargin(2.f));
    Column.AddChildToVerticalBox(Frame)->SetHorizontalAlignment(HAlign_Left);
    Frame->AddChild(Box);

    auto* Grid = WidgetTree->ConstructWidget<UCanvasPanel>();
    Box->AddChild(Grid);
    Grids.Add(Kind, Grid);
    return Grid;
}

UWidget* UDarkerInventoryScreenWidget::GridWidget(K Container) const
{
    const auto* Grid = Grids.Find(Container);
    return Grid ? Grid->Get() : nullptr;
}

void UDarkerInventoryScreenWidget::RebuildGrid(K Kind, UCanvasPanel& Grid)
{
    Grid.ClearChildren();
    const auto& Container = Inventory().Get(Kind);
    const TCHAR* SlotTex = Kind == K::Pouch ? TEXT("T_UI_Slot_Safe")
        : (Kind == K::Equipment ? TEXT("T_UI_Slot_Equip") : TEXT("T_UI_Slot_Empty"));

    for (int32 Y = 0; Y < Container.Dimensions.Y; ++Y)
    {
        for (int32 X = 0; X < Container.Dimensions.X; ++X)
        {
            auto* Cell = WidgetTree->ConstructWidget<UBorder>();
            Cell->SetBrush(DarkerUI::BoxBrush(SlotTex, 0.16f));
            Dock(Grid, *Cell, FVector2D(VisualCell(Kind, {X, Y})) * CellSize, FVector2D(CellSize, CellSize), 0);
            if (Kind == K::Equipment)
            {
                const TCHAR* Labels[] = {TEXT("主手"), TEXT("副手"), TEXT("头盔"), TEXT("胸甲"),
                    TEXT("护手"), TEXT("护腿"), TEXT("护符一"), TEXT("护符二")};
                Cell->SetToolTipText(FText::FromString(Labels[X]));
                if (!Container.At({X, Y}))
                    Cell->AddChild(DarkerUI::Text(*WidgetTree, Labels[X], 10.f, DarkerUI::Muted));
            }
        }
    }

    for (const auto& Entry : Container.Entries)
    {
        const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
        const bool bSelected = Kind == SelectedContainer && Entry.Item.InstanceId == SelectedId;
        const FLinearColor Rarity = DarkerItems::RarityColor(Definition->Rarity);
        const FIntPoint Size = Entry.Size(Container.bEquipment);

        auto* Tile = WidgetTree->ConstructWidget<UBorder>();
        Tile->SetBrush(DarkerUI::BoxBrush(TEXT("T_UI_Tile_Glow"), 0.12f,
            bSelected ? (Rarity * 0.65f + DarkerUI::BrightGold * 0.55f) : (Rarity * 0.78f)));
        Tile->SetPadding(FMargin(2.f));
        Tile->SetToolTipText(FText::FromString(Definition->DisplayName));

        auto* ItemOverlay = WidgetTree->ConstructWidget<UOverlay>();
        Tile->AddChild(ItemOverlay);

        auto* Icon = WidgetTree->ConstructWidget<UImage>();
        Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (auto* Texture = Definition->Icon.LoadSynchronous())
        {
            Icon->SetBrushFromTexture(Texture);
            const FVector2D Available = FVector2D(Size) * CellSize - FVector2D(10.f, 10.f);
            const FVector2D Pixels(FMath::Max(1, Texture->GetSizeX()), FMath::Max(1, Texture->GetSizeY()));
            const FVector2D DrawSize = Pixels * FMath::Min(Available.X / Pixels.X, Available.Y / Pixels.Y);
            auto* IconSize = WidgetTree->ConstructWidget<USizeBox>();
            IconSize->SetWidthOverride(DrawSize.X);
            IconSize->SetHeightOverride(DrawSize.Y);
            IconSize->AddChild(Icon);
            auto* ImageSlot = ItemOverlay->AddChildToOverlay(IconSize);
            ImageSlot->SetHorizontalAlignment(HAlign_Center);
            ImageSlot->SetVerticalAlignment(VAlign_Center);
        }
        else
        {
            auto* Text = DarkerUI::DisplayText(*WidgetTree, Definition->DisplayName.Left(2), 13.f, Rarity);
            auto* TextSlot = ItemOverlay->AddChildToOverlay(Text);
            TextSlot->SetHorizontalAlignment(HAlign_Center);
            TextSlot->SetVerticalAlignment(VAlign_Center);
        }

        // Gilded corner diamond pip for inscribed/affixed items!
        if (!Entry.Item.Affixes.IsEmpty())
        {
            auto* Pip = DarkerUI::DisplayText(*WidgetTree, TEXT("◆"), 11.f, DarkerUI::BrightGold);
            auto* PipSlot = ItemOverlay->AddChildToOverlay(Pip);
            PipSlot->SetHorizontalAlignment(HAlign_Left);
            PipSlot->SetVerticalAlignment(VAlign_Top);
            PipSlot->SetPadding(FMargin(3.f, 0.f, 0.f, 0.f));
        }

        if (Definition->MaxStack > 1)
        {
            auto* Badge = DarkerUI::Frame(*WidgetTree, FMargin(4.f, 0.f), FLinearColor(0.03f, 0.025f, 0.03f, 0.85f),
                FLinearColor(0.f, 0.f, 0.f, 0.f), 2.f);
            auto* Count = DarkerUI::Text(*WidgetTree, FString::FromInt(Entry.Item.StackCount), 11.f, DarkerUI::Ink);
            Badge->AddChild(Count);
            auto* CountSlot = ItemOverlay->AddChildToOverlay(Badge);
            CountSlot->SetHorizontalAlignment(HAlign_Right);
            CountSlot->SetVerticalAlignment(VAlign_Bottom);
            CountSlot->SetPadding(FMargin(0.f, 0.f, 2.f, 2.f));
        }
        if (Kind == K::Equipment && Container.IsOffHandLocked()
            && Entry.Cell == FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::OffHand))
            Tile->SetRenderOpacity(.40f);
        Dock(Grid, *Tile, FVector2D(VisualCell(Kind, Entry.Cell)) * CellSize + FVector2D(1.f, 1.f),
            FVector2D(Size) * CellSize - FVector2D(2.f, 2.f), 1);
    }
}

const FDarkerInventoryState& UDarkerInventoryScreenWidget::Inventory() const
{
    return Controller()->GetGameInstance<UDarkerGameInstance>()->GetInventory();
}

const FDarkerGridEntry* UDarkerInventoryScreenWidget::Selection() const
{
    return Inventory().Get(SelectedContainer).Find(SelectedId);
}

void UDarkerInventoryScreenWidget::Refresh()
{
    for (const auto& Grid : Grids)
        RebuildGrid(Grid.Key, *Grid.Value);

    const auto& Items = Inventory();
    EquipmentLabels->SetText(FText::FromString(Items.Equipment.IsOffHandLocked() ? TEXT("双手武器 · 副手已收起") : TEXT("")));
    const float Kg = Items.CarriedWeight();
    const float Move = Items.MovementMultiplier();
    Weight->SetText(FText::FromString(FString::Printf(TEXT("%s %.1f kg · 移速 %.0f%% · 闪避 %.0f%%"),
        Kg < 14.f ? TEXT("轻载") : Kg > 24.f ? TEXT("重载") : TEXT("中载"), Kg, Move * 100.f, Items.DodgeMultiplier() * 100.f)));
    Weight->SetColorAndOpacity(Move < 1.f ? DarkerUI::Crimson : DarkerUI::Gold);

    if (GoldText)
        GoldText->SetText(FText::AsNumber(Items.CountOwned(TEXT("currency_gold"))));
    if (SigilText)
        SigilText->SetText(FText::AsNumber(Items.CountOwned(TEXT("sigil_hearth")) + Items.CountOwned(TEXT("sigil_ward"))));

    if (Starter)
    {
        const bool bCanClaim = !Items.HasMainHand();
        Starter->SetIsEnabled(bCanClaim);
        if (auto* Label = Cast<UTextBlock>(Starter->GetChildAt(0)))
            Label->SetColorAndOpacity(bCanClaim ? FLinearColor(0.06f, 0.04f, 0.02f) : DarkerUI::Muted);
    }
    UpdateSelection();
}

void UDarkerInventoryScreenWidget::UpdateSelection()
{
    const auto* Entry = Selection();
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    SelectedIconHost->ClearChildren();
    if (Definition)
    {
        SelectedIconHost->SetVisibility(ESlateVisibility::HitTestInvisible);
        SelectedIconHost->AddChild(DarkerUI::ItemIconTile(*WidgetTree, Definition->ItemId, 48.f, true));
    }
    else
    {
        SelectedIconHost->SetVisibility(ESlateVisibility::Collapsed);
    }

    FString Name = Definition ? Definition->DisplayName : TEXT("点击物品查看详情");
    if (Entry && Entry->Item.UpgradeLevel > 0)
        Name += FString::Printf(TEXT(" +%d"), Entry->Item.UpgradeLevel);
    SelectedName->SetText(FText::FromString(Name));
    SelectedName->SetColorAndOpacity(Definition ? DarkerItems::RarityColor(Definition->Rarity) : DarkerUI::Muted);
    FString Info = Definition
        ? FString::Printf(TEXT("%s\n%d×%d 格 · %.1f kg · 估值 %d 金"), *Definition->Description,
            Definition->GridSize.X, Definition->GridSize.Y, Definition->WeightKg, Definition->Value)
        : FString();
    if (Definition && Definition->Category == EDarkerItemCategory::Weapon)
    {
        FDarkerInventoryState SelectedEquipment;
        SelectedEquipment.Equipment.Insert(Entry->Item);
        const auto Stats = DarkerCrafting::EquipmentBonuses(SelectedEquipment);
        Info += FString::Printf(TEXT("\n伤害 %.1f · 削韧 %.1f · Q %s %.1f 秒"), Stats.Damage,
            Stats.PoiseDamage, *Definition->SkillName, Stats.SkillCooldown);
    }
    else if (Definition && Definition->bCanBlock)
        Info += FString::Printf(TEXT("\n格挡减伤 %.0f%% · 盾架 %.0f"), Definition->BlockMitigationPct, Definition->GuardPoise);
    else if (Definition && Definition->ArmorDefense > 0.f)
        Info += FString::Printf(TEXT("\n物理减伤 %.0f%% · 强韧 %.0f"), Definition->ArmorDefense, Definition->ArmorPoise);
    if (Entry)
        for (const auto& Affix : Entry->Item.Affixes)
            if (const FString Label = DarkerCrafting::AffixText(Affix); !Label.IsEmpty())
                Info += TEXT("\n◆ ") + Label;
    SelectedInfo->SetText(FText::FromString(Info));
    const bool bCanOpen = Definition && Definition->Category == EDarkerItemCategory::Reliquary && SelectedContainer != K::Loot;
    Reliquary->SetVisibility(bCanOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

bool UDarkerInventoryScreenWidget::Hit(FVector2D Absolute, K& Kind, FIntPoint& Cell) const
{
    for (const auto& Pair : Grids)
    {
        const FGeometry& Geometry = Pair.Value->GetCachedGeometry();
        if (!Geometry.IsUnderLocation(Absolute))
            continue;
        const FVector2D Local = Geometry.AbsoluteToLocal(Absolute) / CellSize;
        if (Local.X < 0 || Local.Y < 0)
            continue;
        Kind = Pair.Key;
        Cell = FIntPoint(FMath::FloorToInt(Local.X), FMath::FloorToInt(Local.Y));
        if (Kind == K::Equipment)
        {
            if (Cell.X >= EquipmentColumns || Cell.Y >= 2) return false;
            Cell = FIntPoint(Cell.X + EquipmentColumns * Cell.Y, 0);
        }
        const auto Size = Inventory().Get(Kind).Dimensions;
        return Cell.X < Size.X && Cell.Y < Size.Y;
    }
    return false;
}

bool UDarkerInventoryScreenWidget::DropCell(FVector2D Absolute, K& Kind, FIntPoint& Cell) const
{
    if (!Hit(Absolute, Kind, Cell))
        return false;
    if (Kind != K::Equipment)
        Cell -= GrabOffset;
    return true;
}

FReply UDarkerInventoryScreenWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    K Kind = K::Backpack;
    FIntPoint Cell = FIntPoint::ZeroValue;
    if ((Event.GetEffectingButton() != EKeys::LeftMouseButton && Event.GetEffectingButton() != EKeys::RightMouseButton)
        || !Hit(Event.GetScreenSpacePosition(), Kind, Cell))
        return Super::NativeOnMouseButtonDown(Geometry, Event);
    CancelConfirmation();
    const auto* Entry = Inventory().Get(Kind).At(Cell);
    SelectedContainer = Kind;
    SelectedId = Entry ? Entry->Item.InstanceId : FGuid();
    if (!Entry)
    {
        Refresh();
        return FReply::Handled();
    }
    if (Event.GetEffectingButton() == EKeys::RightMouseButton)
    {
        QuickAction(Kind, *Entry, Event.IsShiftDown());
        return FReply::Handled();
    }

    PressPosition = CursorPosition = Event.GetScreenSpacePosition();
    GrabOffset = Inventory().Get(Kind).bEquipment ? FIntPoint::ZeroValue : Cell - Entry->Cell;
    bRotated = Entry->bRotated;
    bPressed = true;
    Refresh();
    return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UDarkerInventoryScreenWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (!bPressed)
        return Super::NativeOnMouseMove(Geometry, Event);
    CursorPosition = Event.GetScreenSpacePosition();
    bDragging |= FVector2D::DistSquared(CursorPosition, PressPosition) > 36.f;
    return FReply::Handled();
}

FReply UDarkerInventoryScreenWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (!bPressed || Event.GetEffectingButton() != EKeys::LeftMouseButton)
        return Super::NativeOnMouseButtonUp(Geometry, Event);
    if (bDragging)
    {
        K Target;
        FIntPoint Cell;
        FString Error;
        if (DropCell(Event.GetScreenSpacePosition(), Target, Cell))
        {
            auto* Instance = Controller()->GetGameInstance<UDarkerGameInstance>();
            if (Instance->MoveItem(SelectedContainer, Target, SelectedId, Cell, bRotated, Error))
                SelectedContainer = Instance->GetInventory().Get(Target).Find(SelectedId) ? Target : SelectedContainer;
            ShowMessage(Error, !Error.IsEmpty());
        }
        else
            ShowMessage(TEXT("请将物品拖入有效格子。"), true);
    }
    CancelDrag();
    Refresh();
    return FReply::Handled().ReleaseMouseCapture();
}

void UDarkerInventoryScreenWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
    CancelDrag();
    Super::NativeOnMouseCaptureLost(Event);
}

void UDarkerInventoryScreenWidget::CancelDrag()
{
    bPressed = bDragging = false;
}

FReply UDarkerInventoryScreenWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Tab || Event.GetKey() == EKeys::E)
    {
        Close();
        return FReply::Handled();
    }
    if (Event.GetKey() != EKeys::R || Event.IsRepeat())
        return Super::NativeOnPreviewKeyDown(Geometry, Event);
    if (const auto* Entry = Selection())
    {
        if (bPressed)
        {
            bRotated = !bRotated;
            GrabOffset = FIntPoint(GrabOffset.Y, GrabOffset.X);
            bDragging = true;
        }
        else if (SelectedContainer != K::Equipment)
        {
            FString Error;
            Controller()->GetGameInstance<UDarkerGameInstance>()->MoveItem(SelectedContainer, SelectedContainer,
                SelectedId, Entry->Cell, !Entry->bRotated, Error);
            ShowMessage(Error, !Error.IsEmpty());
            Refresh();
        }
    }
    return FReply::Handled();
}

int32 UDarkerInventoryScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& Culling, FSlateWindowElementList& DrawList, int32 Layer,
    const FWidgetStyle& Style, bool bParentEnabled) const
{
    const int32 Top = Super::NativePaint(Args, Geometry, Culling, DrawList, Layer, Style, bParentEnabled);
    const auto* Entry = bDragging ? Selection() : nullptr;
    if (!Entry)
        return Top;

    FDarkerGridEntry Proposed = *Entry;
    Proposed.bRotated = bRotated;
    K Target;
    FIntPoint Cell;
    bool bValid = false;
    FVector2D Start = Geometry.AbsoluteToLocal(CursorPosition) - (FVector2D(GrabOffset) + FVector2D(.5, .5)) * CellSize;
    FIntPoint Size = Proposed.Size();
    if (DropCell(CursorPosition, Target, Cell))
    {
        FDarkerInventoryState Preview = Inventory();
        FString Error;
        bValid = Preview.Move(SelectedContainer, Target, SelectedId, Cell, bRotated, Error);
        Size = Proposed.Size(Target == K::Equipment);
        const auto& GridGeo = Grids.FindChecked(Target)->GetCachedGeometry();
        Start = Geometry.AbsoluteToLocal(GridGeo.LocalToAbsolute(FVector2D(VisualCell(Target, Cell)) * CellSize));
    }
    const FLinearColor Color = bValid ? FLinearColor(0.32f, 0.72f, 0.36f, 0.55f) : FLinearColor(0.82f, 0.24f, 0.18f, 0.55f);
    FSlateDrawElement::MakeBox(DrawList, Top + 1,
        Geometry.ToPaintGeometry(FVector2D(Size) * CellSize, FSlateLayoutTransform(Start)),
        FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Color);
    return Top + 1;
}

void UDarkerInventoryScreenWidget::QuickAction(K From, const FDarkerGridEntry& Entry, bool bPreferPouch)
{
    const auto Id = Entry.Item.InstanceId;
    auto* Instance = Controller()->GetGameInstance<UDarkerGameInstance>();
    FString Error;
    const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
    if (!bPreferPouch && (From == K::Backpack || From == K::Stash)
        && Definition && Definition->EquipSlot != EDarkerEquipSlot::None)
    {
        const bool bEquipped = Instance->QuickMove(From, K::Equipment, Id, Error);
        if (bEquipped) SelectedContainer = K::Equipment;
        ShowMessage(bEquipped ? TEXT("◆ 已装备。") : Error, !bEquipped);
        Refresh();
        return;
    }
    if (Instance->IsExpedition() && (From == K::Backpack || From == K::Pouch)
        && Definition && Definition->Category == EDarkerItemCategory::Consumable
        && Entry.Item.ItemId != TEXT("cons_throwing_knife") && Entry.Item.ItemId != TEXT("cons_lockpick") && !bPreferPouch)
    {
        const bool bUsed = Controller()->UseConsumable(From, Id, Error);
        ShowMessage(bUsed ? TEXT("◆ 已使用补给。") : Error, !bUsed);
        Refresh();
        return;
    }

    TArray<K> Choices;
    if (bPreferPouch && From != K::Pouch)
        Choices.Add(K::Pouch);
    if (bExternal && From != External && !bPreferPouch)
        Choices.Add(External);
    if (From != K::Backpack)
        Choices.Add(K::Backpack);
    if (From == External && From != K::Pouch && !bPreferPouch)
        Choices.Add(K::Pouch);
    if (From == K::Backpack && !bExternal && !bPreferPouch)
        Choices.Add(K::Pouch);
    for (const auto To : Choices)
    {
        if (!Instance->QuickMove(From, To, Id, Error))
            continue;
        SelectedContainer = To;
        break;
    }
    ShowMessage(Error, !Error.IsEmpty());
    Refresh();
}

void UDarkerInventoryScreenWidget::ShowMessage(const FString& Text, bool bError)
{
    Message->SetText(FText::FromString(Text));
    Message->SetColorAndOpacity(bError ? DarkerUI::Crimson : DarkerUI::BrightGold);
}

void UDarkerInventoryScreenWidget::Claim()
{
    FString Error;
    const bool bGranted = Controller()->GetGameInstance<UDarkerGameInstance>()->ClaimStarter(Error);
    ShowMessage(bGranted ? TEXT("◆ 已领取一套 T1 保底铁剑盾。") : Error, !bGranted);
    Refresh();
}

void UDarkerInventoryScreenWidget::ConfirmReliquary()
{
    const auto* Entry = Selection();
    if (!Entry)
        return;
    const auto* Definition = DarkerItems::Find(Entry->Item.ItemId);
    const bool bField = Controller()->GetGameInstance<UDarkerGameInstance>()->IsExpedition();
    ConfirmText->SetText(FText::FromString(FString::Printf(TEXT("%s  %s%s"),
        bField ? TEXT("战地强拆获得：") : TEXT("营地开启存入仓库："),
        *YieldText(bField ? Definition->FieldBreakOutputs : DarkerItems::HideoutOpenOutputs(*Definition, Entry->Item.TableVersion)),
        bField ? TEXT("   ·   警告：铭纹将当场损毁！") : TEXT(""))));
    Confirmation->SetVisibility(ESlateVisibility::Visible);
}

void UDarkerInventoryScreenWidget::ResolveReliquary()
{
    FString Error;
    const bool bOpened = Controller()->GetGameInstance<UDarkerGameInstance>()->OpenReliquary(SelectedContainer, SelectedId, Error);
    ShowMessage(bOpened ? TEXT("◆ 封匣产物已收纳。") : Error, !bOpened);
    CancelConfirmation();
    Refresh();
}

void UDarkerInventoryScreenWidget::CancelConfirmation()
{
    Confirmation->SetVisibility(ESlateVisibility::Collapsed);
}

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
const FLinearColor CellFill(.039f,.031f,.026f,.98f);
const FLinearColor CellLine(.16f,.115f,.071f,1.f);
const FLinearColor PanelFill(.075f,.054f,.036f,1.f);
const FLinearColor ErrorInk(.9f,.37f,.23f,1.f);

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
    CellSize = FMath::Min(48.f, FMath::Max(22.f, float(Viewport.Y) / 19.f)) / Scale;
    const float ExternalWidth = bExternal ? CellSize * Inventory().Get(External).Dimensions.X + 41.f : 0.f;
    constexpr float EquipmentWidth = 214.f;
    constexpr float BackpackWidth = 376.f;
    auto* Rows = MakePanel(ExternalWidth + EquipmentWidth + BackpackWidth + 63.f);

    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChildToVerticalBox(Header)->SetPadding(FMargin(0,0,0,13));
    auto* Title = DarkerUI::Text(*WidgetTree, bExternal && External == K::Loot ? TEXT("战利品搜刮") : TEXT("行囊与装备"), 30, DarkerUI::Gold);
    Header->AddChildToHorizontalBox(Title)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* CloseButton = DarkerUI::Button(*WidgetTree, TEXT("关闭  Esc / Tab"));
    CloseButton->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::Close);
    Header->AddChild(CloseButton);

    auto* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
    Rows->AddChild(Body);
    auto Column = [&](float Width, bool bLast = false)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(Width);
        Body->AddChildToHorizontalBox(Size)->SetPadding(FMargin(0,0,bLast ? 0 : 13,0));
        auto* Frame = DarkerUI::Frame(*WidgetTree, FMargin(13,12), FLinearColor(.047f,.036f,.028f,1.f), CellLine);
        Size->AddChild(Frame);
        auto* Items = WidgetTree->ConstructWidget<UVerticalBox>();
        Frame->AddChild(Items);
        return Items;
    };

    if (bExternal)
    {
        auto* Left = Column(CellSize * Inventory().Get(External).Dimensions.X + 28);
        AddGrid(*Left, External, External == K::Stash ? TEXT("永久仓库   10 × 10")
            : (Inventory().SelectedCorpse.IsNone() ? TEXT("战利品宝箱   6 × 4") : TEXT("尸体战利品   6 × 4")));
        if (External == K::Stash)
        {
            Starter = DarkerUI::Button(*WidgetTree, TEXT("领取 T1 保底铁剑盾"), true);
            Starter->Rename(TEXT("M2Starter"));
            Starter->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::Claim);
            Left->AddChildToVerticalBox(Starter)->SetPadding(FMargin(0,12,0,0));
        }
    }

    auto* Middle = Column(EquipmentWidth);
    AddGrid(*Middle, K::Equipment, TEXT("穿戴装备"));
    EquipmentLabels = DarkerUI::Text(*WidgetTree, TEXT(""), 13, DarkerUI::Muted);
    Middle->AddChildToVerticalBox(EquipmentLabels)->SetPadding(FMargin(0,5,0,18));
    const auto Pouch = Inventory().Pouch.Dimensions;
    AddGrid(*Middle, K::Pouch, FString::Printf(TEXT("安全袋   %d × %d"), Pouch.X, Pouch.Y), true);
    Middle->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, TEXT("阵亡仍保留其中物品"), 14, DarkerUI::Gold))
        ->SetPadding(FMargin(0,9,0,0));

    auto* Right = Column(BackpackWidth, true);
    Weight = DarkerUI::Text(*WidgetTree, TEXT(""), 15, DarkerUI::Gold);
    Weight->SetAutoWrapText(true);
    Right->AddChildToVerticalBox(Weight)->SetPadding(FMargin(0,0,0,11));
    AddGrid(*Right, K::Backpack, TEXT("普通背包   6 × 5"));
    auto* DetailFrame = DarkerUI::Frame(*WidgetTree, FMargin(11,9), PanelFill, CellLine);
    Right->AddChildToVerticalBox(DetailFrame)->SetPadding(FMargin(0,12,0,0));
    auto* Detail = WidgetTree->ConstructWidget<UVerticalBox>();
    DetailFrame->AddChild(Detail);
    SelectedName = DarkerUI::Text(*WidgetTree, TEXT("选择物品查看详情"), 18, DarkerUI::Muted);
    SelectedInfo = DarkerUI::Text(*WidgetTree, TEXT(""), 14);
    SelectedInfo->SetAutoWrapText(true);
    Detail->AddChild(SelectedName);
    Detail->AddChildToVerticalBox(SelectedInfo)->SetPadding(FMargin(0,4,0,0));
    Reliquary = DarkerUI::Button(*WidgetTree, bExpedition ? TEXT("战地强拆（毁铭纹取轻料）") : TEXT("营地开启封匣（保铭纹）"), true);
    Reliquary->Rename(TEXT("M2Reliquary"));
    Reliquary->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::ConfirmReliquary);
    Right->AddChildToVerticalBox(Reliquary)->SetPadding(FMargin(0,10,0,0));

    auto* ConfirmFrame = DarkerUI::Frame(*WidgetTree, FMargin(10,8), PanelFill);
    Confirmation = ConfirmFrame;
    Rows->AddChildToVerticalBox(ConfirmFrame)->SetPadding(FMargin(0,10,0,0));
    auto* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    ConfirmFrame->AddChild(ConfirmRow);
    ConfirmText = DarkerUI::Text(*WidgetTree, TEXT(""), 16);
    ConfirmRow->AddChildToHorizontalBox(ConfirmText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Yes = DarkerUI::Button(*WidgetTree, bExpedition ? TEXT("确认强拆") : TEXT("确认开匣"), true);
    Yes->Rename(TEXT("M2Confirm"));
    Yes->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::ResolveReliquary);
    auto* No = DarkerUI::Button(*WidgetTree, TEXT("取消"));
    No->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::CancelConfirmation);
    ConfirmRow->AddChildToHorizontalBox(Yes)->SetPadding(FMargin(8,0));
    ConfirmRow->AddChild(No);
    CancelConfirmation();

    Message = DarkerUI::Text(*WidgetTree, TEXT(""), 15, DarkerUI::Gold);
    Rows->AddChildToVerticalBox(Message)->SetPadding(FMargin(0,10,0,0));
    Rows->AddChildToVerticalBox(DarkerUI::Text(*WidgetTree,
        bExpedition ? TEXT("拖拽物品  ·  R 旋转  ·  右键快移 / 使用绷带  ·  Shift + 右键优先放入安全袋")
                    : TEXT("拖拽物品  ·  R 旋转  ·  右键快移  ·  Shift + 右键优先放入安全袋"), 14, DarkerUI::Muted))
        ->SetPadding(FMargin(0,4,0,0));
    Refresh();
}

UCanvasPanel* UDarkerInventoryScreenWidget::AddGrid(UVerticalBox& Column, K Kind, const FString& Title, bool bGold)
{
    Column.AddChildToVerticalBox(DarkerUI::Text(*WidgetTree, Title, 18, bGold ? DarkerUI::Gold : DarkerUI::Ink))
        ->SetPadding(FMargin(0,0,0,7));
    const FIntPoint Size = Inventory().Get(Kind).Dimensions;
    auto* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(CellSize * Size.X);
    Box->SetHeightOverride(CellSize * Size.Y);
    auto* Border = DarkerUI::Frame(*WidgetTree, FMargin(2), CellLine, bGold ? DarkerUI::Gold : CellLine, 2.f);
    Column.AddChildToVerticalBox(Border)->SetHorizontalAlignment(HAlign_Left);
    Border->AddChild(Box);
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
    for (int32 Y = 0; Y < Container.Dimensions.Y; ++Y)
    {
        for (int32 X = 0; X < Container.Dimensions.X; ++X)
        {
            auto* Cell = DarkerUI::Frame(*WidgetTree, FMargin(0), CellFill, CellLine, 0.f);
            Dock(Grid, *Cell, FVector2D(X,Y) * CellSize, FVector2D(CellSize,CellSize), 0);
        }
    }

    for (const auto& Entry : Container.Entries)
    {
        const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
        const bool bSelected = Kind == SelectedContainer && Entry.Item.InstanceId == SelectedId;
        const FLinearColor Rarity = DarkerItems::RarityColor(Definition->Rarity);
        const FIntPoint Size = Entry.Size(Container.bEquipment);
        auto* Frame = DarkerUI::Frame(*WidgetTree, FMargin(1), FLinearColor(.061f,.047f,.035f,1.f) + Rarity * .10f,
            bSelected ? DarkerUI::Ink : Rarity, 2.f);
        Frame->SetToolTipText(FText::FromString(Definition->DisplayName));
        auto* Item = WidgetTree->ConstructWidget<UOverlay>();
        Frame->AddChild(Item);
        auto* Icon = WidgetTree->ConstructWidget<UImage>();
        Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (auto* Texture = Definition->Icon.LoadSynchronous())
        {
            Icon->SetBrushFromTexture(Texture);
            const FVector2D Available = FVector2D(Size) * CellSize - FVector2D(7,7);
            const FVector2D Pixels(Texture->GetSizeX(), Texture->GetSizeY());
            const FVector2D DrawSize = Pixels * FMath::Min(Available.X / Pixels.X, Available.Y / Pixels.Y);
            auto* IconSize = WidgetTree->ConstructWidget<USizeBox>();
            IconSize->SetWidthOverride(DrawSize.X);
            IconSize->SetHeightOverride(DrawSize.Y);
            IconSize->AddChild(Icon);
            auto* ImageSlot = Item->AddChildToOverlay(IconSize);
            ImageSlot->SetHorizontalAlignment(HAlign_Center);
            ImageSlot->SetVerticalAlignment(VAlign_Center);
        }
        else
        {
            auto* Text = DarkerUI::Text(*WidgetTree, Definition->DisplayName.Left(2), 13, Rarity);
            auto* TextSlot = Item->AddChildToOverlay(Text);
            TextSlot->SetHorizontalAlignment(HAlign_Center);
            TextSlot->SetVerticalAlignment(VAlign_Center);
        }
        if (Definition->MaxStack > 1)
        {
            auto* Count = DarkerUI::Text(*WidgetTree, FString::FromInt(Entry.Item.StackCount), 12);
            auto* CountSlot = Item->AddChildToOverlay(Count);
            CountSlot->SetHorizontalAlignment(HAlign_Right);
            CountSlot->SetVerticalAlignment(VAlign_Bottom);
            CountSlot->SetPadding(FMargin(0,0,4,2));
        }
        Dock(Grid, *Frame, FVector2D(Entry.Cell) * CellSize + FVector2D(1,1),
            FVector2D(Size) * CellSize - FVector2D(2,2), 1);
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
    const auto* Main = Items.Equipment.At({0, 0});
    const auto* MainDef = Main ? DarkerItems::Find(Main->Item.ItemId) : nullptr;
    EquipmentLabels->SetText(FText::FromString(MainDef && MainDef->bTwoHanded ? TEXT("主手    副手已收起    护甲") : TEXT("主手      副手      护甲")));
    const float Slowdown = Items.SlowdownPercent();
    Weight->SetText(FText::FromString(FString::Printf(TEXT("负重 %.2f / 12.0 kg  ·  移速 %s%.2f%%"),
        Items.CarriedWeight(), Slowdown > 0.f ? TEXT("-") : TEXT(""), Slowdown)));
    if (Starter)
    {
        const bool bCanClaim = !Items.HasMainHand();
        Starter->SetIsEnabled(bCanClaim);
        if (auto* Label = Cast<UTextBlock>(Starter->GetChildAt(0)))
            Label->SetColorAndOpacity(bCanClaim ? FLinearColor(.026f,.017f,.01f) : DarkerUI::Muted);
    }
    UpdateSelection();
}

void UDarkerInventoryScreenWidget::UpdateSelection()
{
    const auto* Entry = Selection();
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    SelectedName->SetText(FText::FromString(Definition ? Definition->DisplayName : TEXT("选择物品查看详情")));
    SelectedName->SetColorAndOpacity(Definition ? DarkerItems::RarityColor(Definition->Rarity) : DarkerUI::Muted);
    FString Info = Definition
        ? FString::Printf(TEXT("%s\n%d × %d   ·   %.2f kg / 件   ·   价值 %d"), *Definition->Description,
            Definition->GridSize.X, Definition->GridSize.Y, Definition->WeightKg, Definition->Value)
        : FString();
    if (Entry)
        for (const auto& Affix : Entry->Item.Affixes)
            if (const FString Label = DarkerCrafting::AffixText(Affix); !Label.IsEmpty())
                Info += TEXT("\n") + Label;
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
    FVector2D Start = Geometry.AbsoluteToLocal(CursorPosition) - (FVector2D(GrabOffset) + FVector2D(.5,.5)) * CellSize;
    FIntPoint Size = Proposed.Size();
    if (DropCell(CursorPosition, Target, Cell))
    {
        FDarkerInventoryState Preview = Inventory();
        FString Error;
        bValid = Preview.Move(SelectedContainer, Target, SelectedId, Cell, bRotated, Error);
        Size = Proposed.Size(Target == K::Equipment);
        const auto& GridGeo = Grids.FindChecked(Target)->GetCachedGeometry();
        Start = Geometry.AbsoluteToLocal(GridGeo.LocalToAbsolute(FVector2D(Cell) * CellSize));
    }
    const FLinearColor Color = bValid ? FLinearColor(.35f,.62f,.27f,.61f) : FLinearColor(.76f,.26f,.13f,.56f);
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
        && Definition && Definition->EquipSlot == EDarkerEquipSlot::MainHand)
    {
        const bool bEquipped = Instance->QuickMove(From, K::Equipment, Id, Error);
        if (bEquipped) SelectedContainer = K::Equipment;
        ShowMessage(bEquipped ? TEXT("主手武器已切换。") : Error, !bEquipped);
        Refresh();
        return;
    }
    if (Instance->IsExpedition() && (From == K::Backpack || From == K::Pouch)
        && Entry.Item.ItemId == FName(TEXT("cons_bandage")) && !bPreferPouch)
    {
        const bool bUsed = Controller()->UseBandage(From, Id, Error);
        ShowMessage(bUsed ? TEXT("绷带已使用。") : Error, !bUsed);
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
    Message->SetColorAndOpacity(bError ? ErrorInk : DarkerUI::Gold);
}

void UDarkerInventoryScreenWidget::Claim()
{
    FString Error;
    const bool bGranted = Controller()->GetGameInstance<UDarkerGameInstance>()->ClaimStarter(Error);
    ShowMessage(bGranted ? TEXT("已领取一套铁剑盾。") : Error, !bGranted);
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
        bField ? TEXT("获得") : TEXT("存入仓库"), *YieldText(bField ? Definition->FieldBreakOutputs : Definition->HideoutOpenOutputs),
        bField ? TEXT("  ·  铭纹将损毁") : TEXT(""))));
    Confirmation->SetVisibility(ESlateVisibility::Visible);
}

void UDarkerInventoryScreenWidget::ResolveReliquary()
{
    FString Error;
    const bool bOpened = Controller()->GetGameInstance<UDarkerGameInstance>()->OpenReliquary(SelectedContainer, SelectedId, Error);
    ShowMessage(bOpened ? TEXT("封匣产物已收纳。") : Error, !bOpened);
    CancelConfirmation();
    Refresh();
}

void UDarkerInventoryScreenWidget::CancelConfirmation()
{
    Confirmation->SetVisibility(ESlateVisibility::Collapsed);
}

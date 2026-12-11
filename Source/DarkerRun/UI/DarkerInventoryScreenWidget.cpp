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
#include "Extraction/LootContainerActor.h"
#include "Game/DarkerPlayerController.h"
#include "Core/DarkerSaveGame.h"
#include "Misc/CommandLine.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
using K = EDarkerContainer;
struct FPaperdollSlot
{
    FVector2D Origin;
    FVector2D Extent;
    const TCHAR* Label;
};

const FPaperdollSlot Paperdoll[] = {
    {{16,86}, {82,184}, TEXT("主手")},
    {{244,86}, {82,152}, TEXT("副手")},
    {{135,24}, {72,72}, TEXT("头盔")},
    {{125,118}, {92,112}, TEXT("胸甲")},
    {{135,252}, {72,64}, TEXT("护手")},
    {{133,338}, {76,68}, TEXT("护腿")},
    {{16,414}, {74,64}, TEXT("护符一")},
    {{252,414}, {74,64}, TEXT("护符二")}
};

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
    const float LayoutScale = FMath::Clamp(FMath::Min(Viewport.X / 1640.f, Viewport.Y / 1000.f) / Scale, .45f, 1.f);
    const bool bM2QA = FParse::Param(FCommandLine::Get(), TEXT("DarkerM2QA"));
    CellSize = bM2QA ? 48.f / Scale : 60.f * LayoutScale;
    StashCellSize = bM2QA ? CellSize : 46.f * LayoutScale;
    PaperdollScale = LayoutScale;
    const float EquipmentWidth = 368.f * LayoutScale;
    const float BackpackWidth = FMath::Max(418.f * LayoutScale, 6 * CellSize + 30.f);
    const float ExternalWidth = bExternal ? GridCellSize(External) * Inventory().Get(External).Dimensions.X + 32.f : 0.f;
    const float DetailWidth = FMath::Max(ExternalWidth, 610.f * LayoutScale);
    auto* Rows = MakePanel(EquipmentWidth + BackpackWidth + DetailWidth + 104.f, 920.f * LayoutScale);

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
    Rows->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto Column = [&](float Width, bool bLast = false)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(Width);
        Body->AddChildToHorizontalBox(Size)->SetPadding(FMargin(0.f, 0.f, bLast ? 0.f : 24.f, 0.f));

        auto* Items = WidgetTree->ConstructWidget<UVerticalBox>();
        Size->AddChild(Items);
        return Items;
    };

    auto* Left = Column(EquipmentWidth);
    AddGrid(*Left, K::Equipment, TEXT("装备  ·  EQUIPMENT"));
    EquipmentLabels = DarkerUI::Text(*WidgetTree, TEXT(""), 12.f, DarkerUI::Muted);
    Left->AddChildToVerticalBox(EquipmentLabels)->SetPadding(FMargin(2,4,0,8));

    auto* StatFrame = DarkerUI::InsetPanel(*WidgetTree, FMargin(12,6));
    auto* Stats = WidgetTree->ConstructWidget<UVerticalBox>();
    StatFrame->AddChild(Stats);
    Left->AddChild(StatFrame);
    const TCHAR* StatNames[] = {TEXT("最大生命"), TEXT("主手伤害"), TEXT("物理减伤"),
        TEXT("护甲强韧"), TEXT("Q 战技冷却"), TEXT("负重档位")};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(StatNames); ++Index)
    {
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        Stats->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,3));
        Row->AddChildToHorizontalBox(DarkerUI::Text(*WidgetTree, StatNames[Index], 13, DarkerUI::Muted))
            ->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        StatValues[Index] = DarkerUI::Text(*WidgetTree, TEXT(""), 13, DarkerUI::PaleGold);
        Row->AddChild(StatValues[Index]);
    }
    Weight = DarkerUI::Text(*WidgetTree, TEXT(""), 12.f, DarkerUI::Muted);
    Left->AddChildToVerticalBox(Weight)->SetPadding(FMargin(0,8,0,0));

    auto* Middle = Column(BackpackWidth);
    AddGrid(*Middle, K::Backpack, TEXT("背囊  ·  BACKPACK 6×5"));
    Middle->AddChildToVerticalBox(DarkerUI::FiligreeDivider(*WidgetTree, 18.f))->SetPadding(FMargin(0,7,28,7));
    const auto Pouch = Inventory().Pouch.Dimensions;
    AddGrid(*Middle, K::Pouch, FString::Printf(TEXT("安全袋  ·  %d×%d"), Pouch.X, Pouch.Y), true);
    auto* PouchHint = DarkerUI::Text(*WidgetTree, TEXT("阵亡将失去装备与背囊，仅保留安全袋内的物品。"), 12.f, DarkerUI::Muted);
    PouchHint->SetAutoWrapText(true);
    Middle->AddChildToVerticalBox(PouchHint)->SetPadding(FMargin(0,8,24,0));

    auto* Right = Column(DetailWidth, true);
    if (bExternal)
    {
        AddGrid(*Right, External, External == K::Stash ? TEXT("永久仓库  10 × 10")
            : (Inventory().SelectedCorpse.IsNone() ? TEXT("战利品宝箱  6 × 4") : TEXT("尸体战利品  6 × 4")));
        if (External == K::Stash)
        {
            Starter = DarkerUI::Button(*WidgetTree, TEXT("领取 T1 保底铁剑盾"), true);
            Starter->Rename(TEXT("M2Starter"));
            Starter->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::Claim);
            Right->AddChildToVerticalBox(Starter)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
        }
    }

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
    SelectedInfo->Rename(TEXT("M8InspectInfo"));
    SelectedInfo->SetAutoWrapText(true);
    DetailText->AddChild(SelectedName);
    DetailText->AddChildToVerticalBox(SelectedInfo)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

    SacrificeButton = DarkerUI::Button(*WidgetTree, TEXT("献祭砥石"), true);
    SacrificeButton->Rename(TEXT("M8InspectSacrifice"));
    SacrificeButton->OnClicked.AddDynamic(this, &UDarkerInventoryScreenWidget::Sacrifice);
    Right->AddChildToVerticalBox(SacrificeButton)->SetPadding(FMargin(0,8,0,0));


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
    Column.AddChildToVerticalBox(DarkerUI::DisplayText(*WidgetTree, Title, 16.f, bGold ? DarkerUI::BrightGold : DarkerUI::PaleGold))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    const FVector2D Size = Kind == K::Equipment ? FVector2D(342,496) * PaperdollScale
        : FVector2D(Inventory().Get(Kind).Dimensions) * GridCellSize(Kind);
    auto* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(Size.X);
    Box->SetHeightOverride(Size.Y);

    auto* Frame = DarkerUI::Frame(*WidgetTree, FMargin(1.f), DarkerUI::Iron,
        bGold ? DarkerUI::Gold : DarkerUI::Hairline);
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

float UDarkerInventoryScreenWidget::GridCellSize(K Kind) const
{
    return Kind == K::Stash ? StashCellSize : CellSize;
}

FVector2D UDarkerInventoryScreenWidget::GridOrigin(K Kind, FIntPoint Cell) const
{
    return Kind == K::Equipment ? Paperdoll[Cell.X].Origin * PaperdollScale : FVector2D(Cell) * GridCellSize(Kind);
}

FVector2D UDarkerInventoryScreenWidget::GridExtent(K Kind, FIntPoint Cell, FIntPoint ItemSize) const
{
    return Kind == K::Equipment ? Paperdoll[Cell.X].Extent * PaperdollScale : FVector2D(ItemSize) * GridCellSize(Kind);
}

FVector2D UDarkerInventoryScreenWidget::CellCenter(K Kind, FIntPoint Cell) const
{
    return Grids.FindChecked(Kind)->GetCachedGeometry().LocalToAbsolute(
        GridOrigin(Kind, Cell) + GridExtent(Kind, Cell, {1,1}) * .5);
}

void UDarkerInventoryScreenWidget::RebuildGrid(K Kind, UCanvasPanel& Grid)
{
    Grid.ClearChildren();
    const auto& Container = Inventory().Get(Kind);
    if (Kind == K::Equipment)
    {
        auto* Silhouette = WidgetTree->ConstructWidget<UImage>();
        Silhouette->SetBrush(DarkerUI::ImageBrush(TEXT("T_M8_Paperdoll")));
        Silhouette->SetVisibility(ESlateVisibility::HitTestInvisible);
        Dock(Grid, *Silhouette, FVector2D(51,29) * PaperdollScale, FVector2D(240,420) * PaperdollScale, -1);
    }
    for (int32 Y = 0; Y < Container.Dimensions.Y; ++Y)
    {
        for (int32 X = 0; X < Container.Dimensions.X; ++X)
        {
            const FIntPoint Location(X, Y);
            const FVector2D Origin = GridOrigin(Kind, Location);
            const FVector2D Extent = GridExtent(Kind, Location, {1,1});
            const bool bLock = Kind == K::Equipment && Container.IsOffHandLocked()
                && Location == FDarkerInventoryContainer::SlotToCell(EDarkerEquipSlot::OffHand);
            const auto Outline = bLock ? DarkerUI::Crimson * .6f : Kind == K::Pouch ? DarkerUI::Gold * .7f : DarkerUI::Hairline;
            auto* Cell = DarkerUI::Frame(*WidgetTree, FMargin(0), DarkerUI::Hex(0xffffff, 8), Outline);
            Dock(Grid, *Cell, Origin, Extent, 0);
            if (Kind == K::Equipment)
            {
                auto* Label = DarkerUI::Text(*WidgetTree, Paperdoll[X].Label, 11.f, DarkerUI::Muted);
                Label->SetVisibility(ESlateVisibility::HitTestInvisible);
                Dock(Grid, *Label, Origin - FVector2D(0,17), {Extent.X,17}, 0);
            }
            if (bLock)
            {
                auto* Lock = DarkerUI::Frame(*WidgetTree, FMargin(3), DarkerUI::Hex(0x0a0808, 180), DarkerUI::Crimson * .5f);
                Lock->SetHorizontalAlignment(HAlign_Center);
                Lock->SetVerticalAlignment(VAlign_Center);
                Lock->SetVisibility(ESlateVisibility::HitTestInvisible);
                Lock->AddChild(DarkerUI::Text(*WidgetTree, TEXT("已收起"), 11.f, DarkerUI::Crimson));
                Dock(Grid, *Lock, Origin, Extent, 2);
            }
        }
    }

    for (const auto& Entry : Container.Entries)
    {
        const auto* Definition = DarkerItems::Find(Entry.Item.ItemId);
        if (!Definition) continue;
        const FVector2D Extent = GridExtent(Kind, Entry.Cell, Entry.Size(Container.bEquipment));
        const bool bSelected = Kind == SelectedContainer && Entry.Item.InstanceId == SelectedId;
        const FLinearColor Rarity = DarkerItems::RarityColor(Definition->Rarity);
        auto Glow = DarkerUI::Iron + Rarity * .012f;
        Glow.A = .92f;
        auto* Tile = DarkerUI::Frame(*WidgetTree, FMargin(2.f), Glow, bSelected ? DarkerUI::BrightGold : Rarity);
        DarkerUI::SetTooltip(*WidgetTree, *Tile, DarkerUI::ItemTitle(Entry.Item) + TEXT("\n") + Definition->Description);

        auto* ItemOverlay = WidgetTree->ConstructWidget<UOverlay>();
        Tile->AddChild(ItemOverlay);

        auto* Icon = WidgetTree->ConstructWidget<UImage>();
        Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (auto* Texture = Definition->Icon.LoadSynchronous())
        {
            Icon->SetBrushFromTexture(Texture);
            const FVector2D Available = Extent - FVector2D(10.f, 10.f);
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

        DarkerUI::ItemBadges(*WidgetTree, *ItemOverlay, Entry.Item);
        Dock(Grid, *Tile, GridOrigin(Kind, Entry.Cell) + FVector2D(1,1), Extent - FVector2D(2,2), 1);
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
    const auto Stats = DarkerCrafting::EquipmentBonuses(Items);
    const FString Values[] = {
        FString::Printf(TEXT("%.0f"), Stats.MaxHealth), FString::Printf(TEXT("%.1f"), Stats.Damage),
        FString::Printf(TEXT("%.0f%%"), FMath::Clamp(Stats.ArmorReduction, 0.f, 90.f)), FString::Printf(TEXT("%.0f"), Stats.ArmorPoise),
        Stats.SkillId.IsNone() ? TEXT("—") : FString::Printf(TEXT("%.1fs"), Stats.SkillCooldown),
        FMath::IsNearlyEqual(Move, 1.f) ? DarkerUI::Encumbrance(Kg)
            : FString::Printf(TEXT("%s %+.0f%% 移速"), *DarkerUI::Encumbrance(Kg), (Move - 1.f) * 100.f)
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Values); ++Index)
        StatValues[Index]->SetText(FText::FromString(Values[Index]));
    Weight->SetText(FText::FromString(FString::Printf(TEXT("总重 %.1f kg · 闪避距离 %.0f%%"), Kg, Items.DodgeMultiplier() * 100.f)));

    if (GoldText)
        GoldText->SetText(FText::AsNumber(Items.CountOwned(TEXT("currency_gold"))));
    if (SigilText)
        SigilText->SetText(FText::AsNumber(Items.CountOwned(TEXT("sigil_hearth")) + Items.CountOwned(TEXT("sigil_ward"))));

    if (Starter)
    {
        const bool bCanClaim = !Items.HasMainHand();
        Starter->SetIsEnabled(bCanClaim);
        if (auto* Label = Cast<UTextBlock>(Starter->GetChildAt(0)))
            Label->SetColorAndOpacity(bCanClaim ? DarkerUI::PaleGold : DarkerUI::Muted);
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

    SelectedName->SetText(FText::FromString(Definition ? DarkerUI::ItemTitle(Entry->Item) : TEXT("选中物品查看详情")));
    SelectedName->SetColorAndOpacity(Definition ? DarkerItems::RarityColor(Definition->Rarity) : DarkerUI::Muted);
    FString Info = Definition
        ? FString::Printf(TEXT("%s\n%d×%d 格 · %.1f kg · 估值 %d 金"), *Definition->Description,
            Definition->GridSize.X, Definition->GridSize.Y,
            Definition->WeightKg + DarkerCrafting::Infusion(Entry->Item.Infusion).WeightDelta, Definition->Value)
        : FString();
    if (Definition && Definition->Category == EDarkerItemCategory::Weapon)
    {
        const auto Stats = DarkerCrafting::WeaponPreview(Inventory(), Entry->Item);
        Info += FString::Printf(TEXT("\n伤害 %.1f · 削韧 %.1f · Q %s %.1f 秒"), Stats.Damage,
            Stats.PoiseDamage, *Definition->SkillName, Stats.SkillCooldown);
        if (Stats.WeaponStatus != ECombatStatus::None)
            Info += FString::Printf(TEXT("\n%s累积 %.0f"), *DarkerUI::StatusName(Stats.WeaponStatus), Stats.WeaponStatusBuildup);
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
    const auto* Game = Controller()->GetGameInstance<UDarkerGameInstance>();
    const bool bWhetblade = Definition && Definition->Category == EDarkerItemCategory::Whetblade;
    const bool bRemembrance = Definition && Definition->Category == EDarkerItemCategory::Remembrance;
    const bool bAvailable = Game->GetCurrentMap() == EDarkerMap::Hideout && SelectedContainer != K::Loot
        && (bWhetblade || bRemembrance);
    SacrificeButton->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (bAvailable)
    {
        const auto& Save = Game->GetProgress();
        const bool bUnlocked = bWhetblade ? Save.UnlockedWhetblades.Contains(Definition->ItemId)
            : Save.UnlockedBossBlueprints.Contains(Definition->UnlocksWeaponId);
        SacrificeButton->SetIsEnabled(!bUnlocked);
        CastChecked<UTextBlock>(SacrificeButton->GetChildAt(0))->SetText(FText::FromString(bUnlocked
            ? TEXT("已永久解锁") : bWhetblade ? TEXT("献祭砥石") : TEXT("献祭追忆")));
    }
}

bool UDarkerInventoryScreenWidget::Hit(FVector2D Absolute, K& Kind, FIntPoint& Cell) const
{
    for (const auto& Pair : Grids)
    {
        const FGeometry& Geometry = Pair.Value->GetCachedGeometry();
        if (!Geometry.IsUnderLocation(Absolute))
            continue;
        const FVector2D Local = Geometry.AbsoluteToLocal(Absolute);
        if (Local.X < 0 || Local.Y < 0)
            continue;
        Kind = Pair.Key;
        if (Kind == K::Equipment)
        {
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Paperdoll); ++Index)
            {
                const FVector2D Offset = Local - Paperdoll[Index].Origin * PaperdollScale;
                const FVector2D Extent = Paperdoll[Index].Extent * PaperdollScale;
                if (Offset.X >= 0 && Offset.Y >= 0 && Offset.X < Extent.X && Offset.Y < Extent.Y)
                {
                    Cell = {Index,0};
                    return true;
                }
            }
            return false;
        }
        const float Pitch = GridCellSize(Kind);
        Cell = FIntPoint(FMath::FloorToInt(Local.X / Pitch), FMath::FloorToInt(Local.Y / Pitch));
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
    FVector2D Size = FVector2D(Proposed.Size()) * CellSize;
    if (DropCell(CursorPosition, Target, Cell))
    {
        FDarkerInventoryState Preview = Inventory();
        FString Error;
        bValid = Preview.Move(SelectedContainer, Target, SelectedId, Cell, bRotated, Error);
        Size = GridExtent(Target, Cell, Proposed.Size(Target == K::Equipment));
        const auto& GridGeo = Grids.FindChecked(Target)->GetCachedGeometry();
        Start = Geometry.AbsoluteToLocal(GridGeo.LocalToAbsolute(GridOrigin(Target, Cell)));
    }
    const FLinearColor Color = bValid ? FLinearColor(0.32f, 0.72f, 0.36f, 0.55f) : FLinearColor(0.82f, 0.24f, 0.18f, 0.55f);
    FSlateDrawElement::MakeBox(DrawList, Top + 1,
        Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start)),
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
        if (From == K::Loot && To == K::Backpack && Controller() && Controller()->GetActiveLootContainer()
            && Controller()->GetNetMode() != NM_Standalone)
        {
            Controller()->ServerRequestTakeLootItem(Controller()->GetActiveLootContainer(), Id);
            ShowMessage(TEXT("◆ 已向服务器请求拾取。"), false);
            Refresh();
            return;
        }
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

void UDarkerInventoryScreenWidget::Sacrifice()
{
    const auto* Entry = Selection();
    const auto* Definition = Entry ? DarkerItems::Find(Entry->Item.ItemId) : nullptr;
    if (!Definition) return;
    auto* Game = Controller()->GetGameInstance<UDarkerGameInstance>();
    FString Error;
    const bool bDone = Definition->Category == EDarkerItemCategory::Whetblade
        ? Game->SacrificeWhetblade(SelectedId, Error) : Game->SacrificeRemembrance(SelectedId, Error);
    ShowMessage(bDone ? TEXT("已献祭并永久解锁。") : Error, !bDone);
    Refresh();
}

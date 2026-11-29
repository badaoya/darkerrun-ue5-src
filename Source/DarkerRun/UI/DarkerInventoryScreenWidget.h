#pragma once

#include "Items/DarkerInventoryContainer.h"
#include "UI/DarkerModalWidget.h"
#include "DarkerInventoryScreenWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UTextBlock;
class UVerticalBox;

UCLASS()
class UDarkerInventoryScreenWidget : public UDarkerModalWidget
{
    GENERATED_BODY()
public:
    void Configure(bool bInExternal, EDarkerContainer InExternal);
    UWidget* GridWidget(EDarkerContainer Container) const;
    float GetCellSize() const { return CellSize; }

protected:
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
    void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& DrawList, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    UCanvasPanel* AddGrid(UVerticalBox& Column, EDarkerContainer Kind, const FString& Title, bool bGold = false);
    void RebuildGrid(EDarkerContainer Kind, UCanvasPanel& Grid);
    void Refresh();
    void UpdateSelection();
    bool Hit(FVector2D Absolute, EDarkerContainer& Kind, FIntPoint& Cell) const;
    bool DropCell(FVector2D Absolute, EDarkerContainer& Kind, FIntPoint& Cell) const;
    void QuickAction(EDarkerContainer From, const FDarkerGridEntry& Entry, bool bPreferPouch);
    void ShowMessage(const FString& Message, bool bError);
    const FDarkerInventoryState& Inventory() const;
    const FDarkerGridEntry* Selection() const;
    void CancelDrag();

    UFUNCTION() void Claim();
    UFUNCTION() void ConfirmReliquary();
    UFUNCTION() void ResolveReliquary();
    UFUNCTION() void CancelConfirmation();

    UPROPERTY() TMap<EDarkerContainer, TObjectPtr<UCanvasPanel>> Grids;
    UPROPERTY() TObjectPtr<UTextBlock> Weight;
    UPROPERTY() TObjectPtr<UTextBlock> GoldText;
    UPROPERTY() TObjectPtr<UTextBlock> SigilText;
    UPROPERTY() TObjectPtr<UTextBlock> EquipmentLabels;
    UPROPERTY() TObjectPtr<UBorder> SelectedIconHost;
    UPROPERTY() TObjectPtr<UTextBlock> SelectedName;
    UPROPERTY() TObjectPtr<UTextBlock> SelectedInfo;
    UPROPERTY() TObjectPtr<UTextBlock> Message;
    UPROPERTY() TObjectPtr<UTextBlock> ConfirmText;
    UPROPERTY() TObjectPtr<UButton> Starter;
    UPROPERTY() TObjectPtr<UButton> Reliquary;
    UPROPERTY() TObjectPtr<UWidget> Confirmation;

    EDarkerContainer External = EDarkerContainer::Loot;
    EDarkerContainer SelectedContainer = EDarkerContainer::Backpack;
    FGuid SelectedId;
    FIntPoint GrabOffset = FIntPoint::ZeroValue;
    FVector2D PressPosition = FVector2D::ZeroVector;
    FVector2D CursorPosition = FVector2D::ZeroVector;
    float CellSize = 48.f;
    bool bExternal = false;
    bool bPressed = false;
    bool bDragging = false;
    bool bRotated = false;
};

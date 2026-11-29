#pragma once

#include "UI/DarkerModalWidget.h"
#include "DarkerRunSummaryWidget.generated.h"

UCLASS()
class UDarkerRunSummaryWidget : public UDarkerModalWidget
{
    GENERATED_BODY()
protected:
    void NativeOnInitialized() override;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    UFUNCTION() void Confirm();
    UPROPERTY() TObjectPtr<class UTextBlock> Status;
};

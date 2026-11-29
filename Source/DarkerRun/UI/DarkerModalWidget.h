#pragma once

#include "Blueprint/UserWidget.h"
#include "DarkerModalWidget.generated.h"

class ADarkerPlayerController;
class UVerticalBox;

UCLASS(Abstract)
class UDarkerModalWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    UVerticalBox* MakePanel(float Width);
    ADarkerPlayerController* Controller() const;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

    UFUNCTION() void Close();
};

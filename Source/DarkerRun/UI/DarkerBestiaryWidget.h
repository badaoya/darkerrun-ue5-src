#pragma once

#include "Extraction/DarkerRunTypes.h"
#include "UI/DarkerModalWidget.h"
#include "DarkerBestiaryWidget.generated.h"

class UButton;
class UMonsterDefinition;
class UVerticalBox;

struct FDarkerRegionUI
{
    EDarkerMap Map;
    const TCHAR* Title;
    const TCHAR* English;
    const TCHAR* Tier;
    const TCHAR* Texture;
    const TCHAR* Threat;
    ECombatStatus Status;
    FName KeyDrops[4];
};

TConstArrayView<FDarkerRegionUI> DarkerRegions();

UCLASS()
class UDarkerBestiaryWidget : public UDarkerModalWidget
{
    GENERATED_BODY()

public:
    void SelectMap(EDarkerMap Map);

protected:
    void NativeOnInitialized() override;

private:
    void SelectMonster(int32 Index);
    UPROPERTY() TObjectPtr<UVerticalBox> List;
    UPROPERTY() TObjectPtr<UVerticalBox> Dossier;
    UPROPERTY() TArray<TObjectPtr<UButton>> Tabs;
    UPROPERTY() TArray<TObjectPtr<UButton>> Choices;
    UPROPERTY() TArray<TObjectPtr<UMonsterDefinition>> Monsters;
};

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/DarkerInventoryContainer.h"
#include "DarkerRunInventoryComponent.generated.h"

UCLASS(ClassGroup=(DarkerRun))
class DARKERRUN_API UDarkerRunInventoryComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UDarkerRunInventoryComponent();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void ResetRunBackpack(int32 Width = 6, int32 Height = 5);
    bool TryServerAddEntry(const FDarkerGridEntry& Entry, FString& OutError);
    int32 CountItem(FName ItemId) const;
    bool ContainsInstance(FGuid InstanceId) const;
    const FDarkerInventoryContainer& GetBackpack() const { return Backpack; }
    FDarkerInventoryContainer& GetMutableBackpack() { return Backpack; }
    int32 GetRevision() const { return ReplicatedRevision; }

private:
    UFUNCTION() void OnRep_ReplicatedEntries();
    void SyncReplicationFromBackpack();

    FDarkerInventoryContainer Backpack;
    UPROPERTY(ReplicatedUsing=OnRep_ReplicatedEntries) TArray<FDarkerGridEntry> ReplicatedEntries;
    UPROPERTY(Replicated) int32 ReplicatedRevision = 0;
};

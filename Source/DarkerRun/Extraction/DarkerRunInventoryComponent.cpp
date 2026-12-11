#include "Extraction/DarkerRunInventoryComponent.h"
#include "Net/UnrealNetwork.h"

UDarkerRunInventoryComponent::UDarkerRunInventoryComponent()
{
    SetIsReplicatedByDefault(true);
    Backpack = FDarkerInventoryContainer(FIntPoint(6, 5));
}

void UDarkerRunInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UDarkerRunInventoryComponent, ReplicatedEntries, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UDarkerRunInventoryComponent, ReplicatedRevision, COND_OwnerOnly);
}

void UDarkerRunInventoryComponent::ResetRunBackpack(int32 Width, int32 Height)
{
    if (GetOwner() && GetOwner()->GetWorld() && !GetOwner()->HasAuthority())
        return;
    Backpack = FDarkerInventoryContainer(FIntPoint(Width, Height));
    SyncReplicationFromBackpack();
}

bool UDarkerRunInventoryComponent::TryServerAddEntry(const FDarkerGridEntry& Entry, FString& OutError)
{
    if (GetOwner() && GetOwner()->GetWorld() && !GetOwner()->HasAuthority())
    {
        OutError = TEXT("仅服务器有权修改局内背包。");
        return false;
    }
    if (!Backpack.Insert(Entry.Item, Entry.bRotated))
    {
        OutError = TEXT("背包空间不足。");
        return false;
    }
    SyncReplicationFromBackpack();
    return true;
}

int32 UDarkerRunInventoryComponent::CountItem(FName ItemId) const
{
    return Backpack.Count(ItemId);
}

bool UDarkerRunInventoryComponent::ContainsInstance(FGuid InstanceId) const
{
    return Backpack.Find(InstanceId) != nullptr;
}

void UDarkerRunInventoryComponent::SyncReplicationFromBackpack()
{
    ReplicatedEntries = Backpack.Entries;
    ++ReplicatedRevision;
}

void UDarkerRunInventoryComponent::OnRep_ReplicatedEntries()
{
    Backpack = FDarkerInventoryContainer(FIntPoint(6, 5));
    Backpack.Entries = ReplicatedEntries;
    Backpack.Version = ReplicatedRevision;
}

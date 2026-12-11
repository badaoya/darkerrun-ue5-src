#include "Extraction/LootContainerActor.h"
#include "CombatAttributeComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float ChestLidOpenPitch = -102.f;
constexpr float ChestLidSpeed = 4.2f;
}

ALootContainerActor::ALootContainerActor()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(15.f);

    Chest = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chest"));
    SetRootComponent(Chest);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BaseMesh(
        TEXT("/Game/MultistoryDungeons/Meshes/Props/Treasure_Chest_Base_01.Treasure_Chest_Base_01"));
    if (BaseMesh.Succeeded())
        Chest->SetStaticMesh(BaseMesh.Object);
    Chest->SetCollisionProfileName(TEXT("BlockAll"));

    LidPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LidPivot"));
    LidPivot->SetupAttachment(Chest);
    LidPivot->SetRelativeLocation(FVector(0.f, -38.f, 52.f));

    Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
    Lid->SetupAttachment(LidPivot);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LidMesh(
        TEXT("/Game/MultistoryDungeons/Meshes/Props/Treasure_Chest_lid_01.Treasure_Chest_lid_01"));
    if (LidMesh.Succeeded())
        Lid->SetStaticMesh(LidMesh.Object);
    Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALootContainerActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ALootContainerActor, ContainerId);
    DOREPLIFETIME(ALootContainerActor, CorpseId);
    DOREPLIFETIME(ALootContainerActor, bOpened);
    DOREPLIFETIME(ALootContainerActor, ActiveLooter);
    DOREPLIFETIME(ALootContainerActor, ReplicatedEntries);
}

void ALootContainerActor::BeginPlay()
{
    Super::BeginPlay();
    LidOpenAlpha = bOpened ? 1.f : 0.f;
    UpdateLidTransform();
}

void ALootContainerActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority())
        ValidateAndExpireLock();
    const float Target = bOpened ? 1.f : 0.f;
    if (!FMath::IsNearlyEqual(LidOpenAlpha, Target, 0.001f))
    {
        LidOpenAlpha = FMath::FInterpConstantTo(LidOpenAlpha, Target, DeltaSeconds, ChestLidSpeed);
        UpdateLidTransform();
    }
}

void ALootContainerActor::UpdateLidTransform()
{
    if (LidPivot)
    {
        const float Smooth = FMath::SmoothStep(0.f, 1.f, LidOpenAlpha);
        LidPivot->SetRelativeRotation(FRotator(0.f, 0.f, ChestLidOpenPitch * Smooth));
    }
}

void ALootContainerActor::OnRep_Opened()
{
    UpdateLidTransform();
}

void ALootContainerActor::OnRep_Entries()
{
    ServerContents = FDarkerInventoryContainer(FIntPoint(6, 4));
    ServerContents.Entries = ReplicatedEntries;
}

void ALootContainerActor::SyncReplicatedEntries()
{
    ReplicatedEntries = ServerContents.Entries;
    if (GetWorld()) ForceNetUpdate();
}

bool ALootContainerActor::CanInteract(const APawn& Pawn) const
{
    if (const auto* Combat = Pawn.FindComponentByClass<UCombatAttributeComponent>(); Combat && Combat->GetHP() <= 0.f)
        return false;
    const FVector Offset = GetActorLocation() - Pawn.GetActorLocation();
    if (Offset.SizeSquared2D() >= FMath::Square(double(InteractionDistance)) || FMath::Abs(Offset.Z) >= 170.)
        return false;

    if (GetWorld())
    {
        FVector Eye;
        FRotator Facing;
        Pawn.GetActorEyesViewPoint(Eye, Facing);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerLoot), false, &Pawn);
        Query.AddIgnoredActor(this);
        if (GetWorld()->LineTraceTestByChannel(Eye, GetActorLocation() + FVector(0, 0, 45), ECC_Visibility, Query))
            return false;
    }
    return true;
}

void ALootContainerActor::SetOpened()
{
    if (GetWorld() && !HasAuthority())
        return;
    bOpened = true;
    UpdateLidTransform();
    if (GetWorld()) ForceNetUpdate();
}

void ALootContainerActor::InitializeServerContents(const FDarkerInventoryContainer& InitialContents)
{
    if (GetWorld() && !HasAuthority())
        return;
    ServerContents = InitialContents;
    SyncReplicatedEntries();
}

void ALootContainerActor::SeedDefaultServerContents()
{
    if (GetWorld() && !HasAuthority())
        return;
    FDarkerInventoryState Temp;
    Temp.SeedLoot();
    ServerContents = Temp.Loot;
    SyncReplicatedEntries();
}

void ALootContainerActor::ValidateAndExpireLock()
{
    if (!ActiveLooter)
        return;
    if (!IsValid(ActiveLooter) || ActiveLooter->IsPendingKillPending())
    {
        ActiveLooter = nullptr;
        ForceNetUpdate();
        return;
    }
    const APawn* LooterPawn = ActiveLooter->GetPawn();
    if (!IsValid(LooterPawn))
    {
        ActiveLooter = nullptr;
        ForceNetUpdate();
        return;
    }
    if (const auto* Combat = LooterPawn->FindComponentByClass<UCombatAttributeComponent>(); Combat && Combat->GetHP() <= 0.f)
    {
        ActiveLooter = nullptr;
        ForceNetUpdate();
        return;
    }
    if (FVector::DistSquared2D(LooterPawn->GetActorLocation(), GetActorLocation()) > FMath::Square(double(AutoReleaseDistance)))
    {
        ActiveLooter = nullptr;
        ForceNetUpdate();
    }
}

bool ALootContainerActor::IsLockedByOther(const APlayerController* Requester) const
{
    return IsValid(ActiveLooter) && ActiveLooter.Get() != Requester;
}

bool ALootContainerActor::TryServerBeginLoot(APlayerController* Requester, FString& OutError)
{
    if (GetWorld() && !HasAuthority())
    {
        OutError = TEXT("仅服务器有权开启宝箱。");
        return false;
    }
    ValidateAndExpireLock();
    if (!IsValid(Requester) || !IsValid(Requester->GetPawn()))
    {
        OutError = TEXT("无效的搜刮者。");
        return false;
    }
    if (!CanInteract(*Requester->GetPawn()))
    {
        OutError = TEXT("距离过远或视线受阻，无法搜刮。");
        return false;
    }
    if (IsLockedByOther(Requester))
    {
        OutError = TEXT("宝箱正被其他冒险者搜刮中。");
        return false;
    }
    ActiveLooter = Requester;
    bOpened = true;
    UpdateLidTransform();
    if (GetWorld()) ForceNetUpdate();
    return true;
}

void ALootContainerActor::ServerEndLoot(APlayerController* Requester)
{
    if (GetWorld() && !HasAuthority())
        return;
    if (!Requester || ActiveLooter.Get() == Requester)
    {
        ActiveLooter = nullptr;
        if (GetWorld()) ForceNetUpdate();
    }
}

void ALootContainerActor::ServerReleaseLockIfOwner(APlayerController* Requester)
{
    ServerEndLoot(Requester);
}

bool ALootContainerActor::TryServerTakeItem(APlayerController* Requester, FGuid ItemId,
    FDarkerInventoryContainer& TargetBackpack, FDarkerGridEntry& OutTaken, FString& OutError)
{
    if (GetWorld() && !HasAuthority())
    {
        OutError = TEXT("仅服务器有权转移战利品。");
        return false;
    }
    ValidateAndExpireLock();
    if (!IsValid(Requester) || !IsValid(Requester->GetPawn()))
    {
        OutError = TEXT("无效的搜刮者。");
        return false;
    }
    if (ActiveLooter.Get() != Requester)
    {
        OutError = TEXT("未持有该宝箱的搜刮锁。");
        return false;
    }
    if (!CanInteract(*Requester->GetPawn()))
    {
        ActiveLooter = nullptr;
        if (GetWorld()) ForceNetUpdate();
        OutError = TEXT("已离开宝箱交互范围。");
        return false;
    }
    const int32 Index = ServerContents.Entries.IndexOfByPredicate([ItemId](const FDarkerGridEntry& Entry)
    {
        return Entry.Item.InstanceId == ItemId;
    });
    if (Index == INDEX_NONE)
    {
        OutError = TEXT("该物品已被拾取或不存在。");
        return false;
    }

    const FDarkerGridEntry Candidate = ServerContents.Entries[Index];
    if (!TargetBackpack.Insert(Candidate.Item, Candidate.bRotated))
    {
        OutError = TEXT("背包空间不足。");
        return false;
    }
    ServerContents.Entries.RemoveAt(Index);
    ++ServerContents.Version;
    OutTaken = Candidate;
    SyncReplicatedEntries();
    return true;
}

FString ALootContainerActor::GetPromptText(const APlayerController* Viewer) const
{
    if (IsLockedByOther(Viewer))
        return TEXT("宝箱正被其他冒险者搜刮中");
    return CorpseId.IsNone() ? TEXT("[E] 搜刮战利品宝箱") : TEXT("[E] 搜刮尸体战利品");
}

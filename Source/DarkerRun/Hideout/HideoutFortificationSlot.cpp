#include "Hideout/HideoutFortificationSlot.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AHideoutFortificationSlot::AHideoutFortificationSlot()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(10.f);

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("FortificationRoot"));
    SetRootComponent(Root);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlinthMesh(
        TEXT("/Game/DepthsBelow/Geometry/Props/Statues/SM_StatuePlinth01.SM_StatuePlinth01"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TorchPostMesh(
        TEXT("/Game/DepthsBelow/Geometry/Props/CandleHolders/SM_Torch01.SM_Torch01"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FenceMesh(
        TEXT("/Game/DepthsBelow/Geometry/Props/Fence/SM_FenceDoor01.SM_FenceDoor01"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> DarkStone(TEXT("/Game/Hideout/Art/M_BlackStone.M_BlackStone"));

    auto MakePart = [&](const TCHAR* Name, UStaticMesh* MeshAsset, FVector Offset, FRotator Rot, FVector Scale, bool bBlock, bool bOverrideMat)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(Root);
        Part->SetRelativeLocation(Offset);
        Part->SetRelativeRotation(Rot);
        Part->SetRelativeScale3D(Scale);
        if (MeshAsset)
            Part->SetStaticMesh(MeshAsset);
        if (bOverrideMat && DarkStone.Succeeded())
            Part->SetMaterial(0, DarkStone.Object);
        Part->SetCollisionProfileName(bBlock ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
        Part->SetGenerateOverlapEvents(false);
        return Part;
    };

    // Carved Gothic low stone foundation sill + twin wrought-iron wall torch sconces marking each defense build slot.
    BaseAnchorMesh = MakePart(TEXT("BaseAnchor"), PlinthMesh.Succeeded() ? PlinthMesh.Object : CubeMesh.Object,
        FVector(12.f, 0.f, 0.f), FRotator::ZeroRotator, PlinthMesh.Succeeded() ? FVector(0.32f, 1.15f, 0.14f) : FVector(0.28f, 1.45f, 0.08f),
        false, !PlinthMesh.Succeeded());
    LeftPostMesh = MakePart(TEXT("LeftPost"), TorchPostMesh.Succeeded() ? TorchPostMesh.Object : CubeMesh.Object,
        FVector(12.f, -68.f, 115.f), FRotator(14.f, 0.f, 0.f), TorchPostMesh.Succeeded() ? FVector(0.95f) : FVector(0.14f, 0.14f, 1.2f),
        false, !TorchPostMesh.Succeeded());
    RightPostMesh = MakePart(TEXT("RightPost"), TorchPostMesh.Succeeded() ? TorchPostMesh.Object : CubeMesh.Object,
        FVector(12.f, 68.f, 115.f), FRotator(14.f, 0.f, 0.f), TorchPostMesh.Succeeded() ? FVector(0.95f) : FVector(0.14f, 0.14f, 1.2f),
        false, !TorchPostMesh.Succeeded());
    StructureMesh = MakePart(TEXT("Structure"), FenceMesh.Succeeded() ? FenceMesh.Object : CubeMesh.Object,
        FVector(4.f, -66.f, 0.f), FRotator(0.f, 90.f, 0.f), FenceMesh.Succeeded() ? FVector(0.82f, 0.85f, 0.62f) : FVector(0.18f, 1.32f, 1.80f),
        false, !FenceMesh.Succeeded());
    StructureMesh->SetVisibility(false);
}

void AHideoutFortificationSlot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHideoutFortificationSlot, SlotId);
    DOREPLIFETIME(AHideoutFortificationSlot, DisplayName);
    DOREPLIFETIME(AHideoutFortificationSlot, Kind);
    DOREPLIFETIME(AHideoutFortificationSlot, Tier);
    DOREPLIFETIME(AHideoutFortificationSlot, Integrity);
    DOREPLIFETIME(AHideoutFortificationSlot, MaxIntegrity);
}

void AHideoutFortificationSlot::InitializeSlot(FName InSlotId, const FText& InDisplayName, EHideoutFortificationKind InKind)
{
    if (GetWorld() && !HasAuthority())
        return;
    SlotId = InSlotId;
    DisplayName = InDisplayName;
    Kind = InKind;
    Tier = 0;
    Integrity = 0.f;
    MaxIntegrity = 0.f;
    RefreshVisuals();
}

bool AHideoutFortificationSlot::TryApplyUpgrade(int32 NewTier, float NewMaxIntegrity, FString& OutError)
{
    if (GetWorld() && !HasAuthority())
    {
        OutError = TEXT("仅服务器有权升级营地防线。");
        return false;
    }
    if (NewTier < 1 || NewTier > MaxTier || NewTier <= Tier)
    {
        OutError = TEXT("无效的防线升级等级。");
        return false;
    }
    if (!FMath::IsFinite(NewMaxIntegrity) || NewMaxIntegrity <= 0.f)
    {
        OutError = TEXT("无效的防线耐久上限。");
        return false;
    }
    Tier = NewTier;
    MaxIntegrity = NewMaxIntegrity;
    Integrity = NewMaxIntegrity;
    RefreshVisuals();
    if (GetWorld()) ForceNetUpdate();
    return true;
}

bool AHideoutFortificationSlot::ApplyRaidDamage(float Damage, float& OutRemainingIntegrity)
{
    OutRemainingIntegrity = Integrity;
    if (GetWorld() && !HasAuthority())
        return false;
    if (Tier <= 0 || Integrity <= 0.f || !FMath::IsFinite(Damage) || Damage <= 0.f)
        return false;
    Integrity = FMath::Max(0.f, Integrity - Damage);
    OutRemainingIntegrity = Integrity;
    RefreshVisuals();
    if (GetWorld()) ForceNetUpdate();
    return true;
}

void AHideoutFortificationSlot::RepairFull()
{
    if (GetWorld() && !HasAuthority())
        return;
    if (Tier > 0 && MaxIntegrity > 0.f)
    {
        Integrity = MaxIntegrity;
        RefreshVisuals();
        if (GetWorld()) ForceNetUpdate();
    }
}

void AHideoutFortificationSlot::OnRep_FortificationState()
{
    RefreshVisuals();
}

void AHideoutFortificationSlot::RefreshVisuals()
{
    const bool bBuilt = Tier > 0 && Integrity > 0.f;
    if (StructureMesh)
    {
        StructureMesh->SetVisibility(bBuilt);
        StructureMesh->SetCollisionEnabled(bBuilt ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        const bool bIsFence = StructureMesh->GetStaticMesh() && StructureMesh->GetStaticMesh()->GetName().Contains(TEXT("Fence"));
        if (bIsFence)
        {
            const float HeightScale = Kind == EHideoutFortificationKind::Barricade ? 0.45f : (0.58f + 0.06f * Tier);
            StructureMesh->SetRelativeLocation(FVector(4.f, -66.f, 0.f));
            StructureMesh->SetRelativeScale3D(FVector(0.82f, 0.85f + 0.08f * Tier, HeightScale));
        }
        else
        {
            const float HeightScale = Kind == EHideoutFortificationKind::Barricade ? 0.95f : (1.55f + 0.15f * Tier);
            StructureMesh->SetRelativeLocation(FVector(0.f, 0.f, HeightScale * 50.f));
            StructureMesh->SetRelativeScale3D(FVector(0.16f + 0.04f * Tier, 1.32f, HeightScale));
        }
    }
}

bool AHideoutFortificationSlot::CanInteract(const APawn& Pawn) const
{
    const FVector Offset = GetActorLocation() - Pawn.GetActorLocation();
    return Offset.Size2D() <= InteractionDistance && FMath::Abs(Offset.Z) < 180.f;
}

FString AHideoutFortificationSlot::GetPromptText() const
{
    const FString Name = DisplayName.IsEmpty() ? SlotId.ToString() : DisplayName.ToString();
    if (Tier <= 0)
        return FString::Printf(TEXT("[E] 防线槽位 · %s（Lv0 · 待阶段 3 建造）"), *Name);
    return FString::Printf(TEXT("[E] 防线工事 · %s（Lv%d · 耐久 %.0f/%.0f）"), *Name, Tier, Integrity, MaxIntegrity);
}

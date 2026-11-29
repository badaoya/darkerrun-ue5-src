#include "Extraction/LootContainerActor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

ALootContainerActor::ALootContainerActor()
{
    Chest = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chest"));
    SetRootComponent(Chest);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(
        TEXT("/Game/Medieval/Meshes/Props/Box/SM_Prop_Wood_Box_A1.SM_Prop_Wood_Box_A1"));
    if (Mesh.Succeeded())
        Chest->SetStaticMesh(Mesh.Object);
    Chest->SetCollisionProfileName(TEXT("BlockAll"));
}

bool ALootContainerActor::CanInteract(const APawn& Pawn) const
{
    const FVector Offset = GetActorLocation() - Pawn.GetActorLocation();
    if (Offset.SizeSquared2D() >= FMath::Square(220.) || FMath::Abs(Offset.Z) >= 170.)
        return false;

    FVector Eye;
    FRotator Facing;
    Pawn.GetActorEyesViewPoint(Eye, Facing);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerLoot), false, &Pawn);
    Query.AddIgnoredActor(this);
    return !GetWorld()->LineTraceTestByChannel(Eye, GetActorLocation() + FVector(0,0,45), ECC_Visibility, Query);
}

void ALootContainerActor::SetOpened()
{
    if (auto* OpenMesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/Medieval/Meshes/Props/Box/SM_Prop_Wood_Box_A1_Open.SM_Prop_Wood_Box_A1_Open")))
        Chest->SetStaticMesh(OpenMesh);
}

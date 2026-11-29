#include "TavernRoom.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"

namespace
{
    // BP_Building_C8 faces west. Positions below are in house-local centimeters,
    // with Z measured from the walkable floor of its main room.
    FVector RoomPosition(double X, double Y, double Height)
    {
        return FVector(4213.29557 - X, -39336.1671 - Y, -12155.87676 + Height);
    }
}

FTransform FTavernRoom::StartTransform()
{
    return FTransform(FRotator(0, -172.5, 0), RoomPosition(30, -355, 98));
}

FVector FTavernRoom::DepartureLocation()
{
    return RoomPosition(235, -326, 95);
}

void FTavernRoom::Furnish(UWorld* World)
{
    if (!World || !World->GetMapName().EndsWith(TEXT("FC_Map_Medieval"))) return;

    FActorSpawnParameters Params;
    Params.Name = TEXT("VillageTavernFurnishings");
    Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Required_ReturnNull;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AActor* Room = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
    if (!Room) return;
    auto* Root = NewObject<USceneComponent>(Room);
    Room->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(RoomPosition(0, 0, 0));

    auto Place = [&](const TCHAR* Asset, double X, double Y, double Height, float Yaw, bool bSolid = true)
    {
        const FString Path = FString(TEXT("/Game/Medieval/Meshes/Props/")) + Asset;
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPackageName::GetShortName(Path)));
        if (!ensureMsgf(Mesh, TEXT("Missing tavern mesh %s"), *Path)) return;
        auto* Component = NewObject<UStaticMeshComponent>(Room);
        Room->AddInstanceComponent(Component);
        Component->SetupAttachment(Root);
        Component->SetStaticMesh(Mesh);
        Component->SetRelativeLocationAndRotation(FVector(-X, -Y, Height), FRotator(0, 180.f + Yaw, 0));
        Component->SetGenerateOverlapEvents(false);
        Component->SetCollisionProfileName(bSolid ? FName(TEXT("BlockAll")) : FName(TEXT("NoCollision")));
        Component->RegisterComponent();
    };
    auto Light = [&](double X, double Y, double Height, float Candelas, float Radius)
    {
        auto* Component = NewObject<UPointLightComponent>(Room);
        Room->AddInstanceComponent(Component);
        Component->SetupAttachment(Root);
        Component->SetRelativeLocation(FVector(-X, -Y, Height));
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetIntensityUnits(ELightUnits::Candelas);
        Component->SetIntensity(Candelas);
        Component->SetLightColor(FLinearColor(1.f, .57f, .27f));
        Component->SetAttenuationRadius(Radius);
        Component->SetSourceRadius(12.f);
        Component->RegisterComponent();
    };

    // The existing building supplies the benches, beds, storage, walls and roof.
    // The long counter faces the approach, leaving a clear aisle on the near side.
    Place(TEXT("Table_Chair/SM_Prop_Table_Chair_B_Table"), 405, -325, 0, 90);
    Place(TEXT("Fire/SM_Prop_Table_Metal_Candle1"), 405, -220, 95, 28, false);
    Place(TEXT("Fire/SM_Prop_Table_Metal_Candle2"), 407, -422, 95, -18, false);
    Place(TEXT("Barrel_Bucket_Box/SM_Prop_Wood_Barrel_A1"), 595, -272, 0, 25);
    Place(TEXT("Barrel_Bucket_Box/SM_Prop_Wood_Barrel_A2"), 595, -395, 0, -10);
    Place(TEXT("Table_Chair/SM_Prop_Table_Chair_A_Table1"), -158, -152, 0, 2);
    Place(TEXT("Table_Chair/SM_Prop_Table_Chair_A_Stool1"), -153, -65, 0, -6);
    Place(TEXT("Table_Chair/SM_Prop_Table_Chair_A_Stool1"), -151, -245, 0, 10);
    Place(TEXT("Fire/SM_Prop_Table_Metal_Candle1"), -158, -152, 80.8, 70, false);
    Place(TEXT("Fire/SM_Prop_Chandelier_Tavern"), 235, -326, 729, -5, false);

    Light(404, -223, 145, .22f, 385);
    Light(404, -420, 145, .22f, 385);
    Light(-158, -152, 130, 2, 385);
    Light(235, -326, 466, 4, 760);
}

#include "Game/DarkerGameMode.h"
#include "CombatAttributeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "EngineUtils.h"
#include "Extraction/LootContainerActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Monsters/CaveTrollBossCharacter.h"
#include "Monsters/MonsterCharacter.h"
#include "WeaponAnimProfile.h"

namespace
{
struct FMonsterPlacement
{
    const TCHAR* SpawnId;
    const TCHAR* MonsterId;
    TArray<FIntPoint> Offsets;
};

// The M3/M4 keys stay stable so an active older expedition can restore its corpses.
const FMonsterPlacement DepthsEncounters[] =
{
    {TEXT("guard_shield"), TEXT("m_shield_guard"), {{330, 0}, {275, 0}}},
    {TEXT("heavy_axeman"), TEXT("m_crypt_warden"), {{900, 0}, {775, 160}, {690, -135}, {630, 0}}},
    {TEXT("dungeon_raider"), TEXT("m_skeleton"), {{1050, -120}, {865, 225}, {790, -190}}},
    {TEXT("depths_crossbow"), TEXT("m_crossbow"), {{1150, 140}, {1000, -195}, {735, 255}}},
    {TEXT("depths_walden"), TEXT("b_tomb_knight"), {{1360, 0}, {1240, -160}, {970, 100}, {640, 140}}},
};

const FMonsterPlacement VillageEncounters[] =
{
    {TEXT("village_raider_road"), TEXT("m_raider"), {{440, 0}, {410, 220}, {360, 0}}},
    {TEXT("village_raider_square"), TEXT("m_blood_zealot"), {{1120, 380}, {870, -390}, {880, 0}}},
    {TEXT("village_hound"), TEXT("m_plague_hound"), {{660, -225}, {640, 275}, {590, 0}}},
    {TEXT("village_executioner"), TEXT("m_executioner"), {{1230, -250}, {1090, 80}, {840, 285}}},
    {TEXT("village_mordred"), TEXT("b_blood_prelate"), {{1510, 100}, {1290, 0}, {980, -265}, {820, 110}}},
};

const FMonsterPlacement VaultEncounters[] =
{
    {TEXT("guard_shield"), TEXT("m_frost_lancer"), {{350, 0}, {270, 160}, {265, 0}, {0, -310}}},
    {TEXT("heavy_axeman"), TEXT("m_heavy_axe"), {{650, 0}, {530, -135}, {470, 150}, {432, 0}, {0, 340}}},
    {TEXT("vault_banshee"), TEXT("m_banshee"), {{820, -195}, {644, 185}, {470, -185}}},
    {TEXT("vault_bladehand"), TEXT("m_bladehand"), {{1100, 0}, {840, 80}, {580, 200}}},
    {TEXT("vault_artos"), TEXT("b_ghost_king"), {{1340, 0}, {1030, 135}, {760, -145}, {550, 10}}},
};

const FMonsterPlacement PrisonEncounters[] =
{
    {TEXT("cave_troll_boss"), TEXT("b_cave_troll"), {{680, 0}, {820, 270}, {580, -240}, {575, 245},
        {510, 0}, {0, 520}, {0, -525}, {-580, 0}, {-385, 435}, {400, 290}}},
    {TEXT("heavy_axeman"), TEXT("m_jailer"), {{-150, -305}, {0, -360}, {-195, 370}, {0, 390}}},
    {TEXT("prison_inmate"), TEXT("m_rot_prisoner"), {{-560, -220}, {-390, -160}, {510, 345}}},
    {TEXT("prison_hound"), TEXT("m_hellhound"), {{-535, 350}, {260, -460}, {430, 335}}},
    {TEXT("prison_cyclops"), TEXT("m_cyclops"), {{970, 345}, {910, 410}, {775, -300}, {540, 415}}},
};

TArrayView<const FMonsterPlacement> EncounterTable(EDarkerMap Map)
{
    switch (Map)
    {
    case EDarkerMap::DepthsBelow: return DepthsEncounters;
    case EDarkerMap::ChurchVillage: return VillageEncounters;
    case EDarkerMap::Multistory: return VaultEncounters;
    case EDarkerMap::Prison: return PrisonEncounters;
    default: return {};
    }
}

void AddEncounterLight(UWorld& World, FVector At, float Intensity, float Radius, FLinearColor Color)
{
    if (auto* Fixture = World.SpawnActor<APointLight>(At, FRotator::ZeroRotator))
    {
        auto* Light = Fixture->PointLightComponent.Get();
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(Intensity);
        Light->SetLightColor(Color);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(48.f);
        Light->SetVolumetricScatteringIntensity(.07f);
        Light->SetCastShadows(false);
    }
}
}

void ADarkerGameMode::PrepareMonsters(const APawn& Pawn)
{
    if (IsStage2BenchmarkWorld())
    {
        EnsureStage2DungeonSegment();
        return;
    }
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance || !Instance->IsExpedition()) return;
    UWorld* World = GetWorld();
    if (World->GetTimeSeconds() < NextCorpseRetry) return;
    NextCorpseRetry = World->GetTimeSeconds() + .5f;
    for (const auto& Saved : Instance->GetInventory().Corpses)
        if (!Monsters.Contains(Saved.Key) && !CorpseActors.Contains(Saved.Key))
            PlaceCorpse(Saved.Key, Saved.Value);

    const auto* Player = Cast<ADarkSwordCharacter>(&Pawn);
    if (bPlacedMonsters || !Player || !Player->GetCharacterMovement()->IsMovingOnGround()) return;
    const auto Map = Instance->GetCurrentMap();
    const auto Encounters = EncounterTable(Map);
    if (Encounters.IsEmpty()) return;
    if (!bSetEncounterAnchor)
    {
        bSetEncounterAnchor = true;
        EncounterAnchor = Pawn.GetActorLocation();
        EncounterForward = Pawn.GetActorForwardVector().GetSafeNormal2D();
        const FVector Right = FVector::CrossProduct(FVector::UpVector, EncounterForward);
        if (Map == EDarkerMap::ChurchVillage)
            AddEncounterLight(*World, EncounterAnchor + EncounterForward * 75. + Right * 190. + FVector(0, 0, 120),
                68.f, 650.f, FLinearColor(1.f, .83f, .66f));
        else if (Map == EDarkerMap::Multistory)
        {
            AddEncounterLight(*World, EncounterAnchor + EncounterForward * 145. + Right * 205. + FVector(0, 0, 145),
                130.f, 1250.f, FLinearColor(1.f, .73f, .45f));
            AddEncounterLight(*World, EncounterAnchor + EncounterForward * 650. - Right * 210. + FVector(0, 0, 165),
                95.f, 1200.f, FLinearColor(.69f, .80f, 1.f));
        }
        else if (Map == EDarkerMap::Prison)
        {
            for (TActorIterator<ADirectionalLight> It(World); It; ++It)
            {
                auto* Light = It->FindComponentByClass<UDirectionalLightComponent>();
                if (Light && Light->Mobility == EComponentMobility::Movable)
                {
                    Light->SetIntensity(Light->Intensity * .40f);
                    Light->SetLightColor(FLinearColor(.68f, .78f, 1.f));
                }
            }
            AddEncounterLight(*World, EncounterAnchor + EncounterForward * 400. + Right * 220. + FVector(0, 0, 240),
                235.f, 1600.f, FLinearColor(1.f, .55f, .26f));
        }
    }

    const FVector Right = FVector::CrossProduct(FVector::UpVector, EncounterForward);
    bool bAllPlaced = true;
    for (const auto& Entry : Encounters)
    {
        const FName SpawnId(Entry.SpawnId);
        if (Monsters.Contains(SpawnId) || Instance->GetInventory().Corpses.Contains(SpawnId)) continue;
        const bool bTroll = SpawnId == ACaveTrollBossCharacter::SpawnId;
        const auto* Defaults = GetDefault<AMonsterCharacter>()->GetCapsuleComponent();
        auto* Def = UMonsterDefinition::CreateNative(this, Entry.MonsterId);
        if (!Def || Def->MapId != Map || (!bTroll && (!Def->Weapon || !Def->Skin || !Def->Weapon->MatchesSkeleton(*Def->Skin))))
        {
            UE_LOG(LogTemp, Error, TEXT("M7 invalid encounter definition %s"), Entry.MonsterId);
            continue;
        }
        const float HalfHeight = bTroll ? ACaveTrollBossCharacter::CapsuleHalfHeight
            : Defaults->GetUnscaledCapsuleHalfHeight() * Def->VisualScale;
        const float Radius = bTroll ? ACaveTrollBossCharacter::CapsuleRadius
            : Defaults->GetUnscaledCapsuleRadius() * Def->VisualScale;
        const bool bBoss = Def->Rank == EMonsterRank::Boss;
        auto TryPlace = [&](FVector Probe)
        {
            FCollisionQueryParams Query(SCENE_QUERY_STAT(M7EncounterGround), false, &Pawn);
            FHitResult Floor;
            if (!World->LineTraceSingleByChannel(Floor, Probe + FVector(0,0,70), Probe - FVector(0,0,185), ECC_Visibility, Query)
                || Floor.ImpactNormal.Z < .73 || FMath::Abs(Floor.ImpactPoint.Z - (Probe.Z - 93.)) > 90.)
                return false;
            const FVector Standing = Floor.ImpactPoint + FVector(0,0,HalfHeight + 3.f);
            if (World->OverlapBlockingTestByChannel(Standing, FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeCapsule(Radius, HalfHeight), Query)
                || (bBoss && World->LineTraceTestByChannel(EncounterAnchor, Standing, ECC_Visibility, Query)))
                return false;
            if (FVector::DistSquared2D(Standing, Pawn.GetActorLocation()) < FMath::Square(170.)) return false;
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const FRotator Facing(0, (EncounterAnchor - Standing).Rotation().Yaw, 0);
            if (bTroll)
            {
                auto* Boss = World->SpawnActor<ACaveTrollBossCharacter>(ACaveTrollBossCharacter::StaticClass(), Standing, Facing, Params);
                if (!Boss) return false;
                if (!Boss->InitializeBoss()) { Boss->Destroy(); return false; }
                Monsters.Add(SpawnId, Boss);
                return true;
            }
            auto* Mob = World->SpawnActor<AMonsterCharacter>(AMonsterCharacter::StaticClass(), Standing, Facing, Params);
            if (!Mob) return false;
            Mob->Initialize(*Def, SpawnId);
            Monsters.Add(SpawnId, Mob);
            return true;
        };
        bool bPlaced = false;
        for (const FIntPoint Offset : Entry.Offsets)
        {
            if (TryPlace(EncounterAnchor + EncounterForward * Offset.X + Right * Offset.Y))
            {
                bPlaced = true;
                break;
            }
        }
        for (int32 Ring = 0; !bPlaced && Ring < 4; ++Ring)
        {
            for (int32 Angle = 0; !bPlaced && Angle < 24; ++Angle)
            {
                const FVector Direction = EncounterForward.RotateAngleAxis(Angle * 15.f, FVector::UpVector);
                bPlaced = TryPlace(EncounterAnchor + Direction * (450.f + Ring * 185.f));
            }
        }
        bAllPlaced &= bPlaced;
    }
    bPlacedMonsters = bAllPlaced;
    if (bAllPlaced)
        UE_LOG(LogTemp, Display, TEXT("M7 ecology complete map=%d live=%d corpses=%d"),
            static_cast<int32>(Map), Monsters.Num(), CorpseActors.Num());
}

AMonsterCharacter* ADarkerGameMode::FindEngagedBoss(const APawn& Pawn) const
{
    for (const auto& Entry : Monsters)
        if (IsValid(Entry.Value) && Entry.Value->IsEngagedWith(Pawn)) return Entry.Value;
    return nullptr;
}

bool ADarkerGameMode::PlaceCorpse(FName SpawnId, const FDarkerCorpseLoot& LootData)
{
    if (CorpseActors.Contains(SpawnId)) return true;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    FString Error;
    if (!Instance->RecordCorpse(SpawnId, LootData, Error)) return false;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Box = GetWorld()->SpawnActor<ALootContainerActor>(ALootContainerActor::StaticClass(), LootData.Location, FRotator::ZeroRotator, Params);
    if (!Box) return false;
    Box->SetCorpseId(SpawnId);
    CorpseActors.Add(SpawnId, Box);
    UE_LOG(LogTemp, Display, TEXT("M3 corpse %s placed with %d stacks"), *SpawnId.ToString(), LootData.Contents.Entries.Num());
    return true;
}

ALootContainerActor* ADarkerGameMode::FindLoot(const APawn& Pawn) const
{
    ALootContainerActor* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    auto Consider = [&](ALootContainerActor* Box)
    {
        if (!IsValid(Box) || !Box->CanInteract(Pawn)) return;
        const FVector Offset = Box->GetActorLocation() - Pawn.GetActorLocation();
        const double Score = Offset.SizeSquared2D() * (1.4 - .4 * FVector::DotProduct(Offset.GetSafeNormal2D(), Pawn.GetActorForwardVector()));
        if (Score < BestDistance) { Best = Box; BestDistance = Score; }
    };
    Consider(Loot);
    for (const auto& Entry : CorpseActors) Consider(Entry.Value);
    return Best;
}

AMonsterCharacter* ADarkerGameMode::FindEnemy(const APawn& Pawn) const
{
    AMonsterCharacter* Best = nullptr;
    double Closest = FMath::Square(650.);
    for (const auto& Entry : Monsters)
    {
        auto* Mob = Entry.Value.Get();
        if (!IsValid(Mob) || Mob->IsRegionalBoss() || Mob->Combat->GetHP() <= 0.f) continue;
        const FVector Offset = Mob->GetActorLocation() - Pawn.GetActorLocation();
        if (FVector::DotProduct(Offset.GetSafeNormal2D(), Pawn.GetActorForwardVector()) < .28 || Offset.SizeSquared2D() >= Closest) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterHudVisibility), false, &Pawn);
        Query.AddIgnoredActor(Mob);
        if (GetWorld()->LineTraceTestByChannel(Pawn.GetActorLocation(), Mob->GetActorLocation(), ECC_Visibility, Query)) continue;
        Best = Mob;
        Closest = Offset.SizeSquared2D();
    }
    return Best;
}

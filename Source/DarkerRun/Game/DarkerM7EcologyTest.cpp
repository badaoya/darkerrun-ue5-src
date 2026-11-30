#if WITH_DEV_AUTOMATION_TESTS
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Extraction/DarkerRunTypes.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Monsters/MonsterCharacter.h"

namespace
{
struct FEcologyExpectation
{
    const TCHAR* Id;
    EDarkerMap Map;
    float HP;
    float Poise;
    TArray<FName> Drops;
};

// Independent expectations transcribed from UIPreview/js/data.js.
const FEcologyExpectation Catalog[] =
{
    {TEXT("m_skeleton"), EDarkerMap::DepthsBelow, 65.f, 25.f, {TEXT("mat_iron_ore"), TEXT("cons_bandage"), TEXT("currency_gold")}},
    {TEXT("m_shield_guard"), EDarkerMap::DepthsBelow, 100.f, 45.f, {TEXT("t1_round_shield"), TEXT("t1_iron_sword"), TEXT("stone_1")}},
    {TEXT("m_crossbow"), EDarkerMap::DepthsBelow, 60.f, 20.f, {TEXT("cons_throwing_knife"), TEXT("cons_lockpick"), TEXT("stone_1")}},
    {TEXT("m_crypt_warden"), EDarkerMap::DepthsBelow, 240.f, 85.f, {TEXT("reliquary_iron"), TEXT("tali_crag_dagger"), TEXT("t2_chain_hauberk")}},
    {TEXT("b_tomb_knight"), EDarkerMap::DepthsBelow, 950.f, 120.f, {TEXT("rem_tomb_knight"), TEXT("whetblade_iron"), TEXT("reliquary_iron"), TEXT("tali_curved_counter")}},
    {TEXT("m_raider"), EDarkerMap::ChurchVillage, 110.f, 35.f, {TEXT("t1_hand_axe"), TEXT("t1_bandit_dagger"), TEXT("currency_gold")}},
    {TEXT("m_blood_zealot"), EDarkerMap::ChurchVillage, 125.f, 30.f, {TEXT("cons_grease_blood"), TEXT("cons_bolus_bleed"), TEXT("stone_1")}},
    {TEXT("m_plague_hound"), EDarkerMap::ChurchVillage, 85.f, 20.f, {TEXT("cons_blood_salve"), TEXT("currency_gold")}},
    {TEXT("m_executioner"), EDarkerMap::ChurchVillage, 340.f, 95.f, {TEXT("reliquary_silver"), TEXT("t2_blood_curved"), TEXT("tali_feather_charm")}},
    {TEXT("b_blood_prelate"), EDarkerMap::ChurchVillage, 1350.f, 130.f, {TEXT("rem_blood_prelate"), TEXT("whetblade_blood"), TEXT("tali_blood_exult"), TEXT("boss_blood_mask"), TEXT("treasure_blood_relic")}},
    {TEXT("m_heavy_axe"), EDarkerMap::Multistory, 175.f, 65.f, {TEXT("t2_battle_axe"), TEXT("stone_2"), TEXT("cons_crimson_flask")}},
    {TEXT("m_frost_lancer"), EDarkerMap::Multistory, 145.f, 45.f, {TEXT("t2_steel_spear"), TEXT("cons_bolus_frost"), TEXT("cons_grease_frost")}},
    {TEXT("m_banshee"), EDarkerMap::Multistory, 120.f, 25.f, {TEXT("sigil_hearth"), TEXT("treasure_silver_chalice"), TEXT("stone_2")}},
    {TEXT("m_bladehand"), EDarkerMap::Multistory, 420.f, 90.f, {TEXT("reliquary_silver"), TEXT("tali_greatshield"), TEXT("t3_dwarf_sword")}},
    {TEXT("b_ghost_king"), EDarkerMap::Multistory, 1650.f, 145.f, {TEXT("rem_ghost_king"), TEXT("whetblade_frost"), TEXT("tali_frost_heart"), TEXT("boss_frost_crown"), TEXT("treasure_ghost_crown")}},
    {TEXT("m_jailer"), EDarkerMap::Prison, 210.f, 70.f, {TEXT("cons_bolus_rot"), TEXT("stone_2"), TEXT("cons_crimson_flask")}},
    {TEXT("m_rot_prisoner"), EDarkerMap::Prison, 155.f, 40.f, {TEXT("cons_grease_fire"), TEXT("cons_lockpick"), TEXT("currency_gold")}},
    {TEXT("m_hellhound"), EDarkerMap::Prison, 135.f, 35.f, {TEXT("tali_troll_blood"), TEXT("cons_blood_salve")}},
    {TEXT("m_cyclops"), EDarkerMap::Prison, 620.f, 160.f, {TEXT("reliquary_gold"), TEXT("tali_warrior_shard"), TEXT("stone_3")}},
    {TEXT("b_cave_troll"), EDarkerMap::Prison, 2200.f, 200.f, {TEXT("rem_cave_troll"), TEXT("whetblade_somber"), TEXT("stone_3"), TEXT("treasure_troll_trophy"), TEXT("reliquary_gold")}},
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerM7CatalogTest, "DarkerRun.M7.MonsterCatalogAndMaxLootFit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerM7CatalogTest::RunTest(const FString& Parameters)
{
    for (const auto& Expected : Catalog)
    {
        const auto* Def = UMonsterDefinition::CreateNative(GetTransientPackage(), Expected.Id);
        if (!TestNotNull(Expected.Id, Def)) continue;
        TestEqual(FString::Printf(TEXT("%s HP"), Expected.Id), Def->MaxHP, Expected.HP);
        TestEqual(FString::Printf(TEXT("%s poise"), Expected.Id), Def->MaxPoise, Expected.Poise);
        TestTrue(FString::Printf(TEXT("%s map"), Expected.Id), Def->MapId == Expected.Map);
        FRandomStream Random(77);
        FDarkerCorpseLoot Loot;
        if (!TestTrue(FString::Printf(TEXT("%s maximum roll inserts"), Expected.Id),
            Def->BuildLoot(Loot, FVector::ZeroVector, Random, true))) continue;
        TestEqual(TEXT("Drop stack count"), Loot.Contents.Entries.Num(), Expected.Drops.Num());
        for (FName Drop : Expected.Drops)
            TestEqual(*Drop.ToString(), Loot.Contents.Count(Drop), 1);
        if (FStringView(Expected.Id).StartsWith(TEXT("b_")))
        {
            TestEqual(TEXT("Corpse dimensions"), Loot.Contents.Dimensions, FIntPoint(6, 4));
            TestEqual(TEXT("Two core drops"), Def->GuaranteedDrops.Num(), 2);
            FDarkerCorpseLoot NormalRoll;
            TestTrue(TEXT("Normal loot roll inserts"), Def->BuildLoot(NormalRoll, FVector::ZeroVector, Random));
            TestEqual(TEXT("Guaranteed Remembrance"), NormalRoll.Contents.Count(Expected.Drops[0]), 1);
            TestEqual(TEXT("Guaranteed Whetblade"), NormalRoll.Contents.Count(Expected.Drops[1]), 1);
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerM7PersistenceTest, "DarkerRun.M7.FourMapBossesAndPersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerM7PersistenceTest::RunTest(const FString& Parameters)
{
    struct FEncounter
    {
        EDarkerMap Map;
        TArray<FName> Spawns;
    };
    const FEncounter Encounters[] =
    {
        {EDarkerMap::DepthsBelow, {TEXT("dungeon_raider"), TEXT("guard_shield"), TEXT("depths_crossbow"), TEXT("heavy_axeman"), TEXT("depths_walden")}},
        {EDarkerMap::ChurchVillage, {TEXT("village_raider_road"), TEXT("village_raider_square"), TEXT("village_hound"), TEXT("village_executioner"), TEXT("village_mordred")}},
        {EDarkerMap::Multistory, {TEXT("heavy_axeman"), TEXT("guard_shield"), TEXT("vault_banshee"), TEXT("vault_bladehand"), TEXT("vault_artos")}},
        {EDarkerMap::Prison, {TEXT("heavy_axeman"), TEXT("prison_inmate"), TEXT("prison_hound"), TEXT("prison_cyclops"), TEXT("cave_troll_boss")}},
    };
    auto PrepareArena = [&](UWorld& World, UDarkerGameInstance& Game)
    {
        auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(&World);
        Context.OwningGameInstance = &Game;
        World.SetGameInstance(&Game);
        World.GetWorldSettings()->DefaultGameMode = ADarkerGameMode::StaticClass();
        if (!World.SetGameMode(FURL())) return static_cast<ADarkSwordCharacter*>(nullptr);
        auto* Floor = World.SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Floor);
        Floor->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(2800., 2800., 50.));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetWorldLocation(FVector(0., 0., -50.));
        Box->RegisterComponent();
        auto* Player = World.SpawnActor<ADarkSwordCharacter>(FVector(0., 0., 96.), FRotator::ZeroRotator);
        if (!Player) return Player;
        Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        auto* PC = World.SpawnActor<APlayerController>();
        PC->Possess(Player);
        World.AddController(PC);
        World.GetAuthGameMode<ADarkerGameMode>()->PrepareMonsters(*Player);
        return Player;
    };

    {
        auto* Game = NewObject<UDarkerGameInstance>();
        Game->InitTransientForTest();
        auto* World = UWorld::CreateWorld(EWorldType::Game, false);
        ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
        if (!TestNotNull(TEXT("Hideout fixture"), PrepareArena(*World, *Game))) return false;
        TestFalse(TEXT("Hideout spawns zero monsters"), bool(TActorIterator<AMonsterCharacter>(World)));
    }

    for (int32 Region = 0; Region < UE_ARRAY_COUNT(Encounters); ++Region)
    {
        const auto& Encounter = Encounters[Region];
        auto* Game = NewObject<UDarkerGameInstance>();
        Game->InitTransientForTest();
        FString Error;
        if (!TestTrue(TEXT("Begin expedition"), Game->BeginRun(Encounter.Map, Error))) return false;
        Game->EnterMap(Encounter.Map);
        auto* World = UWorld::CreateWorld(EWorldType::Game, false);
        ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
        auto* Player = PrepareArena(*World, *Game);
        if (!TestNotNull(TEXT("Expedition fixture"), Player)) return false;
        auto* Mode = World->GetAuthGameMode<ADarkerGameMode>();
        int32 LiveCount = 0;
        for (TActorIterator<AMonsterCharacter> It(World); It; ++It) ++LiveCount;
        TestEqual(TEXT("Exactly five live encounters"), LiveCount, 5);
        for (int32 Index = 0; Index < Encounter.Spawns.Num(); ++Index)
        {
            const auto* Mob = Mode->GetMonster(Encounter.Spawns[Index]);
            if (!TestNotNull(*Encounter.Spawns[Index].ToString(), Mob)) return false;
            const auto& Expected = Catalog[Region * 5 + Index];
            TestEqual(TEXT("Definition matches map slot"), Mob->GetDefinition()->Id, FName(Expected.Id));
            const EMonsterRank Rank = Index == 4 ? EMonsterRank::Boss : (Index == 3 ? EMonsterRank::Elite : EMonsterRank::Mob);
            TestTrue(TEXT("Map rank is correct"), Mob->GetDefinition()->Rank == Rank);
            TestEqual(TEXT("Live HP matches catalog"), Mob->Combat->GetMaxHP(), Expected.HP);
            TestEqual(TEXT("Live poise matches catalog"), Mob->Combat->GetPoise(), Expected.Poise);
        }
        const FName BossSpawn = Encounter.Spawns.Last();
        auto* Boss = Mode->GetMonster(BossSpawn);
        const auto& Expected = Catalog[Region * 5 + 4];
        FCombatHitSpec Hit;
        Hit.RawDamage = Expected.HP * .5f;
        Hit.SourceLocation = Player->GetActorLocation();
        Boss->Combat->ApplyCombatHit(Hit);
        TestTrue(TEXT("Boss enters phase two at exactly half health"), Boss->IsPhaseTwo());
        Player->SetActorRotation((Player->GetActorLocation() - Boss->GetActorLocation()).Rotation());
        TestEqual(TEXT("Engaged reference survives turning away"), Mode->FindEngagedBoss(*Player), Boss);
        Hit.RawDamage = Expected.HP;
        Boss->Combat->ApplyCombatHit(Hit);
        TestNull(TEXT("Dead Boss is no longer shown as engaged"), Mode->FindEngagedBoss(*Player));

        const auto* Corpse = Game->GetInventory().Corpses.Find(BossSpawn);
        if (!TestNotNull(TEXT("Lethal hit writes corpse in the active run"), Corpse)) return false;
        TestEqual(TEXT("Remembrance is guaranteed"), Corpse->Contents.Count(Expected.Drops[0]), 1);
        TestEqual(TEXT("Whetblade is guaranteed"), Corpse->Contents.Count(Expected.Drops[1]), 1);
        const auto* Remembrance = Corpse->Contents.Entries.FindByPredicate(
            [&](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Expected.Drops[0]; });
        const auto* Whetblade = Corpse->Contents.Entries.FindByPredicate(
            [&](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Expected.Drops[1]; });
        if (!Remembrance || !Whetblade) return false;
        const FGuid TakenId = Remembrance->Item.InstanceId;
        const FGuid RemainingId = Whetblade->Item.InstanceId;
        Game->SelectCorpse(BossSpawn);
        if (!TestTrue(TEXT("Take the Remembrance before restarting"), Game->QuickMove(EDarkerContainer::Loot,
            EDarkerContainer::Backpack, TakenId, Error))) return false;
        if (Encounter.Map == EDarkerMap::DepthsBelow)
        {
            FDarkerCorpseLoot LegacyCorpse;
            LegacyCorpse.Location = FVector(330., 0., 0.);
            if (!TestTrue(TEXT("Save a legacy M4 corpse key"), Game->RecordCorpse(TEXT("guard_shield"), LegacyCorpse, Error)))
                return false;
        }
        TArray<uint8> Bytes;
        if (!TestTrue(TEXT("Save the active expedition"), UGameplayStatics::SaveGameToMemory(
            Game->GetMutableProgressForTest(), Bytes))) return false;
        auto* Loaded = Cast<UDarkerSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
        if (!TestNotNull(TEXT("Deserialize partial corpse"), Loaded)) return false;
        TestTrue(TEXT("Resumed inventory is valid"), Loaded->Validate());
        auto* Resumed = NewObject<UDarkerGameInstance>();
        Resumed->InitTransientForTest(Loaded);
        Resumed->EnterMap(Encounter.Map);
        auto* RestartedWorld = UWorld::CreateWorld(EWorldType::Game, false);
        ON_SCOPE_EXIT { RestartedWorld->DestroyWorld(false); GEngine->DestroyWorldContext(RestartedWorld); };
        if (!TestNotNull(TEXT("Expedition reload fixture"), PrepareArena(*RestartedWorld, *Resumed))) return false;
        auto* RestartedMode = RestartedWorld->GetAuthGameMode<ADarkerGameMode>();
        TestNull(TEXT("Killed Boss does not spawn on resume"), RestartedMode->GetMonster(BossSpawn));
        TestTrue(TEXT("Corpse container comes back"), RestartedMode->HasCorpseBox(BossSpawn));
        if (Encounter.Map == EDarkerMap::DepthsBelow)
        {
            TestNull(TEXT("M4 shield guard does not respawn by its legacy corpse"), RestartedMode->GetMonster(TEXT("guard_shield")));
            TestTrue(TEXT("M4 corpse restores under the original key"), RestartedMode->HasCorpseBox(TEXT("guard_shield")));
        }
        const auto& Restored = Resumed->GetInventory();
        const auto* Saved = Restored.Corpses.Find(BossSpawn);
        TestTrue(TEXT("Exact remaining Whetblade survives; Remembrance is not duplicated"),
            Saved && Saved->Contents.Find(RemainingId) && !Saved->Contents.Find(TakenId)
            && Saved->Contents.Count(Expected.Drops[0]) == 0 && Restored.Backpack.Find(TakenId));
    }
    return true;
}
#endif


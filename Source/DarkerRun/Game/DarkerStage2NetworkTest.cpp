#if WITH_DEV_AUTOMATION_TESTS
#include "CombatAttributeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Extraction/DarkerDoorActor.h"
#include "Extraction/LootContainerActor.h"
#include "Game/DarkerPlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Hideout/HideoutFortificationSlot.h"
#include "Misc/AutomationTest.h"
#include "Monsters/MonsterAIController.h"
#include "Monsters/MonsterCharacter.h"
#include "Monsters/MonsterDefinition.h"
#include "VillagePlayer.h"

namespace
{
UWorld* CreateStage2TestWorld()
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("Stage2NetTestWorld"));
    if (World)
    {
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        World->GetWorldSettings()->NotifyBeginPlay();
        World->GetWorldSettings()->NotifyMatchStarted();
        World->BeginPlay();
    }
    return World;
}

void DestroyStage2TestWorld(UWorld* World)
{
    if (!World) return;
    World->DestroyWorld(false);
    if (GEngine)
        GEngine->DestroyWorldContext(World);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerStage2CombatAuthorityAndPvPTest, "DarkerRun.Stage2.CombatAuthorityAndPvPRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerStage2CombatAuthorityAndPvPTest::RunTest(const FString& Parameters)
{
    UWorld* World = CreateStage2TestWorld();
    TestNotNull(TEXT("Stage2 test world created"), World);
    if (!World) return false;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* PlayerA = World->SpawnActor<ADarkSwordCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
    auto* PlayerB = World->SpawnActor<ADarkSwordCharacter>(FVector(140.f, 0.f, 100.f), FRotator(0.f, 180.f, 0.f), Params);
    auto* HostileA = World->SpawnActor<ADarkSwordCharacter>(FVector(300.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
    auto* HostileB = World->SpawnActor<ADarkSwordCharacter>(FVector(440.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
    TestNotNull(TEXT("Spawned PlayerA"), PlayerA);
    TestNotNull(TEXT("Spawned PlayerB"), PlayerB);
    TestNotNull(TEXT("Spawned HostileA"), HostileA);
    TestNotNull(TEXT("Spawned HostileB"), HostileB);
    if (!PlayerA || !PlayerB || !HostileA || !HostileB) { DestroyStage2TestWorld(World); return false; }

    HostileA->Combat->MarkHostileNPC();
    HostileB->Combat->MarkHostileNPC();

    // Hideout safe-zone: PvP disabled by default.
    TestFalse(TEXT("PvP disabled by default"), PlayerA->IsPvPEnabled());
    TestFalse(TEXT("Safe-zone blocks player-vs-player damage"),
        UCombatAttributeComponent::CanDamageTarget(PlayerA->Combat, PlayerB->Combat, false));
    TestFalse(TEXT("NPC-vs-NPC friendly fire always blocked"),
        UCombatAttributeComponent::CanDamageTarget(HostileA->Combat, HostileB->Combat, true));
    TestTrue(TEXT("Player-vs-NPC allowed even in PvE"),
        UCombatAttributeComponent::CanDamageTarget(PlayerA->Combat, HostileA->Combat, false));
    TestFalse(TEXT("Self-hit always blocked"),
        UCombatAttributeComponent::CanDamageTarget(PlayerA->Combat, PlayerA->Combat, true));

    FCombatHitSpec SafeHit = PlayerA->Combat->MakeAttackHit(25.f, 15.f, 1.f);
    const auto SafeResult = PlayerB->Combat->ApplyCombatHit(SafeHit);
    TestEqual(TEXT("Safe-zone ApplyCombatHit deals zero damage"), SafeResult.Damage, 0.f);
    TestEqual(TEXT("PlayerB remains full HP in safe-zone"), PlayerB->Combat->GetHP(), PlayerB->Combat->GetMaxHP());

    // Expedition: PvP enabled on both players.
    PlayerA->SetPvPEnabled(true);
    PlayerB->SetPvPEnabled(true);
    TestTrue(TEXT("Expedition enables player-vs-player damage"),
        UCombatAttributeComponent::CanDamageTarget(PlayerA->Combat, PlayerB->Combat, true));
    FCombatHitSpec PvPHit = PlayerA->Combat->MakeAttackHit(25.f, 15.f, 1.f);
    const auto PvPResult = PlayerB->Combat->ApplyCombatHit(PvPHit);
    TestTrue(TEXT("PvP ApplyCombatHit deals positive damage"), PvPResult.Damage > 0.f);
    TestTrue(TEXT("PlayerB HP decreased after PvP hit"), PlayerB->Combat->GetHP() < PlayerB->Combat->GetMaxHP());

    // Sequenced combat events must advance even for consecutive identical events.
    const uint16 SeqBefore = PlayerB->Combat->GetEventSequence();
    PlayerB->Combat->Notify(EWeaponCombatEvent::Block);
    const uint16 SeqAfterFirst = PlayerB->Combat->GetEventSequence();
    PlayerB->Combat->Notify(EWeaponCombatEvent::Block);
    const uint16 SeqAfterSecond = PlayerB->Combat->GetEventSequence();
    TestNotEqual(TEXT("First block increments event sequence"), SeqAfterFirst, SeqBefore);
    TestNotEqual(TEXT("Consecutive identical block still increments event sequence"), SeqAfterSecond, SeqAfterFirst);

    DestroyStage2TestWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerStage2DoorAuthorityTest, "DarkerRun.Stage2.DoorAuthorityAndAntiCheat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerStage2DoorAuthorityTest::RunTest(const FString& Parameters)
{
    UWorld* World = CreateStage2TestWorld();
    TestNotNull(TEXT("Stage2 test world created"), World);
    if (!World) return false;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<ADarkerDoorActor>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
    auto* FarPlayer = World->SpawnActor<ADarkSwordCharacter>(FVector(0.f, 520.f, 98.f), FRotator::ZeroRotator, Params);
    auto* NearPlayer = World->SpawnActor<ADarkSwordCharacter>(FVector(0.f, 150.f, 98.f), FRotator::ZeroRotator, Params);
    TestNotNull(TEXT("Door spawned"), Door);
    TestNotNull(TEXT("FarPlayer spawned"), FarPlayer);
    TestNotNull(TEXT("NearPlayer spawned"), NearPlayer);
    if (!Door || !FarPlayer || !NearPlayer) { DestroyStage2TestWorld(World); return false; }

    TestTrue(TEXT("Door is replicated"), Door->GetIsReplicated());
    TestFalse(TEXT("Door starts closed"), Door->IsOpen());
    TestTrue(TEXT("Closed door blocks passage"), Door->IsBlockingPassage());

    FString Reason;
    TestFalse(TEXT("Far player rejected by server door range check"), Door->TryServerToggle(FarPlayer, Reason));
    TestFalse(TEXT("Door stays closed after far rejection"), Door->IsOpen());

    Reason.Reset();
    TestTrue(TEXT("Near player opens door"), Door->TryServerToggle(NearPlayer, Reason));
    TestTrue(TEXT("Door state is Open"), Door->IsOpen());

    // Immediate toggle inside cooldown must be rejected.
    Reason.Reset();
    TestFalse(TEXT("Spam toggle within cooldown is rejected"), Door->TryServerToggle(NearPlayer, Reason));

    // Tick enough time for swing open and verify passage clears.
    for (int32 Step = 0; Step < 40; ++Step)
    {
        Door->Tick(0.05f);
        World->Tick(LEVELTICK_All, 0.05f);
    }
    TestFalse(TEXT("Opened door clears passage collision"), Door->IsBlockingPassage());

    // Standing inside doorway must safely block closing.
    NearPlayer->SetActorLocation(FVector(0.f, 0.f, 98.f), false, nullptr, ETeleportType::TeleportPhysics);
    Reason.Reset();
    TestFalse(TEXT("Closing rejected while player occupies doorway"), Door->TryServerToggle(NearPlayer, Reason));
    TestTrue(TEXT("Door remains open when doorway occupied"), Door->IsOpen());

    // Stepping back outside doorway allows clean close.
    NearPlayer->SetActorLocation(FVector(0.f, 160.f, 98.f), false, nullptr, ETeleportType::TeleportPhysics);
    Reason.Reset();
    TestTrue(TEXT("Door closes cleanly once doorway is clear"), Door->TryServerToggle(NearPlayer, Reason));
    TestFalse(TEXT("Door state returned to Closed"), Door->IsOpen());
    TestTrue(TEXT("Closed door immediately restores blocker"), Door->IsBlockingPassage());

    DestroyStage2TestWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerStage2LootMutexTest, "DarkerRun.Stage2.LootContainerAntiDupeMutex",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerStage2LootMutexTest::RunTest(const FString& Parameters)
{
    UWorld* World = CreateStage2TestWorld();
    TestNotNull(TEXT("Stage2 test world created"), World);
    if (!World) return false;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Chest = World->SpawnActor<ALootContainerActor>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
    auto* PC1 = World->SpawnActor<ADarkerPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
    auto* PC2 = World->SpawnActor<ADarkerPlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
    auto* Pawn1 = World->SpawnActor<ADarkSwordCharacter>(FVector(0.f, 120.f, 98.f), FRotator::ZeroRotator, Params);
    auto* Pawn2 = World->SpawnActor<ADarkSwordCharacter>(FVector(120.f, 0.f, 98.f), FRotator::ZeroRotator, Params);
    if (!Chest || !PC1 || !PC2 || !Pawn1 || !Pawn2) { DestroyStage2TestWorld(World); return false; }

    PC1->Possess(Pawn1);
    PC2->Possess(Pawn2);
    Chest->SeedDefaultServerContents();

    // Verify Chest mesh is decoupled from /Game/Medieval/.
    const FString BaseMeshPath = Chest->GetChestMesh() && Chest->GetChestMesh()->GetStaticMesh()
        ? Chest->GetChestMesh()->GetStaticMesh()->GetPathName() : FString();
    TestTrue(TEXT("Chest uses MultistoryDungeons treasure chest mesh"), BaseMeshPath.Contains(TEXT("MultistoryDungeons")));
    TestFalse(TEXT("Chest no longer depends on Content/Medieval"), BaseMeshPath.Contains(TEXT("/Game/Medieval/")));
    TestTrue(TEXT("Chest is replicated"), Chest->GetIsReplicated());
    TestTrue(TEXT("Seeded chest has at least 1 item"), Chest->GetServerContents().Entries.Num() > 0);
    if (Chest->GetServerContents().Entries.IsEmpty()) { DestroyStage2TestWorld(World); return false; }

    const FGuid TargetGuid = Chest->GetServerContents().Entries[0].Item.InstanceId;
    const int32 InitialCount = Chest->GetServerContents().Entries.Num();

    FString Error;
    TestTrue(TEXT("Player1 acquires chest mutex"), Chest->TryServerBeginLoot(PC1, Error));
    TestTrue(TEXT("Chest reports locked by other for Player2"), Chest->IsLockedByOther(PC2));
    TestFalse(TEXT("Player2 blocked while Player1 holds lock"), Chest->TryServerBeginLoot(PC2, Error));

    FDarkerInventoryContainer Bag1(FIntPoint(6, 5));
    FDarkerInventoryContainer Bag2(FIntPoint(6, 5));
    FDarkerGridEntry Taken1, Taken2;
    TestTrue(TEXT("Player1 takes GUID atomically"), Chest->TryServerTakeItem(PC1, TargetGuid, Bag1, Taken1, Error));
    TestEqual(TEXT("Chest count decremented by 1"), Chest->GetServerContents().Entries.Num(), InitialCount - 1);
    TestFalse(TEXT("Duplicate take of same GUID by Player1 rejected"), Chest->TryServerTakeItem(PC1, TargetGuid, Bag1, Taken2, Error));
    TestFalse(TEXT("Player2 take without lock rejected"), Chest->TryServerTakeItem(PC2, TargetGuid, Bag2, Taken2, Error));

    // Walk Player1 away (> AutoReleaseDistance) and verify auto lock expiration allows Player2 to take over.
    Pawn1->SetActorLocation(FVector(0.f, 520.f, 98.f), false, nullptr, ETeleportType::TeleportPhysics);
    TestTrue(TEXT("Player2 acquires lock after Player1 walks away"), Chest->TryServerBeginLoot(PC2, Error));
    TestFalse(TEXT("Taken GUID cannot be duplicated by Player2"), Chest->TryServerTakeItem(PC2, TargetGuid, Bag2, Taken2, Error));

    Chest->ServerEndLoot(PC2);
    TestNull(TEXT("Lock cleared after ServerEndLoot"), Chest->GetActiveLooter());

    DestroyStage2TestWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerStage2FortificationSlotTest, "DarkerRun.Stage2.FortificationSlotLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerStage2FortificationSlotTest::RunTest(const FString& Parameters)
{
    UWorld* World = CreateStage2TestWorld();
    TestNotNull(TEXT("Stage2 test world created"), World);
    if (!World) return false;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Slot = World->SpawnActor<AHideoutFortificationSlot>(FVector(-376.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
    TestNotNull(TEXT("Fortification slot spawned"), Slot);
    if (!Slot) { DestroyStage2TestWorld(World); return false; }

    TestTrue(TEXT("Fortification slot is replicated"), Slot->GetIsReplicated());
    Slot->InitializeSlot(TEXT("fort_gate"), FText::FromString(TEXT("入口石门位")), EHideoutFortificationKind::Gate);
    TestEqual(TEXT("Initial slot tier is 0"), Slot->GetTier(), 0);

    FString Error;
    TestFalse(TEXT("Reject invalid tier 0"), Slot->TryApplyUpgrade(0, 100.f, Error));
    TestFalse(TEXT("Reject invalid negative integrity"), Slot->TryApplyUpgrade(1, -50.f, Error));
    TestTrue(TEXT("Upgrade slot to Tier 1"), Slot->TryApplyUpgrade(1, 250.f, Error));
    TestEqual(TEXT("Slot integrity matches Tier 1 max"), Slot->GetIntegrity(), 250.f);
    TestFalse(TEXT("Reject downgrade or duplicate tier"), Slot->TryApplyUpgrade(1, 250.f, Error));

    float Remaining = 0.f;
    TestTrue(TEXT("Apply raid damage"), Slot->ApplyRaidDamage(150.f, Remaining));
    TestEqual(TEXT("Remaining integrity after partial raid hit"), Remaining, 100.f);
    TestFalse(TEXT("Not breached above 0 integrity"), Slot->IsBreached());
    TestTrue(TEXT("Apply lethal breach damage"), Slot->ApplyRaidDamage(150.f, Remaining));
    TestEqual(TEXT("Integrity clamped at 0"), Remaining, 0.f);
    TestTrue(TEXT("Slot reports breached at 0 integrity"), Slot->IsBreached());

    Slot->RepairFull();
    TestEqual(TEXT("RepairFull restores max integrity"), Slot->GetIntegrity(), 250.f);
    TestFalse(TEXT("No longer breached after repair"), Slot->IsBreached());

    DestroyStage2TestWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerStage2MultiplayerAIAndLoadoutTest, "DarkerRun.Stage2.MultiplayerAIAndLoadoutReplication",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerStage2MultiplayerAIAndLoadoutTest::RunTest(const FString& Parameters)
{
    UWorld* World = CreateStage2TestWorld();
    TestNotNull(TEXT("Stage2 test world created"), World);
    if (!World) return false;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Player0 = World->SpawnActor<ADarkSwordCharacter>(FVector(900.f, 0.f, 98.f), FRotator::ZeroRotator, Params);
    auto* Player1 = World->SpawnActor<ADarkSwordCharacter>(FVector(180.f, 0.f, 98.f), FRotator::ZeroRotator, Params);
    auto* Guard = World->SpawnActor<AMonsterCharacter>(FVector(0.f, 0.f, 98.f), FRotator::ZeroRotator, Params);
    if (!Player0 || !Player1 || !Guard) { DestroyStage2TestWorld(World); return false; }

    auto* Def = UMonsterDefinition::CreateNative(Guard, TEXT("m_shield_guard"));
    TestNotNull(TEXT("Guard definition loaded"), Def);
    if (!Def) { DestroyStage2TestWorld(World); return false; }
    Guard->Initialize(*Def, TEXT("stage2_ai_test_guard"));

    // Verify character & combat replication enabled and loadout revision bumps cleanly.
    TestTrue(TEXT("Player character replicates"), Player0->GetIsReplicated());
    TestTrue(TEXT("Combat component replicates"), Player0->Combat->GetIsReplicated());
    const uint16 Rev0 = Player0->GetReplicatedLoadout().Revision;
    Player0->SetReplicatedLoadout(TEXT("t2_blood_curved"), TEXT("t1_round_shield"), TEXT("Blood"), false);
    TestNotEqual(TEXT("Loadout revision increments on authoritative equip"), Player0->GetReplicatedLoadout().Revision, Rev0);
    TestEqual(TEXT("Loadout main hand updated"), Player0->GetReplicatedLoadout().MainHandItemId, FName(TEXT("t2_blood_curved")));

    // Verify Blood infusion removes solid pink overlay material.
    TestNull(TEXT("Blood infusion removes neon full-mesh overlay"), Player0->Blade->GetOverlayMaterial());

    // Verify AI can select closer second player (not hardcoded to Player 0).
    auto* AI = Cast<AMonsterAIController>(Guard->GetController());
    TestNotNull(TEXT("Monster AI controller possessed guard"), AI);
    if (AI)
    {
        ADarkSwordCharacter* Chosen = AI->SelectTargetPlayer(*Guard);
        TestEqual(TEXT("AI selects closer Player1 over farther Player0"), Chosen, Player1);
    }

    DestroyStage2TestWorld(World);
    return true;
}
#endif

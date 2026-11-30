#if WITH_DEV_AUTOMATION_TESTS
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Extraction/DarkerSaveSlots.h"
#include "Items/DarkerInventoryContainer.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerInventoryTest, "DarkerRun.M2.InventoryTransactions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerInventoryTest::RunTest(const FString& Parameters)
{
    FDarkerInventoryState State;
    FString Error;
    const auto Iron = DarkerItems::Create(TEXT("reliquary_iron"));
    TestTrue(TEXT("Fixture: place 2x2 iron reliquary"), State.Backpack.Insert(Iron));
    TestFalse(TEXT("A 2x3 silver reliquary cannot fit Lv1 pouch"),
        State.Pouch.Insert(DarkerItems::Create(TEXT("reliquary_silver"))));
    const auto Before = State.Backpack.Version;
    TestFalse(TEXT("Field break is unavailable at camp"),
        State.ResolveReliquary(EDarkerContainer::Backpack, Iron.InstanceId, true, false, Error));
    TestEqual(TEXT("A rejected transaction preserves the version"), State.Backpack.Version, Before);
    TestNotNull(TEXT("A rejected transaction preserves the original GUID"), State.Backpack.Find(Iron.InstanceId));
    TestTrue(TEXT("An expedition can field break"),
        State.ResolveReliquary(EDarkerContainer::Backpack, Iron.InstanceId, true, true, Error));
    TestEqual(TEXT("Iron outputs exactly two ore"), State.Backpack.Count(TEXT("mat_iron_ore")), 2);
    TestEqual(TEXT("Iron outputs exactly 35 coins"), State.Backpack.Count(TEXT("currency_gold")), 35);
    TestEqual(TEXT("No sigil survives field break"), State.Backpack.Count(TEXT("sigil_hearth")), 0);
    TestEqual(TEXT("A successful transaction increments the version once"), State.Backpack.Version, Before + 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerInventoryRollbackTest, "DarkerRun.M2.FullBackpackRollback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerInventoryRollbackTest::RunTest(const FString& Parameters)
{
    FDarkerInventoryState Items;
    const auto Iron = DarkerItems::Create(TEXT("reliquary_iron"));
    TestTrue(TEXT("Fixture: reliquary in safe pouch"), Items.Pouch.Insert(Iron));
    for (int32 Y = 0; Y < 5; ++Y)
        for (int32 X = 0; X < 6; ++X)
            Items.Backpack.Entries.Add({DarkerItems::Create(TEXT("currency_gold"), 998), FIntPoint(X,Y), false});
    FString Error;
    TestTrue(TEXT("Fixture: every backpack cell occupied"), Items.IsValid(FIntPoint(2,2)));
    TestFalse(TEXT("No ore fits and the entire break rolls back"),
        Items.ResolveReliquary(EDarkerContainer::Pouch, Iron.InstanceId, true, true, Error));
    TestNotNull(TEXT("Same iron reliquary GUID survived"), Items.Pouch.Find(Iron.InstanceId));
    TestEqual(TEXT("No coins were added"), Items.Backpack.Count(TEXT("currency_gold")), 29940);
    TestEqual(TEXT("Source version unchanged"), Items.Pouch.Version, int64(0));
    TestEqual(TEXT("Destination version unchanged"), Items.Backpack.Version, int64(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerSaveRecoveryTest, "DarkerRun.M2.GenerationRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerSaveRecoveryTest::RunTest(const FString& Parameters)
{
    const FString Directory = FPaths::ProjectDir() / TEXT("Saved/M2/Automation") / FGuid::NewGuid().ToString();
    const FDarkerSaveSlots Slots(Directory);
    auto* Save = NewObject<UDarkerSaveGame>();
    Save->SaveVersion = 1;
    Save->HideoutTier = 2;
    Save->Gold = 578;
    Save->Sigils = 4;
    if (!TestTrue(TEXT("Create isolated v1 fixture directory"), IFileManager::Get().MakeDirectory(*Directory, true)))
        return false;
    TArray<uint8> LegacyBytes;
    if (!TestTrue(TEXT("Write legacy fixture at the selected profile path"),
        UGameplayStatics::SaveGameToMemory(Save, LegacyBytes) && FFileHelper::SaveArrayToFile(LegacyBytes, *Slots.LegacyPath())))
        return false;
    if (!TestTrue(TEXT("Simulate power loss while staging the first generation"),
        FFileHelper::SaveStringToFile(TEXT("truncated"), *(Directory / TEXT("DarkerRunSlot0.pending")))))
        return false;
    TestFalse(TEXT("Interrupted staging is invisible to generation discovery"), Slots.HasGenerationFiles());
    Save = Slots.ReadLegacy();
    if (!TestNotNull(TEXT("Read the legacy fixture from the selected profile, not the player slot"), Save))
        return false;
    if (!TestTrue(TEXT("ReadLegacy has migrated the v1 balance and tier"), Save->SaveVersion == 3 && Save->Validate()))
        return false;
    Save->Generation = 1;
    const FGuid FirstRevision = Save->Revision = FGuid::NewGuid();
    if (!TestTrue(TEXT("Writes first valid generation after interrupted staging"), Slots.Write(*Save, 0, FGuid())))
        return false;
    Save->HideoutTier = 3;
    Save->Inventory.Pouch.Dimensions = FIntPoint(3,3);
    Save->Generation = 2;
    const FGuid DiscardedRevision = Save->Revision = FGuid::NewGuid();
    if (!TestTrue(TEXT("Writes the alternate generation"), Slots.Write(*Save, 1, FirstRevision)))
        return false;
    if (const auto* Latest = Slots.ReadLatest())
    {
        TestEqual(TEXT("Chooses the highest complete generation"), Latest->Generation, int64(2));
        TestEqual(TEXT("Lv3 safety pouch survives serialization"), Latest->Inventory.Pouch.Dimensions, FIntPoint(3,3));
    }
    else
        AddError(TEXT("Valid highest generation missing"));
    TestFalse(TEXT("Stale writer cannot overwrite a newer generation"), Slots.Write(*Save, 1, FirstRevision));
    TestTrue(TEXT("Simulate a torn write in the latest slot"),
        FFileHelper::SaveStringToFile(TEXT("partial generation"), *(Directory / TEXT("DarkerRunSlot0_B.sav"))));
    if (const auto* Recovered = Slots.ReadLatest())
    {
        TestEqual(TEXT("Recovers the previous complete generation"), Recovered->Generation, int64(1));
        TestEqual(TEXT("Previous v1 gold preserved"), Recovered->Gold, 578);
        TestEqual(TEXT("Previous v1 sigils preserved"), Recovered->Sigils, 4);
        TestEqual(TEXT("Previous pouch remains 2x3"), Recovered->Inventory.Pouch.Dimensions, FIntPoint(2,3));
    }
    else
        AddError(TEXT("No previous generation recovered"));
    const FGuid RecoveredRevision = Save->Revision = FGuid::NewGuid();
    if (!TestTrue(TEXT("Recovered profile can publish a new generation 2"), Slots.Write(*Save, 1, FirstRevision)))
        return false;
    Save->Generation = 3;
    Save->Revision = FGuid::NewGuid();
    TestFalse(TEXT("Stale process with a recycled generation number cannot publish"), Slots.Write(*Save, 2, DiscardedRevision));
    if (const auto* Recovered = Slots.ReadLatest())
        TestEqual(TEXT("New history remains intact"), Recovered->Revision, RecoveredRevision);
    else
        AddError(TEXT("Recovered history is missing"));
    TArray<uint8> LegacyOnDisk;
    TestTrue(TEXT("Original legacy bytes remain intact"),
        FFileHelper::LoadFileToArray(LegacyOnDisk, *Slots.LegacyPath()) && LegacyOnDisk == LegacyBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerCampUpgradeTest, "DarkerRun.M2.HideoutUpgrades",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerCampUpgradeTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UDarkerSaveGame>();
    Save->Gold = 699;
    Save->Sigils = 6;
    if (!TestTrue(TEXT("Fixture: balances migrated"), Save->InitializeInventoryFromLegacy()))
        return false;
    const auto Chalice = DarkerItems::Create(TEXT("treasure_silver_chalice"));
    TestTrue(TEXT("Fixture: chalice in pouch"), Save->Inventory.Pouch.Insert(Chalice));
    FString Error;
    TestTrue(TEXT("Spend two sigils and 200 gold for Lv2"), Save->ApplyHideoutUpgrade(Error));
    TestEqual(TEXT("Lv2 bag grows to 2x3"), Save->Inventory.Pouch.Dimensions, FIntPoint(2,3));
    TestEqual(TEXT("Gold after Lv2"), Save->Gold, 499);
    TestEqual(TEXT("Sigils after Lv2"), Save->Sigils, 4);
    TestFalse(TEXT("Lv3 requires all 500 gold"), Save->ApplyHideoutUpgrade(Error));
    TestEqual(TEXT("Failed upgrade keeps all four sigils"), Save->Sigils, 4);
    TestTrue(TEXT("Fixture: add final coin"), Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("currency_gold"))));
    Save->UpdateStatistics();
    TestTrue(TEXT("Spend four sigils and 500 gold for Lv3"), Save->ApplyHideoutUpgrade(Error));
    TestEqual(TEXT("Lv3 bag grows to 3x3"), Save->Inventory.Pouch.Dimensions, FIntPoint(3,3));
    TestEqual(TEXT("Gold after Lv3"), Save->Gold, 0);
    TestEqual(TEXT("Sigils after Lv3"), Save->Sigils, 0);
    TestNotNull(TEXT("Upgrades retain protected item's GUID"), Save->Inventory.Pouch.Find(Chalice.InstanceId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerStarterAndGuardTest, "DarkerRun.M2.StarterAndActiveRunGuards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerStarterAndGuardTest::RunTest(const FString& Parameters)
{
    FDarkerInventoryState State;
    const auto StashedShield = DarkerItems::Create(TEXT("t1_round_shield"));
    TestTrue(TEXT("Fixture: shield kept in stash while sword was lost"), State.Stash.Insert(StashedShield));
    FString Error;
    TestTrue(TEXT("AddStarter grants missing sword without duplicating stashed shield"), State.AddStarter(Error));
    TestEqual(TEXT("Exactly one starter sword granted"), State.CountOwned(TEXT("t1_iron_sword")), 1);
    TestEqual(TEXT("Stashed shield is not duplicated"), State.CountOwned(TEXT("t1_round_shield")), 1);
    TestNotNull(TEXT("Original stashed shield GUID preserved"), State.Stash.Find(StashedShield.InstanceId));
    TestFalse(TEXT("Repeated AddStarter is rejected once main hand exists"), State.AddStarter(Error));

    auto* GameInstance = NewObject<UDarkerGameInstance>();
    GameInstance->InitTransientForTest();
    GameInstance->EnterMap(EDarkerMap::Hideout);
    const auto Reliquary = DarkerItems::Create(TEXT("reliquary_iron"));
    auto* MutableSave = GameInstance->GetMutableProgressForTest();
    TestTrue(TEXT("Fixture: insert iron reliquary in backpack"), MutableSave->Inventory.Backpack.Insert(Reliquary));
    MutableSave->ActiveRun.RunId = FGuid::NewGuid();
    MutableSave->ActiveRun.Map = EDarkerMap::DepthsBelow;
    TestFalse(TEXT("Hideout OpenReliquary is blocked while an active run is unsettled"),
        GameInstance->OpenReliquary(EDarkerContainer::Backpack, Reliquary.InstanceId, Error));
    TestNotNull(TEXT("Blocked reliquary stays untouched in backpack"),
        GameInstance->GetProgress().Inventory.Backpack.Find(Reliquary.InstanceId));
    TestEqual(TEXT("No sigil granted while active run is unsettled"),
        GameInstance->GetProgress().Inventory.CountOwned(TEXT("sigil_hearth")), 0);
    return true;
}
#endif

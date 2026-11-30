#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimInstance.h"
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/World.h"
#include "Extraction/DarkerSaveSlots.h"
#include "Game/DarkerPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"
#include <limits>

namespace
{
constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
using Slot = EDarkerEquipSlot;

bool WriteLegacyGeneration(UDarkerSaveGame& Save, const FString& Path)
{
    TArray<uint8> Bytes;
    if (!UGameplayStatics::SaveGameToMemory(&Save, Bytes)) return false;
    const int32 Size = Bytes.Num();
    Bytes.AddUninitialized(FSHA1::DigestSize);
    FSHA1::HashBuffer(Bytes.GetData(), Size, Bytes.GetData() + Size);
    return FFileHelper::SaveArrayToFile(Bytes, *Path);
}

const FDarkerGridEntry* FindM6Item(const FDarkerInventoryContainer& Container, FName Id)
{
    return Container.Entries.FindByPredicate([Id](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Id; });
}

void FillEmptyCells(FDarkerInventoryContainer& Container, FName Filler = TEXT("currency_gold"))
{
    for (int32 Y = 0; Y < Container.Dimensions.Y; ++Y)
        for (int32 X = 0; X < Container.Dimensions.X; ++X)
            if (!Container.At({X,Y}))
                Container.Entries.Add({DarkerItems::Create(Filler, 5), {X,Y}, false});
}

UBoxComponent* AddObstacle(UWorld& World, FVector Center, FVector Extent)
{
    auto* Actor = World.SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Actor);
    Actor->SetRootComponent(Box);
    Box->SetBoxExtent(Extent);
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->SetWorldLocation(Center);
    Box->RegisterComponent();
    return Box;
}

void TickCombat(UCombatAttributeComponent& Combat, float Seconds)
{
    static_cast<UActorComponent&>(Combat).TickComponent(Seconds, LEVELTICK_All, &Combat.PrimaryComponentTick);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerM6Migration, "DarkerRun.M6.SaveMigrationV2ToV3", Flags)

bool FDarkerM6Migration::RunTest(const FString& Parameters)
{
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("M6/Automation") / FGuid::NewGuid().ToString();
    IFileManager::Get().MakeDirectory(*Directory, true);
    const FString SlotA = Directory / TEXT("DarkerRunSlot0_A.sav");
    const FString SlotB = Directory / TEXT("DarkerRunSlot0_B.sav");
    const FDarkerSaveSlots Slots(Directory);
    auto* Save = NewObject<UDarkerSaveGame>();
    Save->InitializeInventoryFromLegacy();
    Save->SaveVersion = 2;
    Save->Generation = 7;
    Save->Revision = FGuid::NewGuid();
    Save->HideoutTier = 3;
    Save->Inventory.Pouch.Dimensions = {3,3};
    auto& Equipment = Save->Inventory.Equipment;
    Equipment.Entries.Reset();
    const auto Sword = DarkerItems::Create(TEXT("t1_iron_sword"));
    auto Shield = DarkerItems::Create(TEXT("t3_plank_shield"));
    Shield.Affixes.Add({TEXT("block_stamina_cost"), 3, -.25f});
    auto Plate = DarkerItems::Create(TEXT("t3_lord_plate"));
    Plate.Affixes.Add({TEXT("max_health"), 3, 30.f});
    Plate.InscriptionTags.Add(TEXT("sigil_ward"));
    Equipment.Entries = {{Sword, {0,0}, false}, {Shield, {1,0}, false}, {Plate, {2,0}, false}};
    Equipment.Dimensions = {3,1};
    auto Reliquary = DarkerItems::Create(TEXT("reliquary_silver"));
    Reliquary.TableVersion = 1;
    Save->Inventory.Pouch.Entries.Add({Reliquary, {0,0}, true});
    Save->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("cons_bandage"), 3));
    Save->ActiveRun.Before = Save->Inventory;
    Save->ActiveRun.RunId = FGuid::NewGuid();
    Save->ActiveRun.Map = EDarkerMap::Prison;
    Save->ActiveRun.Health = 121;
    FDarkerCorpseLoot Corpse;
    const auto Trophy = DarkerItems::Create(TEXT("treasure_troll_trophy"));
    Corpse.Contents.Insert(Trophy);
    Save->Inventory.Corpses.Add(TEXT("legacy_troll"), Corpse);
    Save->LastReceipt.RunId = FGuid::NewGuid();
    Save->LastReceipt.Result = EDarkerReturn::Defeat;
    Save->LastReceipt.Lost.Add(Shield);
    Save->LastReceipt.bPending = true;
    Save->SettledRunIds.Add(Save->LastReceipt.RunId.ToString());
    Save->UpdateStatistics();

    TestTrue(TEXT("Write checked v2 generation"), WriteLegacyGeneration(*Save, SlotA));
    Save->Generation = 8;
    Save->Revision = FGuid::NewGuid();
    // Mirrors old default-valued 3x1 dimensions omitted by the UE save archive.
    Save->Inventory.Equipment.Dimensions = Save->ActiveRun.Before.Equipment.Dimensions = {8,1};
    TestTrue(TEXT("Write a newer v2 generation with omitted dimensions"), WriteLegacyGeneration(*Save, SlotB));
    bool bMigrated = false;
    auto* Read = Slots.ReadLatest(&bMigrated);
    if (!TestNotNull(TEXT("Read and migrate v2 before v3 validation"), Read)) return false;
    TestTrue(TEXT("Newest valid generation and revision survive conversion"),
        bMigrated && Read->Generation == 8 && Read->Revision == Save->Revision);
    TestTrue(TEXT("V3 validates with no starter, currency or unlock grants"),
        Read->Validate() && Read->SaveVersion == 3 && Read->Gold == Save->Gold && Read->Sigils == Save->Sigils
        && Read->Inventory.Equipment.Entries.Num() == 3 && Read->UnlockedWhetblades.IsEmpty()
        && Read->UnlockedBossBlueprints.IsEmpty());
    for (const auto* State : {&Read->Inventory, &Read->ActiveRun.Before})
    {
        const auto* Recovered = State->Equipment.AtSlot(Slot::Chest);
        const auto* Off = State->Equipment.AtSlot(Slot::OffHand);
        const auto* Box = State->Pouch.Find(Reliquary.InstanceId);
        TestTrue(TEXT("Chest and shield retain instance identities and affixes"),
            Recovered && Recovered->Item.InstanceId == Plate.InstanceId && Recovered->Item.Affixes == Plate.Affixes
            && Recovered->Item.InscriptionTags == Plate.InscriptionTags
            && Off && Off->Item.InstanceId == Shield.InstanceId && Off->Item.Affixes[0].Id == TEXT("guard_poise_cost")
            && Off->Item.Affixes[0].Value == -.25f);
        TestTrue(TEXT("Rotation, seeds, table version and stacks survive"),
            Box && Box->bRotated && Box->Item.ReliquarySeed == Reliquary.ReliquarySeed
            && Box->Item.TableVersion == Reliquary.TableVersion && State->Backpack.Count(TEXT("cons_bandage")) == 3);
    }
    TestEqual(TEXT("Lord plate adds 30 HP once"), Read->PlayerMaxHealth(), 130);
    TestTrue(TEXT("Active run, corpse, pending receipt and settled ID survive"),
        Read->ActiveRun.RunId == Save->ActiveRun.RunId && Read->ActiveRun.Health == 121
        && Read->Inventory.Corpses.FindChecked(TEXT("legacy_troll")).Contents.Find(Trophy.InstanceId)
        && Read->LastReceipt.RunId == Save->LastReceipt.RunId && Read->LastReceipt.bPending
        && Read->SettledRunIds == Save->SettledRunIds && Read->LastReceipt.Lost[0].Affixes[0].Id == TEXT("guard_poise_cost"));
    const FGuid OldRevision = Read->Revision;
    Read->Generation = 9;
    Read->Revision = FGuid::NewGuid();
    TestFalse(TEXT("Wrong revision cannot publish a migration"), Slots.Write(*Read, 8, FGuid::NewGuid()));
    if (!TestTrue(TEXT("Publish v3 as the next A/B generation"), Slots.Write(*Read, 8, OldRevision))) return false;
    const auto* Reloaded = Slots.ReadLatest(&bMigrated);
    TestTrue(TEXT("Restart reads v3 directly"), Reloaded && !bMigrated && Reloaded->Revision == Read->Revision);
    FFileHelper::SaveStringToFile(TEXT("truncated"), *SlotA);
    const auto* Fallback = Slots.ReadLatest(&bMigrated);
    TestTrue(TEXT("Recover untouched v2 after corruption of latest v3"), Fallback && bMigrated && Fallback->Generation == 8);

    FString Error;
    auto MigratedInventory = Read->Inventory;
    TestTrue(TEXT("Open migrated v1 silver reliquary"), MigratedInventory.ResolveReliquary(
        EDarkerContainer::Pouch, Reliquary.InstanceId, false, false, Error));
    TestEqual(TEXT("Migrated v1 silver retains its guaranteed chalice"),
        MigratedInventory.Stash.Count(TEXT("treasure_silver_chalice")), 1);
    TestTrue(TEXT("Migrated v1 silver grants both sigils without M6 rewards"),
        MigratedInventory.Stash.Count(TEXT("sigil_ward")) == 1 && MigratedInventory.Stash.Count(TEXT("sigil_hearth")) == 1
        && MigratedInventory.Stash.Count(TEXT("stone_2")) == 0
        && MigratedInventory.Stash.Entries.Num() == Read->Inventory.Stash.Entries.Num() + 3);

    const FString RealFixture = FPaths::ProjectDir() / TEXT("Saved/M6/LegacyM4");
    if (IFileManager::Get().DirectoryExists(*RealFixture))
    {
        const FDarkerSaveSlots RealSlots(RealFixture);
        auto* Real = RealSlots.ReadLatest(&bMigrated);
        if (!TestNotNull(TEXT("Load actual M4 A/B profile copy"), Real)) return false;
        TestTrue(TEXT("Real M4 active run migrated"),
            bMigrated && Real->ActiveRun.IsActive() && Real->Validate() && Real->Inventory.Equipment.AtSlot(Slot::Chest));
        auto RecoveredInventory = Real->Inventory;
        const auto* Silver = FindM6Item(RecoveredInventory.Loot, TEXT("reliquary_silver"));
        if (!TestTrue(TEXT("Actual M4 save contains a v1 silver reliquary"), Silver && Silver->Item.TableVersion == 1))
            return false;
        const FGuid SilverId = Silver->Item.InstanceId;
        const int32 Chalices = RecoveredInventory.Stash.Count(TEXT("treasure_silver_chalice"));
        TestTrue(TEXT("Claim and open actual migrated M4 silver reliquary"),
            RecoveredInventory.QuickMove(EDarkerContainer::Loot, EDarkerContainer::Backpack, SilverId, Error)
            && RecoveredInventory.ResolveReliquary(EDarkerContainer::Backpack, SilverId, false, false, Error));
        TestEqual(TEXT("Actual migrated M4 silver grants the v1 chalice"),
            RecoveredInventory.Stash.Count(TEXT("treasure_silver_chalice")), Chalices + 1);
        AddInfo(FString::Printf(TEXT("Real M4 A/B fixture: generation %lld, HP %d"), Real->Generation, Real->ActiveRun.Health));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerM6Equipment, "DarkerRun.M6.EightSlotAndTalismans", Flags)

bool FDarkerM6Equipment::RunTest(const FString& Parameters)
{
    auto* Game = NewObject<UDarkerGameInstance>();
    Game->InitTransientForTest();
    auto* Save = Game->GetMutableProgressForTest();
    auto& Items = Save->Inventory;
    const auto Gear = {TEXT("t1_hood"), TEXT("t1_gloves"), TEXT("t1_boots"), TEXT("tali_feather_charm"), TEXT("tali_troll_blood")};
    for (const auto* Id : Gear)
        TestTrue(Id, Items.Equipment.Insert(DarkerItems::Create(Id)));
    TestEqual(TEXT("All eight slots occupied"), Items.Equipment.Entries.Num(), 8);
    for (int32 Index = 0; Index < 8; ++Index)
        TestEqual(TEXT("Logical slot round-trip"), FDarkerInventoryContainer::SlotToCell(FDarkerInventoryContainer::CellToSlot(Index)).X, Index);
    TestEqual(TEXT("Troll talisman adds maximum HP"), Save->PlayerMaxHealth(), 135);
    TestTrue(TEXT("Light load and feather charm give move and dodge bonuses"),
        Items.MovementMultiplier() == 1.14f && Items.DodgeMultiplier() == 1.2f);

    FString Error;
    const auto Feather = DarkerItems::Create(TEXT("tali_feather_charm"));
    Items.Backpack.Insert(Feather);
    TestFalse(TEXT("Duplicate talisman rejected instead of replacing the other talisman"),
        Items.QuickMove(EDarkerContainer::Backpack, EDarkerContainer::Equipment, Feather.InstanceId, Error));
    TestTrue(TEXT("Rejected talisman stays in backpack"), Items.Backpack.Find(Feather.InstanceId) != nullptr);
    const FGuid Shield = Items.Equipment.AtSlot(Slot::OffHand)->Item.InstanceId;
    const auto Axe = DarkerItems::Create(TEXT("t2_battle_axe"));
    Items.Backpack.Insert(Axe);
    TestTrue(TEXT("Two-hander equips"), Items.QuickMove(EDarkerContainer::Backpack, EDarkerContainer::Equipment, Axe.InstanceId, Error));
    TestTrue(TEXT("Offhand locked with original GUID and zero guard stats"),
        Items.Equipment.IsOffHandLocked() && Items.Equipment.AtSlot(Slot::OffHand)->Item.InstanceId == Shield
        && !DarkerCrafting::EquipmentBonuses(Items).bCanBlock);
    auto Drag = Items;
    TestFalse(TEXT("Cannot drag a locked offhand out of equipment"),
        Drag.Move(EDarkerContainer::Equipment, EDarkerContainer::Stash, Shield, {8, 8}, false, Error));
    auto Quick = Items;
    TestFalse(TEXT("Cannot quick-move a locked offhand out of equipment"),
        Quick.QuickMove(EDarkerContainer::Equipment, EDarkerContainer::Backpack, Shield, Error));
    for (const auto* Attempt : {&Drag, &Quick})
        TestTrue(TEXT("Rejected offhand move keeps shield and container revisions"),
            Attempt->Equipment.Find(Shield) && !Attempt->Backpack.Find(Shield) && !Attempt->Stash.Find(Shield)
            && Attempt->Equipment.Version == Items.Equipment.Version && Attempt->Backpack.Version == Items.Backpack.Version
            && Attempt->Stash.Version == Items.Stash.Version);
    const auto Torch = DarkerItems::Create(TEXT("t1_iron_torch"));
    Items.Backpack.Insert(Torch);
    TestFalse(TEXT("Cannot equip into locked offhand"),
        Items.QuickMove(EDarkerContainer::Backpack, EDarkerContainer::Equipment, Torch.InstanceId, Error));
    FDarkerInventoryState ToolOnly;
    ToolOnly.Equipment.Insert(Torch);
    TestFalse(TEXT("Torch never grants a block"), DarkerCrafting::EquipmentBonuses(ToolOnly).bCanBlock);

    for (const int32 Gold : {1399, 1400, 2400, 2401})
    {
        FDarkerInventoryState Load;
        const int32 First = FMath::Min(Gold, 999);
        Load.Backpack.Insert(DarkerItems::Create(TEXT("currency_gold"), First));
        Load.Backpack.Insert(DarkerItems::Create(TEXT("currency_gold"), FMath::Min(Gold - First, 999)));
        if (Gold > 1998) Load.Backpack.Insert(DarkerItems::Create(TEXT("currency_gold"), Gold - 1998));
        const float Move = Gold < 1400 ? 1.06f : Gold > 2400 ? .90f : 1.f;
        const float Dodge = Gold < 1400 ? 1.2f : Gold > 2400 ? .78f : 1.f;
        TestTrue(TEXT("Inclusive 14 and 24 kg load boundaries"),
            Load.MovementMultiplier() == Move && Load.DodgeMultiplier() == Dodge);
    }

    Save->UnlockedWhetblades.Add(TEXT("whetblade_iron"));
    Save->UnlockedBossBlueprints.Add(TEXT("boss_troll_club"));
    const auto PouchItem = DarkerItems::Create(TEXT("stone_1"));
    Items.Pouch.Insert(PouchItem);
    const int32 Gold = Save->Gold;
    const int32 BackpackItems = Items.Backpack.Entries.Num();
    if (!TestTrue(TEXT("Begin real expedition transaction"), Game->BeginRun(EDarkerMap::Prison, Error))) return false;
    Game->EnterMap(EDarkerMap::Prison);
    if (!TestTrue(TEXT("Settle real death transaction"), Game->SettleRun(Game->GetProgress().ActiveRun.RunId,
        EDarkerReturn::Defeat, Error))) return false;
    const auto& After = Game->GetProgress();
    TestTrue(TEXT("Death removes all eight slots including locked shield, plus backpack"),
        After.Inventory.Equipment.Entries.IsEmpty() && After.Inventory.Backpack.Entries.IsEmpty()
        && After.LastReceipt.Lost.Num() == 8 + BackpackItems
        && After.LastReceipt.Lost.ContainsByPredicate([Shield](const FDarkerItemInstance& I) { return I.InstanceId == Shield; }));
    TestTrue(TEXT("Death retains pouch, stash, camp tier, and permanent unlocks"),
        After.Inventory.Pouch.Find(PouchItem.InstanceId) && After.Gold == Gold && After.HideoutTier == 1
        && After.UnlockedWhetblades.Contains(TEXT("whetblade_iron")) && After.UnlockedBossBlueprints.Contains(TEXT("boss_troll_club")));
    Game->EnterMap(EDarkerMap::Hideout);
    TestTrue(TEXT("Starter claim works after the loss"), Game->ClaimStarter(Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerM6Forge, "DarkerRun.M6.UpgradeInfusionAndRemembrance", Flags)

bool FDarkerM6Forge::RunTest(const FString& Parameters)
{
    auto* Game = NewObject<UDarkerGameInstance>();
    Game->InitTransientForTest();
    auto* Save = Game->GetMutableProgressForTest();
    auto& Stash = Save->Inventory.Stash;
    const auto Sword = Save->Inventory.Equipment.AtSlot(Slot::MainHand)->Item.InstanceId;
    Stash.Insert(DarkerItems::Create(TEXT("currency_gold"), 900));
    Stash.Insert(DarkerItems::Create(TEXT("currency_gold"), 600));
    for (const TCHAR* Id : {TEXT("stone_1"), TEXT("stone_2"), TEXT("stone_3"), TEXT("mat_iron_ore")})
        Stash.Insert(DarkerItems::Create(Id, 5));
    Save->UpdateStatistics();
    FString Error;
    TestTrue(TEXT("New save has no demo unlocks"), Save->UnlockedWhetblades.IsEmpty() && Save->UnlockedBossBlueprints.IsEmpty());
    TestTrue(TEXT("Lv1 permits upgrade +1"), Game->UpgradeItem(Sword, Error));
    TestFalse(TEXT("Lv1 blocks +2 and Keen"), Game->UpgradeItem(Sword, Error) || Game->InfuseItem(Sword, EDarkerInfusion::Keen, Error));
    Save = Game->GetMutableProgressForTest();
    Save->HideoutTier = 3;
    Save->Inventory.Pouch.Dimensions = {3,3};
    for (const TCHAR* Id : {TEXT("whetblade_iron"), TEXT("whetblade_blood"), TEXT("whetblade_frost"), TEXT("whetblade_somber")})
    {
        const auto Whetblade = DarkerItems::Create(Id);
        Game->GetMutableProgressForTest()->Inventory.Stash.Insert(Whetblade);
        TestTrue(Id, Game->SacrificeWhetblade(Whetblade.InstanceId, Error));
        TestTrue(TEXT("Sacrifice is permanent and consumes the instance"),
            Game->GetProgress().UnlockedWhetblades.Contains(Id) && !Game->GetInventory().Stash.Find(Whetblade.InstanceId));
    }
    const int32 Before = Game->GetProgress().Gold;
    for (int32 Level = 2; Level <= 5; ++Level)
        TestTrue(TEXT("Pay exact upgrade cost"), Game->UpgradeItem(Sword, Error));
    TestEqual(TEXT("Somber reduces +4 and +5 gold by 25 percent"), Before - Game->GetProgress().Gold, 535);
    TestFalse(TEXT("Cannot upgrade beyond +5"), Game->UpgradeItem(Sword, Error));
    for (const auto Infusion : {EDarkerInfusion::Heavy, EDarkerInfusion::Keen, EDarkerInfusion::Blood, EDarkerInfusion::Frost})
        TestTrue(TEXT("Valid unlocked infusion commits"), Game->InfuseItem(Sword, Infusion, Error));
    const auto* Forged = Game->GetInventory().Equipment.Find(Sword);
    TestTrue(TEXT("Upgrade and infusion preserve weapon GUID"), Forged && Forged->Item.UpgradeLevel == 5
        && Forged->Item.Infusion == EDarkerInfusion::Frost);
    TestEqual(TEXT("Four infusion switches cost one ore each"), Game->GetInventory().CountOwned(TEXT("mat_iron_ore")), 1);

    const auto Rem = DarkerItems::Create(TEXT("rem_tomb_knight"));
    Save = Game->GetMutableProgressForTest();
    Save->Inventory.Pouch.Insert(Rem);
    const auto OpenStash = Save->Inventory.Stash;
    const auto OpenPack = Save->Inventory.Backpack;
    FillEmptyCells(Save->Inventory.Stash);
    FillEmptyCells(Save->Inventory.Backpack);
    Save->UpdateStatistics();
    const int64 Generation = Save->Generation;
    TestFalse(TEXT("Full stash and backpack roll back remembrance sacrifice"), Game->SacrificeRemembrance(Rem.InstanceId, Error));
    TestTrue(TEXT("Rollback retains remembrance and grants neither weapon nor blueprint"),
        Game->GetProgress().Generation == Generation && Game->GetInventory().Pouch.Find(Rem.InstanceId)
        && Game->GetInventory().CountOwned(TEXT("boss_tomb_greatsword")) == 0 && Game->GetProgress().UnlockedBossBlueprints.IsEmpty());
    Save->Inventory.Stash = OpenStash;
    Save->Inventory.Backpack = OpenPack;
    Save->UpdateStatistics();
    TestFalse(TEXT("Locked blueprint cannot recast"), Game->RecastBossWeapon(TEXT("boss_tomb_greatsword"), Error));
    TestTrue(TEXT("Sacrifice atomically unlocks and awards first boss weapon"), Game->SacrificeRemembrance(Rem.InstanceId, Error));
    const auto* Boss = FindM6Item(Game->GetInventory().Stash, TEXT("boss_tomb_greatsword"));
    if (!TestNotNull(TEXT("Boss weapon delivered"), Boss)) return false;
    const FGuid BossId = Boss->Item.InstanceId;
    TestFalse(TEXT("Boss weapons cannot infuse"), Game->InfuseItem(BossId, EDarkerInfusion::Frost, Error));
    TestTrue(TEXT("Boss weapons can upgrade"), Game->UpgradeItem(BossId, Error));
    Save = Game->GetMutableProgressForTest();
    TestTrue(TEXT("Fund recast with ore left after payment"),
        Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("mat_iron_ore"), 8)));
    const auto StashBeforeFill = Save->Inventory.Stash;
    const auto PackBeforeFill = Save->Inventory.Backpack;
    FillEmptyCells(Save->Inventory.Stash, TEXT("stone_1"));
    FillEmptyCells(Save->Inventory.Backpack, TEXT("stone_1"));
    const auto RecastBefore = Save->Inventory;
    const auto RecastBlueprints = Save->UnlockedBossBlueprints;
    const int64 RecastGeneration = Save->Generation;
    const FGuid RecastRevision = Save->Revision;
    const int32 RecastGold = Save->Gold;
    TestTrue(TEXT("Recast can debit all costs before delivery fails"),
        RecastGold >= 180 && RecastBefore.CountOwned(TEXT("mat_iron_ore")) > 8
        && RecastBefore.CountOwned(TEXT("stone_2")) > 1);
    if (!TestFalse(TEXT("Full stash and backpack prevent delivery of a paid recast"),
        Game->RecastBossWeapon(TEXT("boss_tomb_greatsword"), Error))) return false;
    const auto& RecastAfter = Game->GetProgress();
    TestTrue(TEXT("Recast rollback preserves save generation, revision and unlocked blueprints"),
        RecastAfter.Generation == RecastGeneration && RecastAfter.Revision == RecastRevision
        && RecastAfter.UnlockedBossBlueprints == RecastBlueprints);
    TestEqual(TEXT("Recast rollback preserves recorded gold"), RecastAfter.Gold, RecastGold);
    for (const TCHAR* Id : {TEXT("currency_gold"), TEXT("mat_iron_ore"), TEXT("stone_1"), TEXT("stone_2"), TEXT("stone_3"),
        TEXT("boss_tomb_greatsword")})
        TestEqual(FString::Printf(TEXT("Recast rollback preserves count of %s"), Id),
            RecastAfter.Inventory.CountOwned(Id), RecastBefore.CountOwned(Id));
    for (const auto Kind : {EDarkerContainer::Stash, EDarkerContainer::Backpack, EDarkerContainer::Equipment, EDarkerContainer::Pouch})
        TestEqual(TEXT("Recast rollback preserves inventory entry count"),
            RecastAfter.Inventory.Get(Kind).Entries.Num(), RecastBefore.Get(Kind).Entries.Num());
    Save->Inventory.Stash = StashBeforeFill;
    Save->Inventory.Backpack = PackBeforeFill;
    TestTrue(TEXT("Unlocked blueprint can recast with supplies"), Game->RecastBossWeapon(TEXT("boss_tomb_greatsword"), Error));
    TestEqual(TEXT("Exactly two boss weapons including first award"), Game->GetInventory().CountOwned(TEXT("boss_tomb_greatsword")), 2);

    for (const TCHAR* Id : {TEXT("reliquary_silver"), TEXT("reliquary_gold")})
    {
        FDarkerInventoryState RollA;
        const auto Box = DarkerItems::Create(Id);
        TestEqual(TEXT("New M6 reliquary uses the v2 table"), Box.TableVersion, 2);
        RollA.Backpack.Insert(Box);
        auto RollB = RollA;
        TestTrue(TEXT("Open both copies of identical sealed reliquary"),
            RollA.ResolveReliquary(EDarkerContainer::Backpack, Box.InstanceId, false, false, Error)
            && RollB.ResolveReliquary(EDarkerContainer::Backpack, Box.InstanceId, false, false, Error));
        TestTrue(TEXT("Seed and table version select the same reward"), !RollA.Stash.Entries.IsEmpty()
            && !RollB.Stash.Entries.IsEmpty() && RollA.Stash.Entries.Last().Item.ItemId == RollB.Stash.Entries.Last().Item.ItemId);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerM6Combat, "DarkerRun.M6.NoStaminaSkillAndStatus", Flags)

bool FDarkerM6Combat::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* AttributeOwner = World->SpawnActor<AActor>();
    auto* Target = NewObject<UCombatAttributeComponent>(AttributeOwner);
    Target->RegisterComponent();
    Target->Initialize(200.f, 100.f);
    FCombatEquipment Shield;
    Shield.MaxHealth = 200.f;
    Shield.bCanBlock = true;
    Shield.BlockMitigationPct = 65.f;
    Shield.GuardPoise = 40.f;
    Target->SetPlayerEquipment(Shield, true);
    Target->SetGuarding(true);
    FCombatHitSpec Hit;
    Hit.RawDamage = 20.f;
    Hit.PoiseDamage = 30.f;
    Hit.GuardDamage = 20.f;
    Hit.bShieldContact = true;
    Hit.SourceLocation = FVector(100, 0, 0);
    Hit.Status = ECombatStatus::Bleed;
    Hit.StatusBuildup = 100.f;
    int32 Events = 0;
    Target->OnCombatEvent.AddLambda([&Events](EWeaponCombatEvent) { ++Events; });
    const auto Block = Target->ApplyCombatHit(Hit);
    TestTrue(TEXT("Shield applies chip, separate guard damage, and 35 percent status"),
        Block.bBlocked && FMath::IsNearlyEqual(Block.Damage, 7.f, KINDA_SMALL_NUMBER) && Target->GetGuardPoise() == 20.f
        && Target->GetPoise() == 100.f && FMath::IsNearlyEqual(Target->GetStatus(ECombatStatus::Bleed).Buildup, 35.f, KINDA_SMALL_NUMBER));
    TestEqual(TEXT("Shield break uses one final event"), Target->ApplyCombatHit(Hit).Event, EWeaponCombatEvent::GuardBroken);
    TestEqual(TEXT("Each accepted hit emitted one result"), Events, 2);
    const auto Bleed = Target->ApplyCombatHit(Hit);
    TestTrue(TEXT("Bleed bursts for 12 percent maximum HP and staggers"), Bleed.Event == EWeaponCombatEvent::Staggered
        && FMath::IsNearlyEqual(Bleed.Damage, 44.f) && Target->GetStatus(ECombatStatus::Bleed).Buildup == 0.f);
    Target->RestoreLivingHealth(3.f);
    TickCombat(*Target, 4.f);
    Target->SetGuarding(true);
    Hit.GuardDamage = 200.f;
    TestEqual(TEXT("Lethal chip supersedes guard break"), Target->ApplyCombatHit(Hit).Event, EWeaponCombatEvent::Death);
    TestEqual(TEXT("Lethal hit still emitted exactly one event"), Events, 4);

    Target->Initialize(200.f, 100.f);
    Hit = {};
    Hit.RawDamage = 10.f;
    Hit.Status = ECombatStatus::Frostbite;
    Hit.StatusBuildup = 100.f;
    TestEqual(TEXT("Frost burst is 10 percent max HP"), Target->ApplyCombatHit(Hit).Damage, 30.f);
    Hit.Status = ECombatStatus::None;
    TestTrue(TEXT("Frost makes damage 15 percent higher"), FMath::IsNearlyEqual(Target->ApplyCombatHit(Hit).Damage, 11.5f));
    Hit.bFire = true;
    TestTrue(TEXT("Fire clears frost and resets its buildup"),
        Target->ApplyCombatHit(Hit).Damage == 10.f && Target->GetStatus(ECombatStatus::Frostbite).ActiveRemaining == 0.f
        && Target->GetStatus(ECombatStatus::Frostbite).Buildup == 0.f);
    Hit = {};
    Hit.Status = ECombatStatus::ScarletRot;
    Hit.StatusBuildup = 100.f;
    Target->ApplyCombatHit(Hit);
    const float BeforeRot = Target->GetHP();
    TickCombat(*Target, 1.f);
    TestEqual(TEXT("Player rot ticks four HP per second"), Target->GetHP(), BeforeRot - 4.f);
    Target->CureStatus(ECombatStatus::ScarletRot);
    Target->StartHealing(90.f, 15.f);
    TickCombat(*Target, 5.f);
    TestEqual(TEXT("Cure stops rot and salve restores 6 HP per second"), Target->GetHP(), BeforeRot + 26.f);
    Target->Initialize(300.f, 100.f);
    Target->MarkHostileNPC();
    Target->ApplyCombatHit(Hit);
    TickCombat(*Target, 18.f);
    TestEqual(TEXT("Enemy rot ticks 12 HP per second for exactly 18 seconds"), Target->GetHP(), 84.f);

    AddObstacle(*World, FVector(0., 0., -50.), FVector(3000., 3000., 50.));
    auto* Game = NewObject<UDarkerGameInstance>();
    Game->InitTransientForTest();
    World->SetGameInstance(Game);
    auto* Pawn = World->SpawnActor<ADarkSwordCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
    auto* Controller = World->SpawnActor<ADarkerPlayerController>();
    auto* Defender = World->SpawnActor<ADarkSwordCharacter>(FVector(170, 0, 100), FRotator(0, 180, 0));
    if (!Pawn || !Controller || !Defender) return false;
    Controller->PlayerInput = NewObject<UPlayerInput>(Controller);
    Controller->Possess(Pawn);
    Controller->SetControlRotation(FRotator::ZeroRotator);
    Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Defender->Combat->Initialize(1000.f, 100.f);
    Defender->Combat->MarkHostileNPC();
    Shield.MaxHealth = 1000.f;
    Defender->Combat->SetPlayerEquipment(Shield, true);

    FString Error;
    auto* Anim = Pawn->GetMesh()->GetAnimInstance();
    auto Equip = [&](FName Id, int32 Upgrade = 0, EDarkerInfusion Infusion = EDarkerInfusion::Standard)
    {
        auto Item = DarkerItems::Create(Id);
        Item.UpgradeLevel = Upgrade;
        Item.Infusion = Infusion;
        const bool bEquipped = TestTrue(FString::Printf(TEXT("Equip %s through inventory transaction"), *Id.ToString()),
            Game->GetMutableProgressForTest()->Inventory.Stash.Insert(Item)
            && Game->QuickMove(EDarkerContainer::Stash, EDarkerContainer::Equipment, Item.InstanceId, Error));
        Controller->PlayerTick(.01f);
        return bEquipped;
    };
    auto EndAnimation = [&]()
    {
        Anim->Montage_Stop(0.f);
        Controller->PlayerTick(.01f);
    };
    Controller->PlayerTick(.01f);
    const auto* Sword = Game->GetInventory().Equipment.AtSlot(Slot::MainHand);
    if (!TestNotNull(TEXT("Starter sword equipped"), Sword)) return false;
    const auto OriginalSword = Sword->Item;
    Pawn->Combat->SetGuarding(true);
    const float MaxGuard = Pawn->Combat->GetMaxGuardPoise();
    FCombatHitSpec GuardHit;
    GuardHit.GuardDamage = MaxGuard * .5f;
    GuardHit.SourceLocation = Pawn->GetActorLocation() + FVector(100, 0, 0);
    GuardHit.bShieldContact = true;
    TestTrue(TEXT("Starter shield takes half its guard capacity in damage"),
        MaxGuard > 0.f && Pawn->Combat->ApplyCombatHit(GuardHit).bBlocked && Pawn->Combat->GetGuardPoise() == MaxGuard * .5f);
    if (!Equip(TEXT("t2_battle_axe"))) return false;
    EndAnimation();
    TestTrue(TEXT("Two-hander hides the shield and suppresses its guard capacity"),
        !Pawn->HasOffHand() && Pawn->Combat->GetMaxGuardPoise() == 0.f);
    if (!TestTrue(TEXT("Re-equip original one-hander from stash"),
        Game->QuickMove(EDarkerContainer::Stash, EDarkerContainer::Equipment, OriginalSword.InstanceId, Error))) return false;
    Controller->PlayerTick(.01f);
    EndAnimation();
    TestTrue(TEXT("Switching back to one hand restores the shield with its previous depletion"),
        Pawn->HasOffHand() && Pawn->Combat->GetMaxGuardPoise() == MaxGuard && Pawn->Combat->GetGuardPoise() == MaxGuard * .5f);
    TickCombat(*Pawn->Combat, 2.f);
    TestEqual(TEXT("Normal recovery restores guard poise"), Pawn->Combat->GetGuardPoise(), MaxGuard);

    const auto Standard = Pawn->Combat->GetEquipment();
    TestTrue(TEXT("+0 sword has base damage and Q cooldown"),
        Standard.Damage == 26.f && Standard.SkillCooldown == 8.f);
    Defender->Combat->SetGuarding(true);
    TestTrue(TEXT("Iron sword Q is accepted"), Controller->TryUseInnateSkill());
    if (auto* Montage = Anim->GetCurrentActiveMontage())
        Anim->Montage_SetPosition(Montage, .75f);
    Controller->PlayerTick(.02f);
    TestTrue(TEXT("Real Q target query produces shield chip and break"),
        Defender->Combat->GetHP() < 1000.f && Defender->Combat->GetGuardPoise() == 0.f
        && Defender->Combat->GetEvent() == EWeaponCombatEvent::GuardBroken);
    const double Ready = Controller->GetSkillCooldownRemaining(TEXT("ready_thrust"));
    EndAnimation();
    const auto RevisionBefore = Game->GetInventory().Equipment.Version;
    if (!Equip(OriginalSword.ItemId, 5, EDarkerInfusion::Keen)) return false;
    EndAnimation();
    const auto* KeenSword = Game->GetInventory().Equipment.AtSlot(Slot::MainHand);
    const auto Keen = Pawn->Combat->GetEquipment();
    TestTrue(TEXT("Swap bumps equipment revision and refreshes the instance under the same ItemId"),
        KeenSword && KeenSword->Item.ItemId == OriginalSword.ItemId && KeenSword->Item.InstanceId != OriginalSword.InstanceId
        && KeenSword->Item.InstanceId == Keen.WeaponInstanceId && Game->GetInventory().Equipment.Version > RevisionBefore);
    TestTrue(TEXT("Swap same SkillId with +5 Keen retains in-flight cooldown"),
        Ready > 0. && Controller->GetSkillCooldownRemaining(TEXT("ready_thrust")) == Ready && !Controller->TryUseInnateSkill());
    TestTrue(TEXT("Real loadout refresh applies +5 Keen damage and Q cooldown"),
        FMath::IsNearlyEqual(Keen.Damage, 46.41f, KINDA_SMALL_NUMBER)
        && FMath::IsNearlyEqual(Keen.SkillCooldown, 6.56f, KINDA_SMALL_NUMBER) && Keen.SkillId == Standard.SkillId);

    for (const float Factor : {1.2f, 1.f, .78f})
    {
        auto Gear = Pawn->Combat->GetEquipment();
        Gear.DodgeDistance = Factor;
        Pawn->Combat->SetPlayerEquipment(Gear, true);
        Pawn->SetActorLocation(FVector(0, 0, 100));
        TestTrue(TEXT("Dodge accepted without stamina"), Controller->TriggerDodge(FVector(0, 1, 0)));
        TestTrue(TEXT("Dodge i-frames evade a real hit"), Pawn->Combat->ApplyCombatHit({20.f}).bEvaded);
        for (int32 Frame = 0; Frame < 12; ++Frame)
            Controller->PlayerTick(1.f / 60.f);
        TestTrue(TEXT("Swept world displacement follows its load tier"),
            FMath::IsNearlyEqual(Pawn->GetActorLocation().Y, 240. * Factor, .75));
        TickCombat(*Pawn->Combat, .30f);
        TestFalse(TEXT("I-frames expire"), Pawn->Combat->ApplyCombatHit({0.f}).bEvaded);
        EndAnimation();
    }

    AddObstacle(*World, FVector(0, 100, 100), FVector(120, 10, 100));
    Pawn->SetActorLocation(FVector(0, 0, 100));
    TestTrue(TEXT("Dodge into wall starts"), Controller->TriggerDodge(FVector(0, 1, 0)));
    for (int32 Frame = 0; Frame < 12; ++Frame)
        Controller->PlayerTick(1.f / 60.f);
    TestTrue(TEXT("Dodge sweep stops before the wall"), Pawn->GetActorLocation().Y > 0. && Pawn->GetActorLocation().Y < 90.);
    TickCombat(*Pawn->Combat, .30f);
    EndAnimation();
    if (!Equip(TEXT("tali_warrior_shard")) || !Equip(TEXT("t2_engraved_sword"), 1, EDarkerInfusion::Keen))
        return false;
    EndAnimation();
    TestTrue(TEXT("Keen and Warrior Shard each apply their cooldown reduction"),
        FMath::IsNearlyEqual(Pawn->Combat->GetEquipment().SkillCooldown, 9.f * .82f * .82f, KINDA_SMALL_NUMBER));

    const TCHAR* RemainingWeapons[] = {TEXT("t1_hand_axe"), TEXT("t1_bandit_dagger"), TEXT("t2_engraved_sword"),
        TEXT("t2_battle_axe"), TEXT("t2_steel_spear"), TEXT("t2_blood_curved"), TEXT("t3_dwarf_sword"),
        TEXT("t3_runic_hammer"), TEXT("t3_frost_halberd"), TEXT("boss_tomb_greatsword"),
        TEXT("boss_blood_scythe"), TEXT("boss_ghost_blade"), TEXT("boss_troll_club")};
    TSet<FName> SkillIds{TEXT("ready_thrust")};
    for (const TCHAR* Id : RemainingWeapons)
    {
        if (!Equip(Id)) return false;
        EndAnimation();
        const FName Skill = Pawn->Combat->GetEquipment().SkillId;
        TestTrue(TEXT("Every weapon has a distinct skill"), !Skill.IsNone() && !SkillIds.Contains(Skill));
        SkillIds.Add(Skill);
        const float AttackBefore = Pawn->Combat->MakeAttackHit(0.f, 0.f, 1.f).RawDamage;
        const FVector Start = Pawn->GetActorLocation();
        TestTrue(FString::Printf(TEXT("Native profile and skill accepted: %s"), Id),
            Pawn->HasMainHand() && Controller->TryUseInnateSkill() && Controller->GetSkillCooldownRemaining(Skill) > 0.);
        Controller->PlayerTick(.25f);
        if (Skill == TEXT("barbaric_roar"))
            TestTrue(TEXT("Battle cry buffs real attacks"), FMath::IsNearlyEqual(
                Pawn->Combat->MakeAttackHit(0.f, 0.f, 1.f).RawDamage, AttackBefore * 1.18f, KINDA_SMALL_NUMBER));
        if (Skill == TEXT("quickstep"))
            TestTrue(TEXT("Quickstep moves the pawn"), FVector::Dist2D(Start, Pawn->GetActorLocation()) > 25.);
        TickCombat(*Pawn->Combat, .35f);
        EndAnimation();
    }

    const TPair<FName, ECombatStatus> Boluses[] = {
        {TEXT("cons_bolus_bleed"), ECombatStatus::Bleed},
        {TEXT("cons_bolus_frost"), ECombatStatus::Frostbite},
        {TEXT("cons_bolus_rot"), ECombatStatus::ScarletRot},
    };
    if (!TestTrue(TEXT("Begin expedition to use carried boluses"), Game->BeginRun(EDarkerMap::Prison, Error)))
        return false;
    Game->EnterMap(EDarkerMap::Prison);
    for (const auto& Bolus : Boluses)
    {
        const auto Item = DarkerItems::Create(Bolus.Key);
        if (!TestTrue(TEXT("Insert bolus in backpack"), Game->GetMutableProgressForTest()->Inventory.Backpack.Insert(Item)))
            return false;
        FCombatHitSpec StatusHit;
        StatusHit.Status = Bolus.Value;
        StatusHit.StatusBuildup = Bolus.Value == ECombatStatus::Bleed ? 60.f : 100.f;
        Pawn->Combat->ApplyCombatHit(StatusHit);
        const auto& Status = Pawn->Combat->GetStatus(Bolus.Value);
        TestTrue(TEXT("Corresponding status is present before bolus"), Status.Buildup > 0.f || Status.ActiveRemaining > 0.f);
        TestTrue(FString::Printf(TEXT("%s is consumed and clears its status"), *Bolus.Key.ToString()),
            Controller->UseConsumable(EDarkerContainer::Backpack, Item.InstanceId, Error)
            && !Game->GetInventory().Backpack.Find(Item.InstanceId) && Status.Buildup == 0.f && Status.ActiveRemaining == 0.f);
    }

    Target->Initialize(200.f, 100.f);
    Shield.MaxHealth = 200.f;
    Target->SetPlayerEquipment(Shield, true);
    Target->SetGuarding(true);
    Events = 0;
    Hit = {};
    Hit.RawDamage = 20.f;
    Hit.PoiseDamage = 30.f;
    Hit.GuardDamage = 20.f;
    Hit.bShieldContact = true;
    Hit.SourceLocation = FVector(100, 0, 0);
    Hit.Status = ECombatStatus::Bleed;
    Hit.StatusBuildup = 100.f;
    for (auto Input : {&FCombatHitSpec::RawDamage, &FCombatHitSpec::PoiseDamage, &FCombatHitSpec::GuardDamage,
        &FCombatHitSpec::StatusBuildup, &FCombatHitSpec::CoatingBuildup, &FCombatHitSpec::SkillBuildup,
        &FCombatHitSpec::ArmorPenetration, &FCombatHitSpec::FrostTargetDamageBonus})
    {
        for (float Invalid : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
        {
            auto InvalidHit = Hit;
            InvalidHit.*Input = Invalid;
            const auto Result = Target->ApplyCombatHit(InvalidHit);
            if (!TestTrue(TEXT("Non-finite hit is rejected before mutating HP, poise, guard or status"),
                Result.Event == EWeaponCombatEvent::None && Result.Damage == 0.f && !Result.bBlocked && Events == 0
                && Target->GetHP() == 200.f && Target->GetPoise() == 100.f && Target->GetGuardPoise() == 40.f
                && Target->GetStatus(ECombatStatus::Bleed).Buildup == 0.f))
                return false;
        }
    }
    return true;
}
#endif


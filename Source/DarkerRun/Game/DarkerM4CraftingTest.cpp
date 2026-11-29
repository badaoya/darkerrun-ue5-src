#if WITH_DEV_AUTOMATION_TESTS
#include "CombatAttributeComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerForgeTest, "DarkerRun.M4.ForgeRecipesAndSavedAffixes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerForgeTest::RunTest(const FString& Parameters)
{
    auto* Game = NewObject<UDarkerGameInstance>();
    Game->InitTransientForTest();
    auto* Save = Game->GetMutableProgressForTest();
    Save->HideoutTier = 3;
    Save->Inventory.Pouch.Dimensions = {3, 3};
    Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("currency_gold"), 750));
    Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("sigil_hearth"), 2));
    Save->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("sigil_ward"), 2));
    for (int32 Batch = 0; Batch < 4; ++Batch)
        Save->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("mat_iron_ore"), 20));
    Save->UpdateStatistics();
    FString Error;
    for (const auto& Recipe : DarkerCrafting::Recipes())
        if (!TestTrue(*DarkerItems::Name(Recipe.Product), Game->ForgeItem(Recipe.Product, Error)))
            AddError(Error);
    TestEqual(TEXT("Each T3 consumed one specified sigil"), Game->GetInventory().CountOwned(TEXT("sigil_hearth")), 0);
    TestEqual(TEXT("Ward sigils in backpack were consumed"), Game->GetInventory().CountOwned(TEXT("sigil_ward")), 0);
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Serialize forged products"), UGameplayStatics::SaveGameToMemory(
        const_cast<UDarkerSaveGame*>(&Game->GetProgress()), Bytes))) return false;
    const auto* Reload = Cast<UDarkerSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Reload the record"), Reload)) return false;
    TestTrue(TEXT("Reloaded save validates"), Reload->Validate());
    auto* Combat = NewObject<UCombatAttributeComponent>();
    for (const auto& Recipe : DarkerCrafting::Recipes())
    {
        if (Recipe.Tier != 3) continue;
        const auto* Forged = Reload->Inventory.Stash.Entries.FindByPredicate(
            [&](const FDarkerGridEntry& Entry) { return Entry.Item.ItemId == Recipe.Product; });
        if (!TestNotNull(TEXT("Forged item survives reload"), Forged)) return false;
        TestTrue(TEXT("Exact affix survives reload"), Forged->Item.Affixes.Num() == 1
            && Forged->Item.Affixes[0] == Recipe.Affix && Forged->Item.InscriptionTags.Contains(Recipe.Sigil));
        FDarkerInventoryState Equipment;
        Equipment.Equipment.Insert(Forged->Item);
        const auto Bonus = DarkerCrafting::EquipmentBonuses(Equipment);
        Combat->Initialize(100.f, 100.f, 100.f);
        Combat->SetPlayerEquipment(100 + Bonus.BonusHealth, Bonus.DamageMultiplier, Bonus.PoiseMultiplier,
            Bonus.BlockCostMultiplier, true);
        if (Recipe.Product == TEXT("t3_dwarf_sword"))
            TestTrue(TEXT("Damage +15%"), FMath::IsNearlyEqual(Combat->ScaleAttackDamage(40.f), 46.f));
        if (Recipe.Product == TEXT("t3_runic_hammer"))
            TestTrue(TEXT("Poise +20%"), FMath::IsNearlyEqual(Combat->ScalePoiseDamage(50.f), 60.f, KINDA_SMALL_NUMBER));
        if (Recipe.Product == TEXT("t3_plank_shield"))
        {
            Combat->ReceiveGuardHit(40.f, 0.f);
            TestEqual(TEXT("Shield cost -25%"), Combat->GetStamina(), 70.f);
        }
        if (Recipe.Product == TEXT("t3_lord_plate"))
            TestEqual(TEXT("Plate adds 30 maximum HP"), Combat->GetMaxHP(), 130.f);
        Combat->SetPlayerEquipment(100.f, 1.f, 1.f, 1.f, false);
        TestEqual(TEXT("Unequip restores HP cap"), Combat->GetMaxHP(), 100.f);
        TestEqual(TEXT("Unequip restores damage"), Combat->ScaleAttackDamage(40.f), 40.f);
        TestEqual(TEXT("Unequip restores poise damage"), Combat->ScalePoiseDamage(50.f), 50.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerForgeRollbackTest, "DarkerRun.M4.ForgeRollback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerForgeRollbackTest::RunTest(const FString& Parameters)
{
    auto* Game = NewObject<UDarkerGameInstance>();
    Game->InitTransientForTest();
    auto* Save = Game->GetMutableProgressForTest();
    Save->HideoutTier = 3;
    auto& Inventory = Save->Inventory;
    Inventory.Pouch.Dimensions = {3, 3};
    Inventory.Stash.Entries.Reset();
    Inventory.Stash.Insert(DarkerItems::Create(TEXT("mat_iron_ore"), 20));
    Inventory.Stash.Insert(DarkerItems::Create(TEXT("sigil_hearth"), 2));
    for (auto* Container : {&Inventory.Stash, &Inventory.Backpack})
        for (int32 Y = 0; Y < Container->Dimensions.Y; ++Y)
            for (int32 X = 0; X < Container->Dimensions.X; ++X)
                if (!Container->At({X,Y}))
                    Container->Entries.Add({DarkerItems::Create(TEXT("currency_gold"), 200), {X,Y}, false});
    Save->UpdateStatistics();
    TestTrue(TEXT("Full grid fixture is valid"), Save->Validate());
    FString Error;
    TestFalse(TEXT("Full stash and backpack block forge"), Game->ForgeItem(TEXT("t3_dwarf_sword"), Error));
    TestFalse(TEXT("Different sigil cannot substitute"), Game->ForgeItem(TEXT("t3_plank_shield"), Error));
    TestEqual(TEXT("Rejected operations never advance save generation"), Game->GetProgress().Generation, int64(0));
    TestEqual(TEXT("Iron ore is intact"), Game->GetInventory().Stash.Count(TEXT("mat_iron_ore")), 20);
    TestEqual(TEXT("Hearth sigils are intact"), Game->GetInventory().Stash.Count(TEXT("sigil_hearth")), 2);
    TestEqual(TEXT("Gold is intact"), Game->GetProgress().Gold, (100 + 30 - 2) * 200);
    return true;
}
#endif

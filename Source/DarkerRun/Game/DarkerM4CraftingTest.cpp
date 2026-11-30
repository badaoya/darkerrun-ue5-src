#if WITH_DEV_AUTOMATION_TESTS
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Core/DarkerGameInstance.h"
#include "Core/DarkerSaveGame.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Monsters/CaveTrollBossCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerForgeTest, "DarkerRun.M4.ForgeRecipesAndSavedAffixes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerForgeTest::RunTest(const FString& Parameters)
{
    auto* Game = NewObject<UDarkerGameInstance>();
    Game->InitTransientForTest();
    auto* Save = Game->GetMutableProgressForTest();
    Save->HideoutTier = 3;
    Save->Inventory.Pouch.Dimensions = {3, 3};
    Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("currency_gold"), 950));
    Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("currency_gold"), 350));
    Save->Inventory.Stash.Insert(DarkerItems::Create(TEXT("sigil_hearth"), 3));
    Save->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("sigil_ward"), 3));
    for (int32 Batch = 0; Batch < 4; ++Batch)
        Save->Inventory.Backpack.Insert(DarkerItems::Create(TEXT("mat_iron_ore"), 20));
    Save->UpdateStatistics();
    FString Error;
    TArray<FDarkerRecipe> ForgeOrder(DarkerCrafting::Recipes().GetData(), DarkerCrafting::Recipes().Num());
    ForgeOrder.StableSort([](const FDarkerRecipe& A, const FDarkerRecipe& B)
    {
        const auto SizeA = DarkerItems::Find(A.Product)->GridSize;
        const auto SizeB = DarkerItems::Find(B.Product)->GridSize;
        return SizeA.X * SizeA.Y > SizeB.X * SizeB.Y;
    });
    for (const auto& Recipe : ForgeOrder)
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
        TestTrue(TEXT("Exact affix and inscription survive reload"), Forged->Item.InscriptionTags.Contains(Recipe.Sigil)
            && (Recipe.Affix.Id.IsNone() ? Forged->Item.Affixes.IsEmpty()
                : Forged->Item.Affixes.Num() == 1 && Forged->Item.Affixes[0] == Recipe.Affix));
        FDarkerInventoryState Equipment;
        Equipment.Equipment.Insert(Forged->Item);
        const auto Bonus = DarkerCrafting::EquipmentBonuses(Equipment);
        Combat->Initialize(100.f, 100.f);
        Combat->SetPlayerEquipment(Bonus, true);
        if (Recipe.Product == TEXT("t3_dwarf_sword"))
            TestTrue(TEXT("Damage +15%"), FMath::IsNearlyEqual(Combat->MakeAttackHit(0, 0, 1).RawDamage, 51.75f));
        if (Recipe.Product == TEXT("t3_runic_hammer"))
            TestTrue(TEXT("Poise +20%"), FMath::IsNearlyEqual(Combat->MakeAttackHit(0, 0, 1).PoiseDamage, 57.6f, KINDA_SMALL_NUMBER));
        if (Recipe.Product == TEXT("t3_plank_shield"))
        {
            FCombatHitSpec Hit;
            Hit.RawDamage = 50.f;
            Hit.GuardDamage = 40.f;
            Hit.bShieldContact = true;
            Combat->SetGuarding(true);
            const auto Result = Combat->ApplyCombatHit(Hit);
            TestTrue(TEXT("Shield reduces guard loss by 25% and applies chip"),
                Result.bBlocked && Result.GuardDamage == 30.f && Combat->GetGuardPoise() == 65.f
                && FMath::IsNearlyEqual(Combat->GetHP(), 98.f));
        }
        if (Recipe.Product == TEXT("t3_lord_plate"))
            TestEqual(TEXT("Plate adds 30 maximum HP"), Combat->GetMaxHP(), 130.f);
        Combat->SetPlayerEquipment({}, false);
        TestEqual(TEXT("Unequip restores HP cap"), Combat->GetMaxHP(), 100.f);
        TestEqual(TEXT("Unequip restores damage"), Combat->MakeAttackHit(40, 50, 1).RawDamage, 40.f);
        TestEqual(TEXT("Unequip restores poise damage"), Combat->MakeAttackHit(40, 50, 1).PoiseDamage, 50.f);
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerTrollLeashTest, "DarkerRun.M4.CaveTrollLeashRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerTrollLeashTest::RunTest(const FString& Parameters)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    auto* Floor = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Floor);
    Floor->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(6000., 1000., 50.));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->SetWorldLocation(FVector(0., 0., -50.));
    Box->RegisterComponent();

    const FVector Anchor(0., 0., ACaveTrollBossCharacter::CapsuleHalfHeight + 2.);
    auto* Troll = World->SpawnActor<ACaveTrollBossCharacter>(Anchor, FRotator::ZeroRotator);
    auto* Player = World->SpawnActor<ADarkSwordCharacter>(Anchor + FVector(3000., 0., 0.), FRotator::ZeroRotator);
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!TestNotNull(TEXT("Spawn Boss"), Troll) || !TestNotNull(TEXT("Spawn player"), Player)
        || !TestNotNull(TEXT("Spawn controller"), Controller)) return false;
    Controller->Possess(Player);
    // This transient world does not run the controller's actor initialization.
    World->AddController(Controller);
    if (!TestEqual(TEXT("Boss can resolve the test player"), UGameplayStatics::GetPlayerPawn(World, 0),
        static_cast<APawn*>(Player))) return false;
    Player->Combat->Initialize(100.f, 100.f);
    if (!TestTrue(TEXT("Initialize Boss with its real animations"), Troll->InitializeBoss())) return false;

    auto PlaceTrollBeyondLeash = [&]()
    {
        Troll->SetActorLocation(Anchor + FVector(2350., 0., 0.), false, nullptr, ETeleportType::ResetPhysics);
        Troll->GetCharacterMovement()->StopMovementImmediately();
        Troll->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    };
    auto TickTroll = [&]()
    {
        constexpr float Step = 1.f / 60.f;
        Troll->Tick(Step);
        auto* Movement = Troll->GetCharacterMovement();
        Movement->TickComponent(Step, LEVELTICK_All, &Movement->PrimaryComponentTick);
    };
    auto DistanceHome = [&]() { return FVector::Dist2D(Troll->GetActorLocation(), Anchor); };

    // Even with a visible player ahead, the Troll must walk inward before it can chase again.
    PlaceTrollBeyondLeash();
    for (int32 Frame = 0; Frame < 120; ++Frame) TickTroll();
    TestTrue(TEXT("Past 22m, the Troll walks inward and faces home"),
        DistanceHome() < 2200. && Troll->GetActorForwardVector().X < -.9);
    double Closest = DistanceHome();
    for (int32 Frame = 0; Frame < 240; ++Frame)
    {
        TickTroll();
        Closest = FMath::Min(Closest, DistanceHome());
    }
    TestTrue(TEXT("The Troll crosses 18m before turning and chasing the visible player again"),
        Closest <= 1800. && DistanceHome() > Closest + 40. && Troll->GetActorForwardVector().X > .9);

    // With no target in range it must continue past the 18m threshold and settle near the spawn.
    Player->SetActorLocation(Anchor + FVector(5000., 0., 0.));
    PlaceTrollBeyondLeash();
    for (int32 Frame = 0; Frame < 1320; ++Frame) TickTroll();
    TestTrue(TEXT("With no player in range the Troll stops within two meters of its spawn"),
        DistanceHome() <= 200. && Troll->GetVelocity().IsNearlyZero());

    Player->SetActorLocation(Troll->GetActorLocation() + FVector(240., 0., 0.));
    TickTroll();
    TestFalse(TEXT("A player who approaches the returned Troll triggers an attack"), Troll->CombatHint().IsEmpty());
    return true;
}
#endif

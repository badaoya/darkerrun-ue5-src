#include "Game/DarkerPlayerController.h"
#include "Core/DarkerSaveGame.h"
#include "CombatAttributeComponent.h"
#include "DungeonDuel.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Extraction/DarkerDoorActor.h"
#include "Extraction/DarkerRunInventoryComponent.h"
#include "Extraction/ExtractionZoneActor.h"
#include "Extraction/LootContainerActor.h"
#include "Game/DarkerAudio.h"
#include "Game/DarkerGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/InputComponent.h"
#include "Hideout/HideoutFortificationSlot.h"
#include "Hideout/HideoutManagerActor.h"
#include "Hideout/HideoutSubsystem.h"
#include "Items/DarkerCraftingCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UI/DarkerBattleHUDWidget.h"
#include "UI/DarkerBestiaryWidget.h"
#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerInventoryScreenWidget.h"
#include "UI/DarkerRunSummaryWidget.h"
#include "UI/DarkerStationPanelWidget.h"

ADarkerPlayerController::ADarkerPlayerController()
{
    RunInventory = CreateDefaultSubobject<UDarkerRunInventoryComponent>(TEXT("RunInventory"));
}

void ADarkerPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Instance = GetGameInstance<UDarkerGameInstance>(); Instance && GetWorld())
    {
        const EDarkerMap WorldMap = DarkerMaps::Identify(GetWorld()->GetPackage()->GetName());
        if (WorldMap != EDarkerMap::Unknown && Instance->GetCurrentMap() != WorldMap)
            Instance->EnterMap(WorldMap);
    }
    if (!IsLocalController() || !GetLocalPlayer())
        return;
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("DarkerM3QA")))
    {
        FParse::Value(FCommandLine::Get(), TEXT("M3Output="), M3Output);
        FParse::Value(FCommandLine::Get(), TEXT("M3Phase="), M3Phase);
        FApp::SetFixedDeltaTime(1. / 60.);
        FApp::SetUseFixedTimeStep(true);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("DarkerM4QA")))
    {
        FParse::Value(FCommandLine::Get(), TEXT("M4Output="), M4Output);
        FParse::Value(FCommandLine::Get(), TEXT("M4Phase="), M4Phase);
        FApp::SetFixedDeltaTime(1. / 60.);
        FApp::SetUseFixedTimeStep(true);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("DarkerM8QA")))
    {
        FParse::Value(FCommandLine::Get(), TEXT("M8Output="), M8Output);
        bM8Combat = FParse::Param(FCommandLine::Get(), TEXT("M8Combat"));
        FApp::SetFixedDeltaTime(1. / 60.);
        FApp::SetUseFixedTimeStep(true);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("DarkerM7QA")))
    {
        FParse::Value(FCommandLine::Get(), TEXT("M7Output="), M7Output);
        FParse::Value(FCommandLine::Get(), TEXT("M7Scenario="), M7Scenario);
        bM7Resume = FParse::Param(FCommandLine::Get(), TEXT("M7Resume"));
        FApp::SetFixedDeltaTime(1. / 60.);
        FApp::SetUseFixedTimeStep(true);
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("DarkerStage2QA")))
    {
        FParse::Value(FCommandLine::Get(), TEXT("Stage2Output="), Stage2Output);
        FApp::SetFixedDeltaTime(1. / 60.);
        FApp::SetUseFixedTimeStep(true);
    }
    FParse::Value(FCommandLine::Get(), TEXT("Stage2NetProbe="), Stage2NetRole);
#endif
    if (const auto* Instance = GetGameInstance<UDarkerGameInstance>(); Instance && Instance->IsExpedition())
        RunTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ADarkerPlayerController::UpdateRunAfterActors);
    BattleHUD = CreateWidget<UDarkerBattleHUDWidget>(this);
    BattleHUD->AddToViewport();
}

void ADarkerPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (ActiveLootContainer.IsValid())
    {
        if (HasAuthority())
            ActiveLootContainer->ServerReleaseLockIfOwner(this);
        else
            ServerRequestCloseLoot(ActiveLootContainer.Get());
        ActiveLootContainer.Reset();
    }
    if (RunTickHandle.IsValid())
        FWorldDelegates::OnWorldPostActorTick.Remove(RunTickHandle);
    Super::EndPlay(Reason);
}

void ADarkerPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ADarkerPlayerController::ToggleInventory);
    InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ADarkerPlayerController::ToggleBestiary);
    InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ADarkerPlayerController::UseShortcutBandage);
}

void ADarkerPlayerController::PlayerTick(float DeltaSeconds)
{
    RefreshCombatEquipment();
    Super::PlayerTick(DeltaSeconds);
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance || !IsLocalController())
        return;
    StatusSeconds = FMath::Max(0.f, StatusSeconds - DeltaSeconds);
    if (auto* PawnCharacter = Cast<ADarkSwordCharacter>(GetPawn()))
    {
        const auto& Inventory = Instance->GetInventory();
        if (!Instance->IsLegacyQA())
        {
            const auto* Main = Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand);
            const auto* Off = Inventory.Equipment.AtSlot(EDarkerEquipSlot::OffHand);
            if (!UsesModernCombat())
                PawnCharacter->SetEquippedHands(Main != nullptr, Off != nullptr && !Inventory.Equipment.IsOffHandLocked());
            const float Factor = Inventory.MovementMultiplier();
            auto* Movement = PawnCharacter->GetCharacterMovement();
            const auto* Defaults = PawnCharacter->GetClass()->GetDefaultObject<ADarkSwordCharacter>()->GetCharacterMovement();
            Movement->MaxWalkSpeed = Defaults->MaxWalkSpeed * Factor;
            Movement->MaxWalkSpeedCrouched = Defaults->MaxWalkSpeedCrouched * Factor;
            if (Instance->GetCurrentMap() == EDarkerMap::Hideout)
                UpdateRun(DeltaSeconds);
        }
        if (Instance->GetCurrentMap() == EDarkerMap::Hideout)
            PawnCharacter->SetEquipmentStowed(!IsThirdPersonView() && !IsSwinging() && !IsGuarding());
    }

    if (BattleHUD)
    {
        BattleHUD->SetVisibility(!Panel && ShouldShowHints() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        BattleHUD->Refresh(*this);
    }
#if !UE_BUILD_SHIPPING
    if (IsLocalController() && FParse::Param(FCommandLine::Get(), TEXT("DarkerM1QA")))
        TickM1QA(DeltaSeconds);
    if (FParse::Param(FCommandLine::Get(), TEXT("DarkerM2QA")))
        TickM2QA(DeltaSeconds);
    if (!M3Output.IsEmpty()) TickM3QA(DeltaSeconds);
    if (!M4Output.IsEmpty()) TickM4QA(DeltaSeconds);
    if (!M7Output.IsEmpty()) TickM7QA(DeltaSeconds);
    if (!M8Output.IsEmpty()) TickM8QA(DeltaSeconds);
    if (!Stage2Output.IsEmpty()) TickStage2QA(DeltaSeconds);
    if (!Stage2NetRole.IsEmpty()) TickStage2NetProbe(DeltaSeconds);
#endif
}

EHideoutStation ADarkerPlayerController::FindStation() const
{
    return GetWorld()->GetSubsystem<UHideoutSubsystem>()->FindStation(GetPawn());
}

ADarkerDoorActor* ADarkerPlayerController::FindNearbyDoor() const
{
    const APawn* LocalPawn = GetPawn();
    if (!LocalPawn || !GetWorld()) return nullptr;
    ADarkerDoorActor* Best = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();
    for (TActorIterator<ADarkerDoorActor> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || !It->CanInteract(*LocalPawn)) continue;
        const double DistSq = FVector::DistSquared2D(It->GetActorLocation(), LocalPawn->GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            Best = *It;
        }
    }
    return Best;
}

ALootContainerActor* ADarkerPlayerController::FindNearbyLoot() const
{
    const APawn* LocalPawn = GetPawn();
    if (!LocalPawn || !GetWorld()) return nullptr;
    if (const auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>())
        if (auto* AuthLoot = Mode->FindLoot(*LocalPawn))
            return AuthLoot;
    ALootContainerActor* Best = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();
    for (TActorIterator<ALootContainerActor> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || !It->CanInteract(*LocalPawn)) continue;
        const double DistSq = FVector::DistSquared2D(It->GetActorLocation(), LocalPawn->GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            Best = *It;
        }
    }
    return Best;
}

AHideoutFortificationSlot* ADarkerPlayerController::FindNearbyFortificationSlot() const
{
    const APawn* LocalPawn = GetPawn();
    if (!LocalPawn || !GetWorld()) return nullptr;
    AHideoutFortificationSlot* Best = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();
    for (TActorIterator<AHideoutFortificationSlot> It(GetWorld()); It; ++It)
    {
        if (!IsValid(*It) || !It->CanInteract(*LocalPawn)) continue;
        const double DistSq = FVector::DistSquared2D(It->GetActorLocation(), LocalPawn->GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            Best = *It;
        }
    }
    return Best;
}

void ADarkerPlayerController::ServerRequestToggleDoor_Implementation(ADarkerDoorActor* Door)
{
    if (!HasAuthority()) return;
    FString Reason;
    if (!IsValid(Door) || !Door->TryServerToggle(GetPawn(), Reason))
    {
        if (!Reason.IsEmpty()) ClientNotifyStatus(Reason);
    }
}

void ADarkerPlayerController::ServerRequestOpenLoot_Implementation(ALootContainerActor* Container)
{
    if (!HasAuthority()) return;
    FString Error;
    if (!IsValid(Container))
    {
        ClientNotifyStatus(TEXT("无效的宝箱目标。"));
        return;
    }
    if (ActiveLootContainer.IsValid() && ActiveLootContainer.Get() != Container)
        ActiveLootContainer->ServerEndLoot(this);
    if (!Container->TryServerBeginLoot(this, Error))
    {
        ClientNotifyStatus(Error);
        return;
    }
    ActiveLootContainer = Container;
    ClientNotifyLootOpened(Container);
}

void ADarkerPlayerController::ServerRequestCloseLoot_Implementation(ALootContainerActor* Container)
{
    if (!HasAuthority()) return;
    if (IsValid(Container))
        Container->ServerEndLoot(this);
    if (ActiveLootContainer.Get() == Container)
        ActiveLootContainer.Reset();
}

void ADarkerPlayerController::ServerRequestTakeLootItem_Implementation(ALootContainerActor* Container, FGuid ItemId)
{
    if (!HasAuthority() || !RunInventory) return;
    FString Error;
    if (!IsValid(Container))
    {
        ClientNotifyStatus(TEXT("无效的宝箱目标。"));
        return;
    }
    FDarkerGridEntry Taken;
    if (!Container->TryServerTakeItem(this, ItemId, RunInventory->GetMutableBackpack(), Taken, Error))
    {
        ClientNotifyStatus(Error);
        return;
    }
    UE_LOG(LogTemp, Display, TEXT("Stage2 server loot transfer OK controller=%s item=%s guid=%s"),
        *GetName(), *Taken.Item.ItemId.ToString(), *Taken.Item.InstanceId.ToString(EGuidFormats::Digits));
}

void ADarkerPlayerController::ClientNotifyLootOpened_Implementation(ALootContainerActor* Container)
{
    if (!IsLocalController() || !IsValid(Container)) return;
    ActiveLootContainer = Container;
    if (auto* Instance = GetGameInstance<UDarkerGameInstance>())
        Instance->SelectCorpse(Container->GetCorpseId());
    if (!Panel)
        OpenInventory(true, EDarkerContainer::Loot);
}

void ADarkerPlayerController::ClientNotifyStatus_Implementation(const FString& Message)
{
    if (IsLocalController() && !Message.IsEmpty())
        ShowStatus(Message);
}

FString ADarkerPlayerController::GetInteractionPrompt() const
{
    if (bChangingMap)
        return TEXT("正在前往目的地…");
    if (StatusSeconds > 0.f)
        return Status;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance)
        return {};
    if (!Instance->IsLegacyQA() && Instance->IsExpedition())
    {
        if (const auto* Door = FindNearbyDoor())
            return Door->GetPromptText();
        if (const auto* Loot = FindNearbyLoot())
            return Loot->GetPromptText(this);
        return {};
    }
    if (Instance->IsLegacyQA())
    {
        if (Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
            return TEXT("[E] 返回营地");
        switch (GetDuelResult())
        {
        case EDarkerReturn::Victory: return TEXT("[E] 击败守卫，返回营地");
        case EDarkerReturn::Defeat: return TEXT("[E] 已倒下，返回营地");
        default: break;
        }
    }

    switch (FindStation())
    {
    case EHideoutStation::Stash: return TEXT("[E] 开启永久仓箱");
    case EHideoutStation::Forge: return TEXT("[E] 查看三级打造台");
    case EHideoutStation::ExpeditionBoard: return TEXT("[E] 打开探险出击板");
    default: break;
    }
    if (const auto* Slot = FindNearbyFortificationSlot())
        return Slot->GetPromptText();
    return {};
}

void ADarkerPlayerController::UseDeparture()
{
    if (!IsLocalController() || !GetPawn() || bChangingMap || Panel)
        return;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (Instance->GetCurrentMap() == EDarkerMap::Hideout)
    {
        const EHideoutStation Station = FindStation();
        if (Station == EHideoutStation::ExpeditionBoard)
            OpenPanel(CreateWidget<UDarkerExpeditionBoardWidget>(this));
        else if (Station == EHideoutStation::Stash && !Instance->IsLegacyQA())
            OpenInventory(true, EDarkerContainer::Stash);
        else if (Station != EHideoutStation::None)
        {
            auto* Widget = CreateWidget<UDarkerStationPanelWidget>(this);
            Widget->SetStation(Station);
            OpenPanel(Widget);
        }
        else if (const auto* Slot = FindNearbyFortificationSlot())
        {
            ShowStatus(FString::Printf(TEXT("防线槽位 [%s] 已就绪（阶段 3 接入建造与材料消耗）"), *Slot->GetSlotId().ToString()));
        }
        return;
    }

    if (Instance->IsExpedition() && GetPlayerHealth() > 0)
    {
        if (auto* Door = FindNearbyDoor())
        {
            ServerRequestToggleDoor(Door);
            return;
        }
        if (auto* Loot = FindNearbyLoot())
        {
            if (GetNetMode() == NM_Standalone)
            {
                FString Error;
                if (!Loot->TryServerBeginLoot(this, Error))
                {
                    ShowStatus(Error);
                    return;
                }
                ActiveLootContainer = Loot;
                Instance->SelectCorpse(Loot->GetCorpseId());
                OpenInventory(true, EDarkerContainer::Loot);
            }
            else
            {
                ServerRequestOpenLoot(Loot);
            }
        }
        return;
    }

    const EDarkerReturn Result = GetDuelResult();
    if ((Instance->IsLegacyQA() && Result != EDarkerReturn::None) || Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
    {
        Instance->SetReturnResult(Result);
        Travel(EDarkerMap::Hideout);
    }
}

EDarkerReturn ADarkerPlayerController::GetDuelResult() const
{
    if (const auto* Battle = GetDuel())
    {
        if (Battle->GetPhase() == EDuelPhase::Won)
            return EDarkerReturn::Victory;
        if (Battle->GetPhase() == EDuelPhase::Lost)
            return EDarkerReturn::Defeat;
    }
    return EDarkerReturn::None;
}

void ADarkerPlayerController::OpenPanel(UUserWidget* Widget)
{
    if (!Widget || Panel)
        return;
    FlushPressedKeys();
    LowerShield();
    Panel = Widget;
    Panel->AddToViewport(10);
    bShowMouseCursor = true;
    SetIgnoreMoveInput(true);
    SetIgnoreLookInput(true);
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(Panel->TakeWidget());
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(InputMode);
}

void ADarkerPlayerController::ClosePanel()
{
    if (!Panel)
        return;
    if (ActiveLootContainer.IsValid())
    {
        if (HasAuthority())
            ActiveLootContainer->ServerEndLoot(this);
        else
            ServerRequestCloseLoot(ActiveLootContainer.Get());
        ActiveLootContainer.Reset();
    }
    Panel->RemoveFromParent();
    Panel = nullptr;
    GetGameInstance<UDarkerGameInstance>()->SelectCorpse(NAME_None);
    FlushPressedKeys();
    bShowMouseCursor = false;
    SetIgnoreMoveInput(false);
    SetIgnoreLookInput(false);
    SetInputMode(FInputModeGameOnly());
    RefreshCombatEquipment();
}

void ADarkerPlayerController::QuitPractice()
{
    if (Panel)
        ClosePanel();
    else
        Super::QuitPractice();
}

void ADarkerPlayerController::PreviewTier(int32 Tier)
{
    GetWorld()->GetSubsystem<UHideoutSubsystem>()->PreviewTier(Tier);
}

void ADarkerPlayerController::Depart(EDarkerMap Map)
{
    if (Panel && Panel->IsA<UDarkerExpeditionBoardWidget>() && DarkerMaps::IsOpen(Map)
        && GetGameInstance<UDarkerGameInstance>()->GetCurrentMap() == EDarkerMap::Hideout
        && !bChangingMap)
    {
        FString Error;
        auto* Instance = GetGameInstance<UDarkerGameInstance>();
        if (!Instance->IsLegacyQA() && !Instance->BeginRun(Map, Error))
        {
            ClosePanel();
            ShowStatus(Error);
            return;
        }
        ClosePanel();
        Travel(Map);
    }
}

void ADarkerPlayerController::OpenInventory(bool bExternal, EDarkerContainer External)
{
    auto* Widget = CreateWidget<UDarkerInventoryScreenWidget>(this);
    Widget->Configure(bExternal, External);
    OpenPanel(Widget);
}

void ADarkerPlayerController::ToggleInventory()
{
    if (!Panel && !bChangingMap && GetPawn() && GetPlayerHealth() > 0)
        OpenInventory(false, EDarkerContainer::Backpack);
}

void ADarkerPlayerController::ToggleBestiary()
{
    if (!Panel) OpenBestiary(EDarkerMap::DepthsBelow);
}

void ADarkerPlayerController::OpenBestiary(EDarkerMap Map)
{
    if (bChangingMap || GetGameInstance<UDarkerGameInstance>()->GetCurrentMap() != EDarkerMap::Hideout
        || (Panel && !Panel->IsA<UDarkerExpeditionBoardWidget>()))
        return;
    ClosePanel();
    auto* Widget = CreateWidget<UDarkerBestiaryWidget>(this);
    if (Map != EDarkerMap::Unknown && Map != EDarkerMap::DepthsBelow)
        Widget->SelectMap(Map);
    OpenPanel(Widget);
}

int32 ADarkerPlayerController::GetPlayerHealth() const
{
    if (const auto* Attributes = GetCombatAttributes()) return FMath::CeilToInt(Attributes->GetHP());
    const auto* Battle = GetDuel();
    return Battle ? Battle->GetPlayerHealth() : ADungeonDuel::MaxHealth;
}

bool ADarkerPlayerController::UsesModernCombat() const
{
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("DarkerM1QA")) || FParse::Param(FCommandLine::Get(), TEXT("DarkerM2QA")))
        return false;
#endif
    return true;
}

const UCombatAttributeComponent* ADarkerPlayerController::GetCombatAttributes() const
{
    const auto* CombatPawn = Cast<ADarkSwordCharacter>(GetPawn());
    return UsesModernCombat() && CombatPawn ? CombatPawn->Combat.Get() : nullptr;
}

void ADarkerPlayerController::RefreshCombatEquipment()
{
    const auto* Instance = GetGameInstance<UDarkerGameInstance>();
    auto* CombatPawn = Cast<ADarkSwordCharacter>(GetPawn());
    if (!IsLocalController() || !Instance || !CombatPawn || !UsesModernCombat() || Instance->IsLegacyQA())
        return;
    const auto& Inventory = Instance->GetInventory();
    const float CarriedWeight = Inventory.CarriedWeight();
    if (CombatLoadoutPawn == CombatPawn && EquipmentRevision == Inventory.Equipment.Version && LastCarriedWeight == CarriedWeight)
        return;

    const auto* Main = Inventory.Equipment.AtSlot(EDarkerEquipSlot::MainHand);
    const auto* Off = Inventory.Equipment.AtSlot(EDarkerEquipSlot::OffHand);
    FName InfusionAppearance;
    if (Main)
    {
        switch (Main->Item.Infusion)
        {
        case EDarkerInfusion::Heavy: InfusionAppearance = TEXT("Heavy"); break;
        case EDarkerInfusion::Keen: InfusionAppearance = TEXT("Keen"); break;
        case EDarkerInfusion::Blood: InfusionAppearance = TEXT("Blood"); break;
        case EDarkerInfusion::Frost: InfusionAppearance = TEXT("Frost"); break;
        default: break;
        }
    }
    ApplyLoadout(Main ? Main->Item.ItemId : NAME_None,
        Off && !Inventory.Equipment.IsOffHandLocked() ? Off->Item.ItemId : NAME_None, InfusionAppearance);
    CombatPawn->Combat->SetPlayerEquipment(DarkerCrafting::EquipmentBonuses(Inventory),
        Instance->GetCurrentMap() == EDarkerMap::Hideout);
    CombatLoadoutPawn = CombatPawn;
    EquipmentRevision = Inventory.Equipment.Version;
    LastCarriedWeight = CarriedWeight;
}

void ADarkerPlayerController::ShowStatus(const FString& Message)
{
    Status = Message;
    StatusSeconds = 4.f;
}

bool ADarkerPlayerController::UseBandage(EDarkerContainer From, FGuid Id, FString& Error)
{
    if (!GetDuel() && !GetCombatAttributes())
    {
        Error = TEXT("仅可在探险中受伤且存活时使用绷带。");
        return false;
    }
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (!Instance->UseBandage(From, Id, GetPlayerHealth(), Error))
        return false;
    if (auto* LegacyBattle = GetDuel()) LegacyBattle->RestoreLivingHealth(Instance->GetProgress().ActiveRun.Health);
    else CastChecked<ADarkSwordCharacter>(GetPawn())->Combat->RestoreLivingHealth(Instance->GetProgress().ActiveRun.Health);
    return true;
}

bool ADarkerPlayerController::UseConsumable(EDarkerContainer From, FGuid Id, FString& Error)
{
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    const auto* Entry = Instance->GetInventory().Get(From).Find(Id);
    const FName Item = Entry ? Entry->Item.ItemId : NAME_None;
    if (Item == TEXT("cons_bandage"))
        return UseBandage(From, Id, Error);
    if (!GetCombatAttributes())
    {
        Error = TEXT("当前无法使用这件补给。");
        return false;
    }
    auto* Combat = CastChecked<ADarkSwordCharacter>(GetPawn())->Combat.Get();
    if (Item.ToString().StartsWith(TEXT("cons_grease_")) && Combat->GetEquipment().SkillId.IsNone())
    {
        Error = TEXT("需要装备主手武器才能涂油。");
        return false;
    }
    if (!Instance->ConsumeSupply(From, Id, GetPlayerHealth(), Error))
        return false;
    if (Item == TEXT("cons_crimson_flask"))
        Combat->RestoreLivingHealth(Instance->GetProgress().ActiveRun.Health);
    else if (Item == TEXT("cons_blood_salve"))
        Combat->StartHealing(90.f, 15.f);
    else if (Item == TEXT("cons_bolus_bleed"))
        Combat->CureStatus(ECombatStatus::Bleed);
    else if (Item == TEXT("cons_bolus_frost"))
        Combat->CureStatus(ECombatStatus::Frostbite);
    else if (Item == TEXT("cons_bolus_rot"))
        Combat->CureStatus(ECombatStatus::ScarletRot);
    else if (Item == TEXT("cons_grease_blood"))
        Combat->CoatWeapon(ECombatStatus::Bleed, 35.f, false);
    else if (Item == TEXT("cons_grease_frost"))
        Combat->CoatWeapon(ECombatStatus::Frostbite, 35.f, false);
    else if (Item == TEXT("cons_grease_fire"))
        Combat->CoatWeapon(ECombatStatus::None, 0.f, true);
    return true;
}

const FDarkerGridEntry* ADarkerPlayerController::GetQuickHeal(EDarkerContainer& From) const
{
    const auto& Inventory = GetGameInstance<UDarkerGameInstance>()->GetInventory();
    for (const auto Container : {EDarkerContainer::Backpack, EDarkerContainer::Pouch})
        for (const auto& Entry : Inventory.Get(Container).Entries)
            if (Entry.Item.ItemId == TEXT("cons_bandage") || Entry.Item.ItemId == TEXT("cons_crimson_flask"))
            {
                From = Container;
                return &Entry;
            }
    return nullptr;
}

void ADarkerPlayerController::UseShortcutBandage()
{
    EDarkerContainer From = EDarkerContainer::Backpack;
    if (const auto* Entry = GetQuickHeal(From))
    {
        FString Error;
        ShowStatus(UseConsumable(From, Entry->Item.InstanceId, Error) ? TEXT("已使用治疗补给。") : Error);
        return;
    }
    ShowStatus(TEXT("随身没有治疗补给。"));
}

bool ADarkerPlayerController::UpgradeHideout(FString& Error)
{
    if (!GetGameInstance<UDarkerGameInstance>()->UpgradeHideout(Error))
        return false;
    GetWorld()->GetSubsystem<UHideoutSubsystem>()->RefreshRoom();
    return true;
}

bool ADarkerPlayerController::AcknowledgeSummary(FString& Error)
{
    if (!GetGameInstance<UDarkerGameInstance>()->AcknowledgeReceipt(Error))
        return false;
    ClosePanel();
    return true;
}

void ADarkerPlayerController::UpdateRunAfterActors(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    // The guard resolves damage during its actor tick. The extraction deadline observes it in the same frame.
    if (World == GetWorld() && TickType == LEVELTICK_All && GetPawn())
        UpdateRun(DeltaSeconds);
}

void ADarkerPlayerController::UpdateRun(float DeltaSeconds)
{
    if (bChangingMap)
        return;
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    const auto& Progress = Instance->GetProgress();
    if (Instance->GetCurrentMap() == EDarkerMap::Hideout)
    {
        if (Progress.ActiveRun.IsActive())
            Travel(Progress.ActiveRun.Map);
        else if (Progress.LastReceipt.bPending && !Panel)
            OpenPanel(CreateWidget<UDarkerRunSummaryWidget>(this));
        return;
    }
    if (!Instance->IsExpedition())
        return;

    const FGuid RunId = Progress.ActiveRun.RunId;
    auto* Mode = GetWorld()->GetAuthGameMode<ADarkerGameMode>();
    if (Mode)
    {
        Mode->PrepareExpedition(*GetPawn());
        if (UsesModernCombat()) Mode->PrepareMonsters(*GetPawn());
    }
    if (!bInitializedDuelHealth)
    {
        if (auto* LegacyBattle = GetDuel())
        {
            LegacyBattle->RestoreLivingHealth(Progress.ActiveRun.Health);
            bInitializedDuelHealth = true;
        }
        else if (UsesModernCombat())
        {
            CastChecked<ADarkSwordCharacter>(GetPawn())->Combat->RestoreLivingHealth(Progress.ActiveRun.Health);
            bInitializedDuelHealth = true;
        }
    }

    RetryDelay = FMath::Max(0.f, RetryDelay - DeltaSeconds);
    const int32 Health = GetPlayerHealth();
    if (Health <= 0)
        ClosePanel();
    const auto* Exit = Mode ? Mode->GetExit() : nullptr;
    const bool bInside = Health > 0 && Exit && Exit->Contains(*GetPawn());
    ExtractionElapsed = bInside ? FMath::Min(ExtractionElapsed + DeltaSeconds, AExtractionZoneActor::HoldSeconds) : 0.f;
    const EDarkerReturn Result = Health <= 0 ? EDarkerReturn::Defeat
        : (ExtractionElapsed >= AExtractionZoneActor::HoldSeconds ? EDarkerReturn::Victory : EDarkerReturn::None);
    if (RetryDelay > 0.f)
        return;
    FString Error;
    if (Result != EDarkerReturn::None)
    {
        if (Instance->SettleRun(RunId, Result, Error))
        {
            if (Result == EDarkerReturn::Victory)
                DarkerAudio::Play(this, TEXT("Extraction_Success"), true);
            ClosePanel();
            Travel(EDarkerMap::Hideout);
            return;
        }
    }
    else if (Health == Progress.ActiveRun.Health || Instance->RecordHealth(Health, Error))
        return;
    RetryDelay = 1.f;
    ShowStatus(Error);
}

void ADarkerPlayerController::Travel(EDarkerMap Map)
{
    bChangingMap = true;
    UE_LOG(LogTemp, Display, TEXT("M1 travel %s"), *DarkerMaps::Package(Map).ToString());
    UGameplayStatics::OpenLevel(this, DarkerMaps::Package(Map), true, TEXT("game=/Script/DarkerRun.DarkerGameMode"));
}

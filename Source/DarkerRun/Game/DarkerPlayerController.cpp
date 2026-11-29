#include "Game/DarkerPlayerController.h"
#include "DungeonDuel.h"
#include "Hideout/HideoutManagerActor.h"
#include "Hideout/HideoutSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UI/DarkerBattleHUDWidget.h"
#include "UI/DarkerExpeditionBoardWidget.h"
#include "UI/DarkerStationPanelWidget.h"

void ADarkerPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController())
        return;
    BattleHUD = CreateWidget<UDarkerBattleHUDWidget>(this);
    BattleHUD->AddToViewport();
}

void ADarkerPlayerController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (auto* Instance = GetGameInstance<UDarkerGameInstance>(); Instance && Instance->GetCurrentMap() == EDarkerMap::Hideout)
        if (auto* PawnCharacter = Cast<ADarkSwordCharacter>(GetPawn()))
            PawnCharacter->SetEquipmentStowed(!IsThirdPersonView() && !IsSwinging() && !IsGuarding());

    // M1 shows exertion while preserving the existing sword and guard rules.
    const float Rate = IsSwinging() ? -.42f : IsGuarding() ? -.24f : .45f;
    Stamina = FMath::Clamp(Stamina + DeltaSeconds * Rate, 0.f, 1.f);
    if (BattleHUD)
    {
        BattleHUD->SetVisibility(!Panel && ShouldShowHints() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        BattleHUD->Refresh(*this);
    }
#if !UE_BUILD_SHIPPING
    if (IsLocalController() && FParse::Param(FCommandLine::Get(), TEXT("DarkerM1QA")))
        TickM1QA(DeltaSeconds);
#endif
}

EHideoutStation ADarkerPlayerController::FindStation() const
{
    return GetWorld()->GetSubsystem<UHideoutSubsystem>()->FindStation(GetPawn());
}

FString ADarkerPlayerController::GetInteractionPrompt() const
{
    if (bChangingMap)
        return TEXT("正在前往目的地…");
    auto* Instance = GetGameInstance<UDarkerGameInstance>();
    if (Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
        return TEXT("[E] 返回营地");
    switch (GetDuelResult())
    {
    case EDarkerReturn::Victory: return TEXT("[E] 击败守卫，返回营地");
    case EDarkerReturn::Defeat: return TEXT("[E] 已倒下，返回营地");
    default: break;
    }

    switch (FindStation())
    {
    case EHideoutStation::Stash: return TEXT("[E] 开启永久仓箱");
    case EHideoutStation::Forge: return TEXT("[E] 查看三级打造台");
    case EHideoutStation::ExpeditionBoard: return TEXT("[E] 打开探险出击板");
    default: return {};
    }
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
        else if (Station != EHideoutStation::None)
        {
            auto* Widget = CreateWidget<UDarkerStationPanelWidget>(this);
            Widget->SetStation(Station);
            OpenPanel(Widget);
        }
        return;
    }

    const EDarkerReturn Result = GetDuelResult();
    if (Result != EDarkerReturn::None || Instance->GetCurrentMap() == EDarkerMap::ChurchVillage)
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
    Panel->RemoveFromParent();
    Panel = nullptr;
    FlushPressedKeys();
    bShowMouseCursor = false;
    SetIgnoreMoveInput(false);
    SetIgnoreLookInput(false);
    SetInputMode(FInputModeGameOnly());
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
        ClosePanel();
        Travel(Map);
    }
}

void ADarkerPlayerController::Travel(EDarkerMap Map)
{
    bChangingMap = true;
    UE_LOG(LogTemp, Display, TEXT("M1 travel %s"), *DarkerMaps::Package(Map).ToString());
    UGameplayStatics::OpenLevel(this, DarkerMaps::Package(Map), true, TEXT("game=/Script/DarkerRun.DarkerGameMode"));
}

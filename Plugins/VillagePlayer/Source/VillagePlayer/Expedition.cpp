#include "VillagePlayer.h"
#include "DungeonDuel.h"
#include "TavernRoom.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
const FName TavernMap(TEXT("/Game/Medieval/Scene/FC_Map_Medieval"));
const FName DungeonMap(TEXT("/Game/DepthsBelow/Maps/Map_Main"));
const TCHAR* ModeOption=TEXT("game=/Script/VillagePlayer.VillageGameMode");

bool AtCounter(const AActor* Player)
{
    return Player && FVector::DistSquared(Player->GetActorLocation(),FTavernRoom::DepartureLocation())<=FMath::Square(250.);
}
}

void AVillageGameMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage)
{
    Super::InitGame(MapName,Options,ErrorMessage);
    bDungeon=MapName.EndsWith(TEXT("Map_Main"));
    ReturnResult=UGameplayStatics::ParseOption(Options,TEXT("Result"));
    // The village was lit with Lumen. The dungeon ships with baked lighting.
    for (const auto& Setting : {TPair<const TCHAR*,int32>(TEXT("r.DynamicGlobalIlluminationMethod"),bDungeon?0:1),
                                 TPair<const TCHAR*,int32>(TEXT("r.ReflectionMethod"),bDungeon?2:1)})
        if (auto* Var=IConsoleManager::Get().FindConsoleVariable(Setting.Key)) Var->Set(Setting.Value,ECVF_SetByCode);
    UE_LOG(LogTemp,Display,TEXT("Expedition: %s map=%s result=%s"),bDungeon?TEXT("dungeon"):TEXT("tavern"),*MapName,*ReturnResult);
}

AActor* AVillageGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    if (bDungeon || !UsesLegacyTavern()) return Super::ChoosePlayerStart_Implementation(Player);
    if (!IsValid(TavernStart))
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        TavernStart=GetWorld()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(),FTavernRoom::StartTransform(),Params);
    }
    return TavernStart;
}

void AVillageGameMode::StartPlay()
{
    if (!bDungeon && UsesLegacyTavern()) FTavernRoom::Furnish(GetWorld());
    Super::StartPlay();
}

const ADungeonDuel* AVillagePlayerController::GetDuel() const
{
    return Duel.Get();
}

ADungeonDuel* AVillagePlayerController::GetDuel() { return Duel.Get(); }

void AVillagePlayerController::RaiseShield()
{
    bGuardHeld = true;
    if (!HasAuthority()) ServerSetGuard(true);
}

void AVillagePlayerController::LowerShield()
{
    bGuardHeld = false;
    if (!HasAuthority()) ServerSetGuard(false);
}

void AVillagePlayerController::ServerSetGuard_Implementation(bool bHeld)
{
    if (!HasAuthority()) return;
    if (!Fighter && GetPawn()) EnsureFighterBound(GetPawn());
    bGuardHeld = bHeld;
    if (Fighter && Animation && UsesModernCombat())
        UpdateWeaponGuard();
}

void AVillagePlayerController::UpdateExpedition()
{
    if (UsesModernCombat())
    {
        UpdateWeaponGuard();
        return;
    }
    auto* Mode=GetWorld()->GetAuthGameMode<AVillageGameMode>();
    if (!Mode) return;
    if (Mode->bDungeon && !Duel && GetWorld()->HasBegunPlay() && AuditMode != TEXT("m3-axe-sample"))
    {
        Duel=GetWorld()->SpawnActor<ADungeonDuel>();
        if (Duel) Duel->Initialize(Fighter);
    }
    bGuardActive=bGuardHeld && Fighter->HasOffHand() && !ActiveAction && !Fighter->GetCharacterMovement()->IsFalling();
    if (Duel)
    {
        Duel->SetGuard(bGuardActive);
        bGuardActive=Duel->IsGuarding();
    }
}

void AVillagePlayerController::StrikeImpact()
{
    if (SwingSounds.IsValidIndex(ComboStep-1) && SwingSounds[ComboStep-1])
        UGameplayStatics::PlaySound2D(this,SwingSounds[ComboStep-1],.75f);
    if (Duel && Fighter->HasMainHand()) Duel->PlayerStrike();
}

void AVillagePlayerController::UseDeparture()
{
    auto* Mode=GetWorld()->GetAuthGameMode<AVillageGameMode>();
    if (!Mode || !Fighter || bTravelRequested) return;
    if (!Mode->bDungeon)
    {
        if (!AtCounter(Fighter)) return;
        bTravelRequested=true;
        UE_LOG(LogTemp,Display,TEXT("Expedition: depart"));
        UGameplayStatics::OpenLevel(this,DungeonMap,true,ModeOption);
        return;
    }
    if (!Duel || (Duel->GetPhase()!=EDuelPhase::Won && Duel->GetPhase()!=EDuelPhase::Lost)) return;
    bTravelRequested=true;
    const FString Result=Duel->GetPhase()==EDuelPhase::Won?TEXT("Victory"):TEXT("Defeat");
    UE_LOG(LogTemp,Display,TEXT("Expedition: return %s"),*Result);
    UGameplayStatics::OpenLevel(this,TavernMap,true,FString(ModeOption)+TEXT("?Result=")+Result);
}

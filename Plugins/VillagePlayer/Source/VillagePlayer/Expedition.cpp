#include "VillagePlayer.h"
#include "DungeonDuel.h"
#include "TavernRoom.h"
#include "Engine/Canvas.h"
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
    if (bDungeon) return Super::ChoosePlayerStart_Implementation(Player);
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
    if (!bDungeon) FTavernRoom::Furnish(GetWorld());
    Super::StartPlay();
}

void AVillagePlayerController::RaiseShield(){bGuardHeld=true;}
void AVillagePlayerController::LowerShield(){bGuardHeld=false;}

void AVillagePlayerController::UpdateExpedition()
{
    auto* Mode=GetWorld()->GetAuthGameMode<AVillageGameMode>();
    if (!Mode) return;
    if (Mode->bDungeon && !Duel && GetWorld()->HasBegunPlay())
    {
        Duel=GetWorld()->SpawnActor<ADungeonDuel>();
        if (Duel) Duel->Initialize(Fighter);
    }
    bGuardActive=bGuardHeld && !ActiveAction && !Fighter->GetCharacterMovement()->IsFalling();
    if (Duel)
    {
        Duel->SetGuard(bGuardActive);
        bGuardActive=Duel->bGuarding;
    }
}

void AVillagePlayerController::StrikeImpact()
{
    if (SwingSounds.IsValidIndex(ComboStep-1) && SwingSounds[ComboStep-1])
        UGameplayStatics::PlaySound2D(this,SwingSounds[ComboStep-1],.75f);
    if (Duel) Duel->PlayerStrike();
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
    if (!Duel || (Duel->Phase!=EDuelPhase::Won && Duel->Phase!=EDuelPhase::Lost)) return;
    bTravelRequested=true;
    const FString Result=Duel->Phase==EDuelPhase::Won?TEXT("Victory"):TEXT("Defeat");
    UE_LOG(LogTemp,Display,TEXT("Expedition: return %s"),*Result);
    UGameplayStatics::OpenLevel(this,TavernMap,true,FString(ModeOption)+TEXT("?Result=")+Result);
}

void ASwordPracticeHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* PC=Cast<AVillagePlayerController>(GetOwningPlayerController());
    auto* Mode=GetWorld()->GetAuthGameMode<AVillageGameMode>();
    if (!PC || !Mode || !Canvas || !PC->bHints) return;
    const float S=FMath::Clamp(Canvas->SizeY/760.f,.85f,1.55f);
    const float X=22*S,Y=22*S;
    const FLinearColor Panel(.012f,.015f,.018f,.85f),Gold(.97f,.76f,.43f),White(.95f,.94f,.89f);
    DrawRect(Panel,X,Y,365*S,82*S);
    DrawRect(Gold,X,Y,3*S,82*S);
    const auto* D=PC->Duel.Get();
    FString Title,Detail;
    if (!Mode->bDungeon)
    {
        Title=TEXT("山地村庄 · 酒馆");
        Detail=Mode->ReturnResult==TEXT("Victory")?TEXT("凯旋归来  ·  可再次出发"):
            Mode->ReturnResult==TEXT("Defeat")?TEXT("已回到酒馆休整  ·  可再次挑战"):TEXT("整备完毕后，在烛光柜台出发");
    }
    else
    {
        Title=TEXT("地牢 · 石廊守卫");
        if (D)
        {
            Detail=FString::Printf(TEXT("你的生命  %d / 100     守卫  %d / 100"),D->PlayerHP,D->EnemyHP);
            const FLinearColor Health(.68f,.25f,.18f);
            DrawRect(Health,X+13*S,Y+69*S,136*S*D->PlayerHP/100.f,3*S);
            DrawRect(Gold,X+166*S,Y+69*S,136*S*D->EnemyHP/100.f,3*S);
        }
    }
    DrawText(Title,Gold,X+13*S,Y+8*S,nullptr,1.35f*S);
    DrawText(Detail,White,X+13*S,Y+43*S,nullptr,.97f*S);

    // Put a brief confirmation near the opponent, independent of the bottom hint.
    if (D && D->LastEvent==EDuelEvent::Blocked && D->EventTimeRemaining>.10f)
    {
        const float Fade=FMath::Min(1.f,(D->EventTimeRemaining-.10f)/.26f);
        const float CX=Canvas->SizeX*.5f, CY=Canvas->SizeY*.42f;
        const FString Label=TEXT("格挡");
        float W,H;
        GetTextSize(Label,W,H,nullptr,1.28f*S);
        DrawRect(FLinearColor(.045f,.032f,.018f,.80f*Fade),CX-W*.5f-10*S,CY-3*S,W+20*S,H+6*S);
        DrawText(Label,FLinearColor(1.f,.83f,.49f,Fade),CX-W*.5f,CY,nullptr,1.28f*S);
    }
    FString Hint;
    if (PC->bTravelRequested) Hint=TEXT("正在前往目的地…");
    else if (!Mode->bDungeon)
        Hint=AtCounter(PC->Fighter)?TEXT("E  ·  从酒馆前往地牢"):TEXT("到酒馆的烛光柜台出发");
    else if (D)
    {
        if (D->Phase==EDuelPhase::Won) Hint=TEXT("守卫已被击败     E  ·  返回酒馆");
        else if (D->Phase==EDuelPhase::Lost) Hint=TEXT("你已倒下     E  ·  返回酒馆休整");
        else if (D->EventTimeRemaining>0.f && D->LastEvent==EDuelEvent::Blocked) Hint=TEXT("松开右键可反击");
        else if (D->EventTimeRemaining>0.f && D->LastEvent==EDuelEvent::EnemyHit) Hint=TEXT("击中守卫");
        else if (D->EventTimeRemaining>0.f && D->LastEvent==EDuelEvent::PlayerHit) Hint=TEXT("受到攻击");
        else if (D->Phase==EDuelPhase::Windup) Hint=TEXT("守卫正在挥剑");
        else if (D->bGuarding) Hint=TEXT("举盾防御");
        else Hint=TEXT("击败石廊守卫");
    }
    float Width,Height;
    GetTextSize(Hint,Width,Height,nullptr,1.15f*S);
    const float Left=(Canvas->SizeX-Width)*.5f,Top=Canvas->SizeY-100*S;
    DrawRect(Panel,Left-14*S,Top-5*S,Width+28*S,Height+12*S);
    DrawText(Hint,White,Left,Top,nullptr,1.15f*S);
    DrawText(TEXT("WASD 移动   左键 挥剑   右键 举盾   V 视角   Esc 退出"),White,18*S,Canvas->SizeY-30*S,nullptr,.93f*S);
}

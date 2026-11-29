#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "VillagePlayer.generated.h"

class UAnimSequence;
class UAnimMontage;
class UCameraComponent;
class USpringArmComponent;
class USwordAnimation;
class UStaticMeshComponent;
class ADungeonDuel;
class APlayerStart;
class USoundBase;

UCLASS()
class ADarkSwordCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ADarkSwordCharacter();
    static constexpr double SwordGripHeight=19.25; // Grip center above the source mesh pivot, in cm.
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
    void SetView(bool ThirdPerson);
    void UpdateGuardView(bool Guarding, float Pitch, float Delta);
private:
    UPROPERTY() TObjectPtr<USceneComponent> ShieldGrip;
    FTransform GripBlendStart=FTransform::Identity;
    float GripBlend=1.f, GuardViewWeight=0.f;
    bool bPalmMounted=false;
};

UCLASS()
class AVillagePlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float DeltaSeconds) override;
private:
    friend class ASwordPracticeHUD;
    UPROPERTY() TObjectPtr<ADarkSwordCharacter> Fighter;
    UPROPERTY() TObjectPtr<USwordAnimation> Animation;
    UPROPERTY() TMap<FName,UAnimSequence*> Clips;
    UPROPERTY() TObjectPtr<UAnimMontage> ActiveAction;
    FName ActiveGround, Strike;
    int32 ComboStep=0;
    bool bQueuedSwing=false, bThirdPerson=false, bHints=true;
    enum class EJumpPhase { Ground, Start, Air, Land };
    EJumpPhase JumpPhase=EJumpPhase::Ground;
    float PhaseTime=0.f;
    UPROPERTY() TObjectPtr<ADungeonDuel> Duel;
    UPROPERTY() TObjectPtr<UAnimSequence> GuardIdle;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> SwingSounds;
    bool bGuardHeld=false, bGuardActive=false, bImpactPending=false, bTravelRequested=false;
    void UpdateExpedition();
    void UseDeparture();
    void RaiseShield();
    void LowerShield();
    void StrikeImpact();
    void UpdateMotion(float Delta);
    FName GroundClip(FName& Next,float& Fraction) const;
    void PlayStrike(int32 Step);
    void Swing();
    void ToggleCrouch();
    void StartJump();
    void EndJump();
    void SwitchView();
    void LookHorizontal(float Axis);
    void LookVertical(float Axis);
    void ToggleHints();
    void QuitPractice();
    FString ReelDir, AuditMode;
    int32 ReelFrame=0;
    void TickSwingAudit();
};

UCLASS()
class AVillageGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AVillageGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual void StartPlay() override;
    bool bDungeon=false;
    FString ReturnResult;
private:
    UPROPERTY() TObjectPtr<APlayerStart> TavernStart;
};

UCLASS()
class ASwordPracticeHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

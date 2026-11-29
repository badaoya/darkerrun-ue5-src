#include "VillagePlayer.h"
#include "DungeonDuel.h"
#include "Sound/SoundBase.h"
#include "SwordViewPose.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Modules/ModuleManager.h"
#include "UObject/ConstructorHelpers.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, VillagePlayer)

ADarkSwordCharacter::ADarkSwordCharacter()
{
    // BP_PlayerCharacter, build 10817.
    GetCapsuleComponent()->InitCapsuleSize(40.f,93.f);
    auto* Body=GetMesh();
    Body->SetRelativeLocationAndRotation(FVector(0,0,-97),FRotator(0,-90,0));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Villager(TEXT("/Game/SwordMotion/Villager02/Villager02.Villager02"));
    Body->SetSkeletalMeshAsset(Villager.Object);
    Body->SetAnimInstanceClass(USwordAnimation::StaticClass());
    Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->bEnableUpdateRateOptimizations=false;
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetForcedLOD(1);

    // The animation socket is scaled by the imported skeleton. Mount the prop in centimeters.
    auto* Grip=CreateDefaultSubobject<USceneComponent>(TEXT("SwordGrip"));
    Grip->SetupAttachment(Body,TEXT("weapon_r"));
    Grip->SetAbsolute(false,false,true);
    Blade=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmingSword"));
    Blade->SetupAttachment(Grip);
    // The pack places its pivot at the pommel and models the blade width along Y.
    constexpr double SwordScale=.78;
    Blade->SetRelativeLocationAndRotation(FVector(0,0,-SwordGripHeight*SwordScale),FRotator(0,90,0));
    Blade->SetRelativeScale3D(FVector(SwordScale));
    Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sword(TEXT("/Game/FantasyWeapons/Meshes/SM_Sword.SM_Sword"));
    Blade->SetStaticMesh(Sword.Object);

    ShieldGrip=CreateDefaultSubobject<USceneComponent>(TEXT("ShieldGrip"));
    ShieldGrip->SetupAttachment(Body,TEXT("weapon_l"));
    ShieldGrip->SetAbsolute(false,false,true);
    Shield=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OffhandShield"));
    Shield->SetupAttachment(ShieldGrip);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ShieldMesh(TEXT("/Game/FantasyWeapons/Meshes/SM_Shield.SM_Shield"));
    Shield->SetStaticMesh(ShieldMesh.Object);
    Shield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shield->SetGenerateOverlapEvents(false);
    // The shield origin is at its tip. Put the center of the narrow rear handle in the palm.
    const FVector HandleCenter(-15.5,-9.4,66.5);
    const FRotator ShieldRotation(0,-35,0);
    Shield->SetRelativeScale3D(FVector(SwordScale));
    Shield->SetRelativeLocationAndRotation(ShieldRotation.RotateVector(-HandleCenter*SwordScale),ShieldRotation);

    Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("ThirdPersonBoom"));
    Boom->SetupAttachment(GetRootComponent());
    Boom->SetRelativeLocation(FVector(0,0,43));
    Boom->bUsePawnControlRotation=true;
    Boom->TargetArmLength=270.f;
    Boom->SocketOffset=FVector(0,32,10);
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("PlayerCamera"));
    View->SetupAttachment(Body,TEXT("camera"));
    View->SetAbsolute(false,false,true);
    View->SetRelativeRotation(FRotator(0,90,0));
    View->SetFieldOfView(106.f);
    View->PostProcessSettings.bOverride_MotionBlurAmount=true;
    View->PostProcessSettings.MotionBlurAmount=0.f;
    bUseControllerRotationYaw=true;
    auto* Move=GetCharacterMovement();
    Move->bOrientRotationToMovement=false;
    Move->GetNavAgentPropertiesRef().bCanCrouch=true;
    Move->SetCrouchedHalfHeight(60.f);
    Move->MaxWalkSpeed=200.f;
    Move->MaxWalkSpeedCrouched=110.f;
    Move->JumpZVelocity=470.f;
}

void ADarkSwordCharacter::SetView(bool ThirdPerson)
{
    auto* Body=GetMesh();
    ShieldGrip->AttachToComponent(Body,FAttachmentTransformRules::SnapToTargetNotIncludingScale,TEXT("weapon_l"));
    ShieldGrip->SetRelativeTransform(FTransform::Identity);
    bPalmMounted=false;
    GripBlend=1.f;
    GuardViewWeight=0.f;
    View->AttachToComponent(ThirdPerson ? static_cast<USceneComponent*>(Boom.Get()) : Body,
        FAttachmentTransformRules::SnapToTargetNotIncludingScale,ThirdPerson ? USpringArmComponent::SocketName : FName(TEXT("camera")));
    View->SetRelativeRotation(ThirdPerson ? FRotator::ZeroRotator : FRotator(0,90,0));
    if (auto* Skin=Body->GetSkeletalMeshAsset())
        for (int32 I=0; I<Skin->GetMaterials().Num(); ++I)
        {
            const FString Slot=Skin->GetMaterials()[I].MaterialSlotName.ToString();
            const bool HeadPart=Slot.StartsWith(TEXT("SK_Head_")) || Slot.StartsWith(TEXT("SK_Hair_")) || Slot.StartsWith(TEXT("SK_Hat_"));
            const bool Visible=ThirdPerson || !HeadPart;
            for (int32 LOD=0; LOD<Skin->GetLODNum(); ++LOD) Body->ShowMaterialSection(I,I,Visible,LOD);
        }
}

void ADarkSwordCharacter::SetEquipmentStowed(bool bStowed)
{
    if (bEquipmentStowed == bStowed)
        return;
    bEquipmentStowed = bStowed;
    GetMesh()->SetVisibility(!bStowed);
    Blade->SetVisibility(!bStowed && bHasMainHand);
    Shield->SetVisibility(!bStowed && bHasOffHand);
}

void ADarkSwordCharacter::SetEquippedHands(bool bMainHand, bool bOffHand)
{
    if (bMainHand == bHasMainHand && bOffHand == bHasOffHand)
        return;
    bHasMainHand = bMainHand;
    bHasOffHand = bOffHand;
    Blade->SetVisibility(!bEquipmentStowed && bHasMainHand);
    Shield->SetVisibility(!bEquipmentStowed && bHasOffHand);
}

void ADarkSwordCharacter::UpdateGuardView(bool Guarding, float Pitch, float Delta)
{
    if (!Guarding && !bPalmMounted && GuardViewWeight==0.f && GripBlend==1.f) return;
    auto* Body=GetMesh();
    constexpr float BlendDuration=.18f; // Match the upper body's guard animation blend.
    GuardViewWeight=FMath::FInterpConstantTo(GuardViewWeight,Guarding?1.f:0.f,Delta,1.f/BlendDuration);

    // In the guard clip the eye socket sits behind the collar. The socket faces
    // sideways relative to the camera and inherits the imported skeleton scale.
    const FVector SocketScale=Body->GetSocketTransform(TEXT("camera")).GetScale3D();
    const float Height=18.f-.26f*FMath::Max(0.f,Pitch);
    const FVector EyeOffset=FVector(-14,14,Height)/SocketScale;
    View->SetRelativeLocation(EyeOffset*FMath::SmoothStep(0.f,1.f,GuardViewWeight));

    if (Guarding!=bPalmMounted)
    {
        bPalmMounted=Guarding;
        ShieldGrip->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,
            Guarding?TEXT("hand_l"):TEXT("weapon_l"));
        GripBlendStart=ShieldGrip->GetRelativeTransform();
        GripBlend=0.f;
    }
    if (GripBlend<1.f)
    {
        // The prop's handle center is already at the grip origin. Put it between
        // the curled fingers measured on Villager02, following the wrist during aim.
        FTransform Target=FTransform::Identity;
        if (Guarding)
        {
            const FVector HandScale=Body->GetSocketTransform(TEXT("hand_l")).GetScale3D();
            Target=FTransform(FRotator(1.2,-178.4,157),FVector(8.27,-1.34,-1.90)/HandScale);
        }
        GripBlend=FMath::Min(1.f,GripBlend+Delta/BlendDuration);
        FTransform Current;
        Current.Blend(GripBlendStart,Target,FMath::SmoothStep(0.f,1.f,GripBlend));
        ShieldGrip->SetRelativeTransform(Current);
    }
}

AVillageGameMode::AVillageGameMode()
{
    DefaultPawnClass=ADarkSwordCharacter::StaticClass();
    HUDClass=AHUD::StaticClass();
    PlayerControllerClass=AVillagePlayerController::StaticClass();
}

void AVillagePlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    Fighter=Cast<ADarkSwordCharacter>(InPawn);
    if (!Fighter) return;
    auto* Body=Fighter->GetMesh();
    if (!ensure(Body->GetSkeletalMeshAsset())) return;
    Animation=CastChecked<USwordAnimation>(Body->GetAnimInstance());
    Body->AddTickPrerequisiteActor(this);
    Body->AddTickPrerequisiteComponent(Fighter->GetCharacterMovement());
    const auto* Skeleton=Body->GetSkeletalMeshAsset()->GetSkeleton();
    auto LoadClip=[&](const FString& Name)
    {
        const FString Path=FString::Printf(TEXT("/Game/SwordMotion/Original/%s.%s"),*Name,*Name);
        UAnimSequence* Clip=LoadObject<UAnimSequence>(nullptr,*Path);
        checkf(Clip && Clip->GetSkeleton()==Skeleton,TEXT("Dark motion asset or skeleton mismatch: %s"),*Path);
        Clips.Add(FName(*Name),Clip);
        return Clip;
    };
    for (const TCHAR* Name : {TEXT("Idle"),TEXT("ArmedMove"),TEXT("CrouchIdle"),TEXT("JumpStart"),TEXT("JumpLoop"),TEXT("JumpLand"),
        TEXT("Attack_01"),TEXT("Attack_02"),TEXT("Attack_03"),TEXT("Walk_F"),TEXT("Walk_B"),TEXT("Walk_L"),TEXT("Walk_R"),
        TEXT("Crouch_F"),TEXT("Crouch_B"),TEXT("Crouch_L"),TEXT("Crouch_R"),TEXT("Crouch_FL"),TEXT("Crouch_FR"),TEXT("Crouch_BL"),TEXT("Crouch_BR")})
        LoadClip(Name);
    Animation->Aim=LoadObject<UDarkAimSamples>(nullptr,TEXT("/Game/SwordMotion/NativeAim.NativeAim"));
    check(Animation->Aim && Animation->Aim->Samples.Num()==10*Animation->Aim->BoneNames.Num());
    GuardIdle=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/SwordMotion/Original/GuardIdle.GuardIdle"));
    for (int32 I=1; I<=3; ++I)
    {
        FString Name=FString::Printf(TEXT("/Game/DuelAudio/one_swing%d.one_swing%d"),I,I);
        SwingSounds.Add(LoadObject<USoundBase>(nullptr,*Name));
    }
    bThirdPerson=false;
    Fighter->SetView(false);
    bShowMouseCursor=false;
    SetInputMode(FInputModeGameOnly());
    ActiveAction=nullptr; ComboStep=0; Strike=NAME_None; bQueuedSwing=false;
    ActiveGround=NAME_None; JumpPhase=EJumpPhase::Ground; PhaseTime=0;
    if (FParse::Value(FCommandLine::Get(),TEXT("SwordReel="),ReelDir))
    {
        FParse::Value(FCommandLine::Get(),TEXT("SwingAudit="),AuditMode);
        FApp::SetFixedDeltaTime(1./60.); FApp::SetUseFixedTimeStep(true);
    }
    UpdateMotion(0.f);
    UE_LOG(LogTemp,Display,TEXT("Dark 10817 player: %s | mesh %s | sword %s | %d native sequences | view %s | grip %s"),
        *Fighter->GetClass()->GetName(),*Body->GetSkeletalMeshAsset()->GetPathName(),*GetPathNameSafe(Fighter->Blade->GetStaticMesh()),Clips.Num(),*Fighter->View->GetAttachSocketName().ToString(),*Fighter->Blade->GetAttachParent()->GetAttachSocketName().ToString());
}

void AVillagePlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::E,IE_Pressed,this,&AVillagePlayerController::UseDeparture);
    InputComponent->BindKey(EKeys::RightMouseButton,IE_Pressed,this,&AVillagePlayerController::RaiseShield);
    InputComponent->BindKey(EKeys::RightMouseButton,IE_Released,this,&AVillagePlayerController::LowerShield);
    InputComponent->BindKey(EKeys::V,IE_Pressed,this,&AVillagePlayerController::SwitchView);
    InputComponent->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AVillagePlayerController::Swing);
    InputComponent->BindKey(EKeys::C,IE_Pressed,this,&AVillagePlayerController::ToggleCrouch);
    InputComponent->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AVillagePlayerController::StartJump);
    InputComponent->BindKey(EKeys::SpaceBar,IE_Released,this,&AVillagePlayerController::EndJump);
    InputComponent->BindKey(EKeys::F1,IE_Pressed,this,&AVillagePlayerController::ToggleHints);
    InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&AVillagePlayerController::QuitPractice);
    InputComponent->BindAxisKey(EKeys::MouseX,this,&AVillagePlayerController::LookHorizontal);
    InputComponent->BindAxisKey(EKeys::MouseY,this,&AVillagePlayerController::LookVertical);
}
void AVillagePlayerController::PlayerTick(float Delta)
{
    Super::PlayerTick(Delta);
    if (!Fighter || !Animation) return;
    UpdateExpedition();
    if (!bThirdPerson) Fighter->UpdateGuardView(bGuardActive,FRotator::NormalizeAxis(GetControlRotation().Pitch),Delta);
    if (!ReelDir.IsEmpty()) TickSwingAudit();
    const FVector Input(float(IsInputKeyDown(EKeys::W))-float(IsInputKeyDown(EKeys::S)),
                        float(IsInputKeyDown(EKeys::D))-float(IsInputKeyDown(EKeys::A)),0);
    Fighter->AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).RotateVector(Input.GetSafeNormal()));
    UpdateMotion(Delta);
}
void AVillagePlayerController::StartJump(){if (Fighter && !Fighter->bIsCrouched) Fighter->Jump();}
void AVillagePlayerController::EndJump(){if (Fighter) Fighter->StopJumping();}
void AVillagePlayerController::ToggleCrouch()
{
    if (Fighter && Fighter->GetCharacterMovement()->IsMovingOnGround())
    {
        if (Fighter->GetCharacterMovement()->bWantsToCrouch) Fighter->UnCrouch();
        else Fighter->Crouch();
    }
}
void AVillagePlayerController::SwitchView(){if (Fighter) {bThirdPerson=!bThirdPerson;Fighter->SetView(bThirdPerson);}}
void AVillagePlayerController::LookHorizontal(float Axis){AddYawInput(Axis);}
void AVillagePlayerController::LookVertical(float Axis){AddPitchInput(-Axis);}
void AVillagePlayerController::ToggleHints(){bHints=!bHints;}
void AVillagePlayerController::QuitPractice(){if(GetWorld()->WorldType==EWorldType::Game) ConsoleCommand(TEXT("quit"));}

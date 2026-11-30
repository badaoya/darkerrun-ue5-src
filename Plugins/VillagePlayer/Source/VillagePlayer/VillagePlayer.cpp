#include "VillagePlayer.h"
#include "DungeonDuel.h"
#include "CombatAttributeComponent.h"
#include "WeaponAnimProfile.h"
#include "WeaponTraceComponent.h"
#include "Sound/SoundBase.h"
#include "SwordViewPose.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Modules/ModuleManager.h"
#include "UObject/ConstructorHelpers.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, VillagePlayer)

namespace
{
const FRotator PlankShieldRotation(0, 55, 0);
constexpr double PlankShieldScale = .83;
const FVector PlankShieldLocation = PlankShieldRotation.RotateVector(FVector(0, -13, 0) * PlankShieldScale);
const FTransform PlankShieldMount(PlankShieldRotation, PlankShieldLocation, FVector(PlankShieldScale));
}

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

    Combat = CreateDefaultSubobject<UCombatAttributeComponent>(TEXT("CombatAttributes"));
    WeaponTrace = CreateDefaultSubobject<UWeaponTraceComponent>(TEXT("WeaponTrace"));
    TorsoTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("CombatTorso"));
    TorsoTarget->SetupAttachment(Body, TEXT("spine_02"));
    TorsoTarget->SetAbsolute(false, true, true);
    TorsoTarget->SetBoxExtent(FVector(22, 23, 32));
    GuardTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("CombatGuard"));
    GuardTarget->SetupAttachment(GetRootComponent());
    for (auto* Target : {TorsoTarget.Get(), GuardTarget.Get()})
    {
        Target->SetCollisionObjectType(ECC_Pawn);
        Target->SetCollisionResponseToAllChannels(ECR_Ignore);
        Target->SetCollisionResponseToChannel(UWeaponTraceComponent::CombatChannel, ECR_Overlap);
        Target->SetGenerateOverlapEvents(false);
        Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    WeaponTrace->Configure(Blade, Shield, GuardTarget, Combat);
    WeaponTrace->AddTickPrerequisiteComponent(Body);
}

void ADarkSwordCharacter::BeginPlay()
{
    Super::BeginPlay();
    Combat->OnCombatEvent.AddUObject(this, &ADarkSwordCharacter::ReactToCombat);
}

void ADarkSwordCharacter::EnableCombatTarget()
{
    TorsoTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void ADarkSwordCharacter::ConfigureCombatBody(FName Bone, FVector Extents, FVector Offset)
{
    TorsoTarget->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone);
    TorsoTarget->SetRelativeLocation(Offset);
    TorsoTarget->SetBoxExtent(Extents);
}

void ADarkSwordCharacter::MountWeapon(UWeaponAnimProfile* Profile, bool bOffHand, UWeaponAnimProfile* ShieldOnly)
{
    WeaponProfile = Profile ? Profile : (bOffHand ? ShieldOnly : nullptr);
    WeaponTrace->SetProfile(WeaponProfile);
    Blade->SetStaticMesh(Profile ? Profile->Mesh.Get() : nullptr);
    if (Profile) Blade->SetRelativeTransform(Profile->Grip);
    SetEquippedHands(Profile != nullptr, bOffHand && (!Profile || !Profile->bTwoHanded));
}

void ADarkSwordCharacter::MountShield(FName ItemId)
{
    bPlankShieldMounted = false;
    if (ItemId == TEXT("t3_plank_shield"))
    {
        static const TCHAR* Path = TEXT("/Game/YI_NPC/Meshes/Giant_Shared/Weapons/SM_Giant_PlankShield.SM_Giant_PlankShield");
        auto* Plank = LoadObject<UStaticMesh>(nullptr, Path);
        if (Plank)
        {
            bPlankShieldMounted = true;
            Shield->SetStaticMesh(Plank);
            Shield->SetRelativeTransform(PlankShieldMount);
            return;
        }
    }
    const auto* Defaults = GetDefault<ADarkSwordCharacter>();
    if (ItemId == TEXT("t1_iron_torch"))
    {
        Shield->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/DepthsBelow/Geometry/Props/CandleHolders/SM_Torch01.SM_Torch01")));
        Shield->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(.65f)));
        return;
    }
    if (ItemId == TEXT("t1_buckler") || ItemId == TEXT("t1_round_shield"))
    {
        const bool bBuckler = ItemId == TEXT("t1_buckler");
        const TCHAR* Path = bBuckler
            ? TEXT("/Game/ModularMedievalNPC/CharacterParts/Meshes/SM_shield_guard_01.SM_shield_guard_01")
            : TEXT("/Game/ModularMedievalNPC/CharacterParts/Meshes/SM_shield_ellipse_01.SM_shield_ellipse_01");
        if (auto* ShieldMesh = LoadObject<UStaticMesh>(nullptr, Path))
        {
            const FVector Scale = bBuckler ? FVector(.42, .56, .57) : FVector(.47, .71, .77);
            const FRotator Rotation(0, -35, 0);
            const FVector Handle(0, bBuckler ? 16. : 19., 0);
            Shield->SetStaticMesh(ShieldMesh);
            Shield->SetRelativeTransform(FTransform(Rotation, Rotation.RotateVector(-Handle * Scale), Scale));
            return;
        }
    }
    Shield->SetStaticMesh(Defaults->Shield->GetStaticMesh());
    Shield->SetRelativeTransform(Defaults->Shield->GetRelativeTransform());
}

UAnimMontage* ADarkSwordCharacter::PlayWeaponAction(UAnimSequence* Clip, float Rate, float BlendIn, float BlendOut, UAnimSequence* OffhandClip)
{
    auto* Anim = Cast<USwordAnimation>(GetMesh()->GetAnimInstance());
    if (!Anim || !Clip) return nullptr;
    FAlphaBlendArgs In, Out;
    In.BlendTime = BlendIn;
    Out.BlendTime = BlendOut;
    Out.BlendOption = EAlphaBlendOption::Cubic;
    auto* Montage = Anim->PlaySlotAnimationAsDynamicMontage_WithBlendArgs(Clip, TEXT("DefaultSlot"), In, Out, Rate);
    Anim->OffhandTransition = OffhandClip;
    Anim->OffhandMontage = OffhandClip ? Montage : nullptr;
    return Montage;
}

UAnimMontage* ADarkSwordCharacter::StartWeaponSwing(const FWeaponAttack& Attack, float SpeedScale,
    float DamageScale, bool bFinisher)
{
    if (!WeaponProfile || !Attack.Clip || !Combat->CanAct()) return nullptr;
    auto* Montage = PlayWeaponAction(Attack.Clip, WeaponProfile->AttackSpeed * SpeedScale, .2f, .3f);
    if (!Montage) return nullptr;
    SetWeaponGuard(false);
    Combat->SetBusy(true);
    WeaponTrace->BeginSwing(GetMesh()->GetAnimInstance(), Montage, Attack, DamageScale, bFinisher);
    return Montage;
}

void ADarkSwordCharacter::SetWeaponGuard(bool bActive)
{
    WeaponTrace->SetGuarding(bActive, HasOffHand(), bPlankShieldMounted ? &PlankShieldMount : nullptr);
}

void ADarkSwordCharacter::ReactToCombat(EWeaponCombatEvent Event)
{
    if (Event == EWeaponCombatEvent::Block && WeaponProfile)
    {
        PlayWeaponAction(WeaponProfile->GuardBlock, 1.f, .04f, .13f);
        return;
    }
    if (Event == EWeaponCombatEvent::ReceivedHit || Event == EWeaponCombatEvent::GuardBroken || Event == EWeaponCombatEvent::Staggered)
    {
        if (auto* Anim = Cast<USwordAnimation>(GetMesh()->GetAnimInstance()))
        {
            Anim->GuardHit = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/SwordMotion/Original/GuardHitFront.GuardHitFront"));
            Anim->GuardHitStartTime = GetWorld()->GetTimeSeconds();
        }
    }
    if (Event == EWeaponCombatEvent::Deflected || Event == EWeaponCombatEvent::GuardBroken
        || Event == EWeaponCombatEvent::Staggered || Event == EWeaponCombatEvent::Death)
    {
        WeaponTrace->CloseSwing();
        SetWeaponGuard(false);
        Combat->SetBusy(false);
        if (Event == EWeaponCombatEvent::Death)
            SetDeathPose();
        else if (WeaponProfile)
            PlayWeaponAction(WeaponProfile->Deflected, Event == EWeaponCombatEvent::GuardBroken ? .62f : 1.f, .04f, .2f);
    }
}

void ADarkSwordCharacter::SetDeathPose()
{
    TorsoTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetCharacterMovement()->DisableMovement();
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
    UpdatePlankShieldView(!ThirdPerson);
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

void ADarkSwordCharacter::UpdateGuardView(bool Guarding, float Pitch, float Delta, bool bAdjustCamera)
{
    if (!Guarding && !bPalmMounted && GuardViewWeight==0.f && GripBlend==1.f)
    {
        UpdatePlankShieldView(bAdjustCamera);
        return;
    }
    auto* Body=GetMesh();
    constexpr float BlendDuration=.18f; // Match the upper body's guard animation blend.
    GuardViewWeight=FMath::FInterpConstantTo(GuardViewWeight,Guarding?1.f:0.f,Delta,1.f/BlendDuration);

    // In the guard clip the eye socket sits behind the collar. The socket faces
    // sideways relative to the camera and inherits the imported skeleton scale.
    const FVector SocketScale=Body->GetSocketTransform(TEXT("camera")).GetScale3D();
    const float Height=18.f-.26f*FMath::Max(0.f,Pitch);
    const FVector EyeOffset=FVector(-14,14,Height)/SocketScale;
    if (bAdjustCamera) View->SetRelativeLocation(EyeOffset*FMath::SmoothStep(0.f,1.f,GuardViewWeight));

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
    UpdatePlankShieldView(bAdjustCamera);
}

void ADarkSwordCharacter::UpdatePlankShieldView(bool bFirstPerson)
{
    if (!bPlankShieldMounted) return;
    const double RestWeight = bFirstPerson ? 1. - FMath::SmoothStep(0.f, 1.f, GuardViewWeight) : 0.;
    // Express the lowered carry in player space so the shield stays in the lower-left as the wrist animates.
    const FVector WorldOffset = GetActorRightVector() * -20. + FVector(0., 0., -17.);
    const FVector LocalOffset = ShieldGrip->GetComponentTransform().InverseTransformVectorNoScale(WorldOffset);
    Shield->SetRelativeLocation(PlankShieldLocation + LocalOffset * RestWeight);
    Shield->SetRelativeScale3D(FVector(PlankShieldScale * FMath::Lerp(1., .86, RestWeight)));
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
    WeaponProfiles.Reset();
    bLoadoutApplied=false;
    PendingSkill = NAME_None;
    DodgeRemaining = 0.f;
    auto* DefaultProfile = UWeaponAnimProfile::CreateNative(this, TEXT("t1_iron_sword"));
    WeaponProfiles.Add(DefaultProfile->ItemId, DefaultProfile);
    Fighter->MountWeapon(DefaultProfile, true);
    if (UsesModernCombat())
    {
        Fighter->EnableCombatTarget();
        Fighter->Combat->OnCombatEvent.AddUObject(this, &AVillagePlayerController::ReceiveCombatEvent);
    }
    Fighter->SetView(false);
    bShowMouseCursor=false;
    SetInputMode(FInputModeGameOnly());
    ActiveAction=nullptr; ComboStep=0; Strike=NAME_None; bQueuedSwing=false;
    ActiveGround=NAME_None; JumpPhase=EJumpPhase::Ground; PhaseTime=0;
    if (FParse::Value(FCommandLine::Get(),TEXT("SwordReel="),ReelDir))
    {
        FParse::Value(FCommandLine::Get(),TEXT("SwingAudit="),AuditMode);
        FApp::SetFixedDeltaTime(1./60.); FApp::SetUseFixedTimeStep(true);
#if !UE_BUILD_SHIPPING
        if (AuditMode == TEXT("m3-axe-sample"))
        {
            auto* Axe = UWeaponAnimProfile::CreateNative(this, TEXT("t2_battle_axe"));
            checkf(Axe && Axe->MatchesSkeleton(*Body->GetSkeletalMeshAsset()), TEXT("M3 sample assets or skeleton mismatch"));
            Fighter->MountWeapon(Axe, false);
            Clips.Add(TEXT("Idle"), Axe->Idle);
            Clips.Add(TEXT("ArmedMove"), Axe->ArmedMove);
            Clips.Add(TEXT("Attack_01"), Axe->Attacks[0].Clip);
            Fighter->GetCharacterMovement()->MaxWalkSpeed = 100.f;
        }
#endif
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
    InputComponent->BindKey(EKeys::Q,IE_Pressed,this,&AVillagePlayerController::UseSkillKey);
    InputComponent->BindKey(EKeys::LeftAlt,IE_Pressed,this,&AVillagePlayerController::DodgeKey);
    InputComponent->BindKey(EKeys::F1,IE_Pressed,this,&AVillagePlayerController::ToggleHints);
    InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&AVillagePlayerController::QuitPractice);
    InputComponent->BindAxisKey(EKeys::MouseX,this,&AVillagePlayerController::LookHorizontal);
    InputComponent->BindAxisKey(EKeys::MouseY,this,&AVillagePlayerController::LookVertical);
}
void AVillagePlayerController::PlayerTick(float Delta)
{
    Super::PlayerTick(Delta);
    if (!Fighter || !Animation) return;
    UpdateSkillAndDodge(Delta);
    UpdateExpedition();
    Fighter->UpdateGuardView(bGuardActive && Fighter->HasOffHand(), FRotator::NormalizeAxis(GetControlRotation().Pitch), Delta, !bThirdPerson);
    if (!ReelDir.IsEmpty()) TickSwingAudit();
    const FVector Input(float(IsInputKeyDown(EKeys::W))-float(IsInputKeyDown(EKeys::S)),
                        float(IsInputKeyDown(EKeys::D))-float(IsInputKeyDown(EKeys::A)),0);
    if (DodgeRemaining <= 0.f)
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

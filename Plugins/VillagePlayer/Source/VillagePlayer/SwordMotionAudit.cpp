#include "VillagePlayer.h"
#include "SwordViewPose.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/StaticMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "Misc/FileHelper.h"

// Standalone replay, enabled only with -SwordReel. Inputs use the normal player bindings.
void AVillagePlayerController::TickSwingAudit()
{
    ++ReelFrame;
    auto Key=[this](FKey K,bool Down)
    {
        InputKey(FInputKeyParams(K,Down ? IE_Pressed : IE_Released,Down ? 1.0 : 0.0,false));
    };
#if !UE_BUILD_SHIPPING
    if (AuditMode == TEXT("m3-axe-sample"))
    {
        if (ReelFrame == 45) AxeAuditStart = Fighter->GetActorTransform();
        if (ReelFrame == 50 || ReelFrame == 232) Key(EKeys::W, true);
        if (ReelFrame == 58 || ReelFrame == 240) Key(EKeys::LeftMouseButton, true);
        if (ReelFrame == 59 || ReelFrame == 241) Key(EKeys::LeftMouseButton, false);
        if (ReelFrame == 188 || ReelFrame == 373) Key(EKeys::W, false);
        if (ReelFrame == 202)
        {
            Fighter->SetActorTransform(AxeAuditStart, false, nullptr, ETeleportType::ResetPhysics);
            SwitchView();
            Fighter->Boom->bUsePawnControlRotation = false;
            Fighter->Boom->bDoCollisionTest = false;
            Fighter->Boom->TargetArmLength = 205.f;
            Fighter->Boom->SocketOffset = FVector(0, 0, 0);
            Fighter->Boom->SetWorldRotation(FRotator(-5, GetControlRotation().Yaw + 151.f, 0));
        }
        if (ActiveAction)
        {
            const float Position = Animation->Montage_GetPosition(ActiveAction);
            const auto* Body = Fighter->GetMesh();
            FTransform Weapon = Body->GetSocketTransform(TEXT("weapon_r"));
            Weapon.SetScale3D(FVector::OneVector);
            const FVector RightHand = Weapon.InverseTransformPosition(Body->GetSocketLocation(TEXT("hand_r")));
            const FVector LeftHand = Weapon.InverseTransformPosition(Body->GetSocketLocation(TEXT("hand_l")));
            UE_LOG(LogTemp, Display, TEXT("M3 axe sample | %d | %.3f | speed %.1f | right %s | left %s"),
                ReelFrame, Position, Fighter->GetVelocity().Size2D(), *RightHand.ToCompactString(), *LeftHand.ToCompactString());
        }
        const int32 StepFrame = bThirdPerson ? ReelFrame - 240 : ReelFrame - 58;
        if (StepFrame >= 12 && StepFrame <= 132 && StepFrame % 6 == 0)
            FScreenshotRequest::RequestScreenshot(ReelDir / FString::Printf(TEXT("%s_%03d.png"), bThirdPerson ? TEXT("tp") : TEXT("fp"), StepFrame), false, false);
        if (ReelFrame == 390) ConsoleCommand(TEXT("quit"));
        return;
    }
#endif
    if (AuditMode == TEXT("m0"))
    {
        auto Capture = [this](const TCHAR* Filename, const TCHAR* State, bool bExpectedState)
        {
            if (!bExpectedState)
            {
                UE_LOG(LogTemp, Error, TEXT("M0 QA missed expected state: %s"), State);
                return;
            }
            FScreenshotRequest::RequestScreenshot(ReelDir / Filename, false, false);
            UE_LOG(LogTemp, Display, TEXT("M0 QA capture: %s"), State);
        };
        switch (ReelFrame)
        {
        case 72:
            Capture(TEXT("01_fp_idle.png"), TEXT("fp_idle"), !bThirdPerson && !bGuardActive && !ActiveAction);
            break;
        case 76: Key(EKeys::RightMouseButton, true); break;
        case 104:
            Capture(TEXT("02_fp_action.png"), TEXT("fp_guard"), !bThirdPerson && bGuardActive);
            break;
        case 108: Key(EKeys::RightMouseButton, false); break;
        case 116: Key(EKeys::V, true); break;
        case 117: Key(EKeys::V, false); break;
        case 148:
            Capture(TEXT("03_tp_view.png"), TEXT("tp_after_v"), bThirdPerson &&
                Fighter->View->GetAttachSocketName() == USpringArmComponent::SocketName);
            break;
        case 168: ConsoleCommand(TEXT("quit")); break;
        }
        return;
    }
    auto* Body=Fighter->GetMesh();
    auto* Blade=Fighter->Blade.Get();
    const auto Basis=Body->GetComponentTransform();
    FString Points;
    auto Point=[&](const FVector& P)
    {
        const FVector V=Basis.InverseTransformPosition(P);
        Points+=FString::Printf(TEXT("|%.5f,%.5f,%.5f"),V.X,V.Y,V.Z);
    };
    const FName Bones[]={TEXT("Root"),TEXT("pelvis"),TEXT("spine_01"),TEXT("clavicle_r"),TEXT("upperarm_r"),
        TEXT("lowerarm_r"),TEXT("hand_r"),TEXT("fk_weapon_r"),TEXT("weapon_r"),TEXT("camera"),TEXT("foot_l"),TEXT("foot_r")};
    for (const FName Bone : Bones) Point(Body->GetSocketLocation(Bone));
    const auto W=Body->GetSocketTransform(TEXT("weapon_r"));
    Point(W.GetLocation()+W.GetRotation().RotateVector(FVector(0,0,80)));
    const auto BladeTransform=Blade->GetComponentTransform();
    const double BladeLength=Blade->GetStaticMesh()->GetBoundingBox().Max.Z;
    Point(BladeTransform.TransformPosition(FVector(0,0,ADarkSwordCharacter::SwordGripHeight)));
    Point(BladeTransform.TransformPosition(FVector(0,0,BladeLength)));
    const auto View=PlayerCameraManager->GetCameraCacheView();
    Point(View.Location); Point(View.Location+View.Rotation.Vector()*100);
    Point(Fighter->View->GetComponentLocation()); Point(Fighter->View->GetComponentLocation()+Fighter->View->GetForwardVector()*100);
    Point(Body->GetSocketLocation(TEXT("ik_hand_r")));
    const float Position=ActiveAction ? Animation->Montage_GetPosition(ActiveAction) : 0.f;
    FVector RenderScale=Body->GetSocketTransform(TEXT("lowerarm_r")).GetScale3D();
    UE_LOG(LogTemp,Display,TEXT("ORIGINAL|%d|%s|%s|%.6f|%.3f|%.3f|%d|%.4f%s"),ReelFrame,*ActiveGround.ToString(),*Strike.ToString(),
        Position,Fighter->GetVelocity().Size2D(),FRotator::NormalizeAxis(GetControlRotation().Pitch),Fighter->bIsCrouched,RenderScale.X,*Points);

    if (AuditMode.Contains(TEXT("skin")) && (ReelFrame==62 || (Strike==TEXT("Attack_03") && ReelFrame%4==0)))
    {
        const auto& LOD=Body->GetSkeletalMeshRenderData()->LODRenderData[0];
        TArray<FVector3f> Vertices;
        if (ReelFrame==62)
        {
            const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
            for (uint32 I=0; I<Positions.GetNumVertices(); ++I) Vertices.Add(Positions.VertexPosition(I));
        }
        else
        {
            TArray<FMatrix44f> Matrices;
            Body->GetCurrentRefToLocalMatrices(Matrices,0);
            USkinnedMeshComponent::ComputeSkinnedPositions(Body,Vertices,Matrices,LOD,*Body->GetSkinWeightBuffer(0));
        }
        const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(Vertices.GetData()),Vertices.Num()*int32(sizeof(FVector3f)));
        FFileHelper::SaveArrayToFile(Bytes,*(ReelDir/FString::Printf(TEXT("skin_%03d.f32"),ReelFrame)));
    }
    const bool Still=AuditMode.Contains(TEXT("still"));
    const bool Side=AuditMode.Contains(TEXT("side"));
    if (ReelFrame==45 && Side)
    {
        SwitchView();
        Fighter->Boom->bUsePawnControlRotation=false; Fighter->Boom->bDoCollisionTest=false;
        Fighter->Boom->TargetArmLength=240.f; Fighter->Boom->SocketOffset=FVector(0,0,0);
        Fighter->Boom->SetWorldRotation(FRotator(-8,GetControlRotation().Yaw+120.f,0));
    }
    const FKey Move=AuditMode.Contains(TEXT("right")) ? EKeys::D : EKeys::W;
    if (ReelFrame==65 && !Still) { Key(Move,true); if (AuditMode.Contains(TEXT("diag"))) Key(EKeys::D,true); }
    if (AuditMode.Contains(TEXT("retired")) && (ReelFrame==72 || ReelFrame==280))
    {
        Key(EKeys::LeftShift,ReelFrame==72); Key(EKeys::Z,ReelFrame==72);
    }
    if (ReelFrame==67 && AuditMode.Contains(TEXT("low"))) Key(EKeys::C,true);
    if (ReelFrame==68 && AuditMode.Contains(TEXT("low"))) Key(EKeys::C,false);
    if (ReelFrame>=63 && ReelFrame<93 && AuditMode.Contains(TEXT("pitch")))
    {
        FInputKeyParams Axis; Axis.Key=EKeys::MouseY; Axis.Event=IE_Axis; Axis.Delta=FVector(AuditMode.Contains(TEXT("up")) ? 9.f : -12.f,0,0);
        Axis.NumSamples=1; Axis.DeltaTime=1.f/60.f; InputKey(Axis);
    }
    if (ReelFrame==99 || ReelFrame==132 || ReelFrame==180) Key(EKeys::LeftMouseButton,true);
    if (ReelFrame==100 || ReelFrame==133 || ReelFrame==181) Key(EKeys::LeftMouseButton,false);
    if (ReelFrame==320 && !Still) { Key(Move,false); if (AuditMode.Contains(TEXT("diag"))) Key(EKeys::D,false); }
    if (ReelFrame==326 || ReelFrame==364) Key(EKeys::C,true);
    if (ReelFrame==327 || ReelFrame==365) Key(EKeys::C,false);
    if (ReelFrame==390) Key(EKeys::SpaceBar,true);
    if (ReelFrame==395) Key(EKeys::SpaceBar,false);
    if (ReelFrame==475) Key(EKeys::D,true);
    if (ReelFrame==490) Key(EKeys::D,false);
    if (ReelFrame==510) ConsoleCommand(TEXT("quit"));
    if (!FParse::Param(FCommandLine::Get(),TEXT("AuditNoImages")) && ReelFrame>=60 && ReelFrame<=465 && ReelFrame%4==0)
        FScreenshotRequest::RequestScreenshot(ReelDir / FString::Printf(TEXT("game_%03d.png"),ReelFrame),false,false);
}

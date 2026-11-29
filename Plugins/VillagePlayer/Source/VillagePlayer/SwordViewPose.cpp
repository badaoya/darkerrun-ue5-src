#include "SwordViewPose.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "AnimationRuntime.h"
#include "Engine/World.h"
#include "AnimNodes/AnimNode_ApplyAdditive.h"
#include "AnimNodes/AnimNode_LayeredBoneBlend.h"
#include "AnimNodes/AnimNode_Slot.h"
#include "BoneControllers/AnimNode_ModifyBone.h"
#include "BoneControllers/AnimNode_LegIK.h"

namespace
{
void Sample(FPoseContext& Out,UAnimSequence* Clip, float Time)
{
    FAnimationPoseData Pose(Out);
    Clip->GetAnimationPose(Pose,FAnimExtractContext(double(Time),false));
}

void Mix(FPoseContext& Out,FPoseContext& Next,float CurrentWeight)
{
    FPoseContext Previous(Out);
    Previous=Out;
    FAnimationPoseData A(Previous),B(Next),Result(Out);
    FAnimationRuntime::BlendTwoPosesTogether(A,B,CurrentWeight,Result);
}

struct FStateSample
{
    UAnimSequence* Base;
    UAnimSequence* Weapon;
    float Time,Weight,From;
    bool Loops,Stride;
    UAnimSequence* Adjacent=nullptr;
    float DirectionWeight=0.f;
};

struct FPlayback
{
    TArray<FStateSample> States;
    float Elapsed=0.f;
    void Advance(const USwordAnimation& Instance,float Dt)
    {
        if (!Instance.Ground || !Instance.WeaponPose) return;
        constexpr float Fade=.18f;
        if (States.IsEmpty() || States.Last().Base!=Instance.Ground || States.Last().Weapon!=Instance.WeaponPose)
        {
            float Phase=0.f;
            if (!States.IsEmpty() && States.Last().Stride && Instance.bIsMoving)
                Phase=States.Last().Time/States.Last().Base->GetPlayLength();
            for (auto& State : States) State.From=State.Weight;
            const bool First=States.IsEmpty();
            States.Add({Instance.Ground,Instance.WeaponPose,Phase*Instance.Ground->GetPlayLength(),
                First ? 1.f : 0.f,0.f,Instance.bGroundLoops,Instance.bIsMoving});
            Elapsed=First ? Fade : 0.f;
        }
        States.Last().Adjacent=Instance.Adjacent;
        States.Last().DirectionWeight=Instance.DirectionWeight;
        Elapsed+=Dt;
        const float To=FMath::SmoothStep(0.f,Fade,Elapsed);
        for (int32 I=States.Num()-1; I>=0; --I)
        {
            FStateSample& S=States[I];
            S.Weight=I==States.Num()-1 ? To : S.From*(1.f-To);
            if (S.Weight<=ZERO_ANIMWEIGHT_THRESH && I!=States.Num()-1)
            {
                States.RemoveAt(I,1,EAllowShrinking::No);
                continue;
            }
            const float End=S.Base->GetPlayLength();
            S.Time=S.Loops ? FMath::Fmod(S.Time+Dt,End) : FMath::Min(S.Time+Dt,End);
        }
    }
};

struct FLocomotionSource : FAnimNode_Base
{
    const FPlayback* Playback=nullptr;
    bool Upper=false;
    virtual void Evaluate_AnyThread(FPoseContext& Out) override
    {
        if (Playback->States.IsEmpty()) {Out.ResetToRefPose();return;}
        float Total=0.f;
        for (const auto& S : Playback->States)
        {
            UAnimSequence* Clip=Upper ? S.Weapon : S.Base;
            const float Time=S.Time*Clip->GetPlayLength()/S.Base->GetPlayLength();
            FPoseContext Next(Out);
            Sample(Next,Clip,Time);
            if (!Upper && S.Adjacent && S.DirectionWeight>ZERO_ANIMWEIGHT_THRESH)
            {
                FPoseContext Adjacent(Out);
                Sample(Adjacent,S.Adjacent,Time);
                Mix(Next,Adjacent,1.f-S.DirectionWeight);
            }
            if (Total<=ZERO_ANIMWEIGHT_THRESH) Out=Next;
            else Mix(Out,Next,Total/(Total+S.Weight));
            Total+=S.Weight;
        }
    }
};

struct FMovingStrikeSlot : FAnimNode_Slot
{
    FLocomotionSource Stride;
    FCompactPoseBoneIndex Pelvis{INDEX_NONE},Spine{INDEX_NONE};
    TArray<FCompactPoseBoneIndex> LowerBones;

    virtual void CacheBones_AnyThread(const FAnimationCacheBonesContext& C) override
    {
        FAnimNode_Slot::CacheBones_AnyThread(C);
        const auto& Bones=C.AnimInstanceProxy->GetRequiredBones();
        auto Find=[&](FName Name)
        {
            return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(Name)));
        };
        Pelvis=Find(TEXT("pelvis")); Spine=Find(TEXT("spine_01"));
        const auto Feet=Find(TEXT("ik_foot_root"));
        LowerBones.Reset();
        if (!Pelvis.IsValid() || !Spine.IsValid() || !Feet.IsValid() || Bones.GetParentBoneIndex(Spine)!=Pelvis) return;
        for (const auto I : Bones.ForEachCompactPoseBoneIndex())
        {
            const bool InPelvis=I==Pelvis || Bones.BoneIsChildOf(I,Pelvis);
            const bool InSpine=I==Spine || Bones.BoneIsChildOf(I,Spine);
            if ((InPelvis && !InSpine) || I==Feet || Bones.BoneIsChildOf(I,Feet)) LowerBones.Add(I);
        }
    }

    virtual void Evaluate_AnyThread(FPoseContext& Out) override
    {
        FAnimNode_Slot::Evaluate_AnyThread(Out);
        if (!FAnimWeight::IsRelevant(WeightData.SlotNodeWeight) || LowerBones.IsEmpty()) return;
        float Weight=0.f;
        for (const auto& S : Stride.Playback->States)
            if (S.Stride) Weight+=S.Weight;
        if (!FAnimWeight::IsRelevant(Weight)) return;

        // Preserve the strike's chest relative to the common root of the body
        // and hand IK. Otherwise the pelvis moves the palm away from its sword.
        const FTransform StrikeChest=Out.Pose[Spine]*Out.Pose[Pelvis];
        FPoseContext Steps(Out);
        Stride.Evaluate_AnyThread(Steps);
        for (const auto I : LowerBones) Out.Pose[I].BlendWith(Steps.Pose[I],Weight);
        Out.Pose[Spine]=StrikeChest.GetRelativeTransform(Out.Pose[Pelvis]);
    }
};

struct FSourceAim : FAnimNode_Base
{
    FPoseLink Input;
    const UDarkAimSamples* Source=nullptr;
    float Pitch=0.f,Crouch=0.f;
    virtual void Initialize_AnyThread(const FAnimationInitializeContext& C) override {Input.Initialize(C);}
    virtual void Update_AnyThread(const FAnimationUpdateContext& C) override {Input.Update(C);}
    virtual void CacheBones_AnyThread(const FAnimationCacheBonesContext& C) override {Input.CacheBones(C);}

    virtual void Evaluate_AnyThread(FPoseContext& Out) override
    {
        Input.Evaluate(Out);
        if (FMath::IsNearlyZero(Pitch) || !Source) return;
        const float X=FMath::Clamp(Pitch/45.f+2.f,0.f,4.f);
        const int32 Lo=FMath::Min(3,FMath::FloorToInt(X));
        const float Fraction=X-Lo;
        const auto& Bones=Out.Pose.GetBoneContainer();
        FPoseContext Delta(Out,true);
        Delta.Pose.ResetToAdditiveIdentity();
        FPoseContext Bind(Out);
        Bind.ResetToRefPose();
        FCSPose<FCompactPose> Reference;
        Reference.InitPose(Bind.Pose);
        const int32 Count=Source->BoneNames.Num();
        for (const FCompactPoseBoneIndex I : Out.Pose.ForEachBoneIndex())
        {
            const int32 MeshIndex=Bones.MakeMeshPoseIndex(I).GetInt();
            const int32 K=Source->BoneNames.IndexOfByKey(Bones.GetReferenceSkeleton().GetBoneName(MeshIndex));
            if (K==INDEX_NONE) continue;
            auto AtPitch=[&](int32 Stance)
            {
                const int32 A=(Stance*5+Lo)*Count+K;
                FTransform T;
                T.Blend(Source->Samples[A],Source->Samples[A+Count],Fraction);
                return T;
            };
            FTransform T=AtPitch(0);
            if (Crouch>ZERO_ANIMWEIGHT_THRESH) T.BlendWith(AtPitch(1),Crouch);
            const auto Parent=Bones.GetParentBoneIndex(I);
            if (Parent.IsValid()) T.SetTranslation(Reference.GetComponentSpaceTransform(Parent).InverseTransformVector(T.GetTranslation()));
            Delta.Pose[I]=T;
        }
        FAnimationPoseData BaseData(Out),DeltaData(Delta);
        FAnimationRuntime::AccumulateMeshSpaceRotationAdditiveToLocalPose(BaseData,DeltaData,1.f);
    }
};

struct FGuardHitSample : FAnimNode_Base
{
    UAnimSequence* Clip=nullptr;
    float Time=0.f;
    virtual void Evaluate_AnyThread(FPoseContext& Out) override
    {
        if (Clip) Sample(Out,Clip,Time);
        else Out.ResetToAdditiveIdentity();
    }
};

struct FSwordProxy : FAnimInstanceProxy
{
    FPlayback Playback;
    FLocomotionSource Base,Weapon;
    FAnimNode_LayeredBoneBlend Ground;
    FAnimNode_Slot Reaction;
    FMovingStrikeSlot Action;
    FAnimNode_LayeredBoneBlend Offhand;
    FGuardHitSample OffhandSample;
    FAnimNode_ConvertLocalToComponentSpace Component;
    FAnimNode_ModifyBone CrouchOffsets[3];
    FAnimNode_LegIK Feet;
    FAnimNode_ConvertComponentToLocalSpace Local;
    FSourceAim Aim;
    FAnimNode_ConvertLocalToComponentSpace AimedComponent;
    FAnimNode_LegIK RightHand;
    FAnimNode_ConvertComponentToLocalSpace FinalPose;
    FGuardHitSample GuardHit;
    FAnimNode_ApplyAdditive HitOverlay;
    float Crouch=0.f;

    explicit FSwordProxy(UAnimInstance* Instance):FAnimInstanceProxy(Instance)
    {
        Base.Playback=Weapon.Playback=Action.Stride.Playback=&Playback; Weapon.Upper=true;
        Ground.BasePose.SetLinkNode(&Base); Ground.AddPose(); Ground.BlendPoses[0].SetLinkNode(&Reaction);
        Reaction.Source.SetLinkNode(&Weapon);
        Reaction.SlotName=TEXT("UpperBody");
        Reaction.bAlwaysUpdateSourcePose=true;
        // ABP_PlayerCharacter, Ground Locomotion, LayeredBoneBlend (node 98).
        auto Branch=[&](FName Bone,int32 Depth){FBranchFilter F;F.BoneName=Bone;F.BlendDepth=Depth;Ground.LayerSetup[0].BranchFilters.Add(F);};
        Branch(TEXT("spine_01"),1); Branch(TEXT("ik_hand_root"),2);
        Branch(TEXT("camera_root"),1); Branch(TEXT("ik_pelvis_root"),1);
        Ground.bMeshSpaceRotationBlend=true;
        Action.Source.SetLinkNode(&Ground); Action.SlotName=TEXT("DefaultSlot"); Action.bAlwaysUpdateSourcePose=true;
        // Heater shield keys drive the left arm during paired sword transitions.
        Offhand.BasePose.SetLinkNode(&Action);
        Offhand.AddPose();
        Offhand.BlendPoses[0].SetLinkNode(&OffhandSample);
        for (const FName Bone : {FName(TEXT("clavicle_l")), FName(TEXT("ik_hand_l"))})
        {
            FBranchFilter Filter;
            Filter.BoneName = Bone;
            Filter.BlendDepth = 1;
            Offhand.LayerSetup[0].BranchFilters.Add(Filter);
        }
        Component.LocalPose.SetLinkNode(&Offhand);

        // BlendMachine_Crouch lowers the three independent trees by the same amount.
        // Grounded IK uses the original animated foot targets as the capsule shrinks.
        FAnimNode_Base* Prev=&Component;
        const FName Bones[]={TEXT("pelvis"),TEXT("ik_hand_gun"),TEXT("camera_rot_root")};
        for (int32 I=0; I<3; ++I)
        {
            auto& Node=CrouchOffsets[I];
            Node.BoneToModify.BoneName=Bones[I]; Node.TranslationMode=BMM_Additive;
            Node.TranslationSpace=BCS_ComponentSpace; Node.Translation=FVector(0,0,-37.709);
            Node.ComponentPose.SetLinkNode(Prev); Prev=&Node;
        }
        Feet.ComponentPose.SetLinkNode(Prev);
        for (const TCHAR* Side : {TEXT("r"),TEXT("l")})
        {
            FAnimLegIKDefinition Def;
            Def.IKFootBone.BoneName=FName(*(FString(TEXT("ik_foot_"))+Side));
            Def.FKFootBone.BoneName=FName(*(FString(TEXT("foot_"))+Side));
            Def.NumBonesInLimb=2; Def.FootBoneForwardAxis=EAxis::Y; Def.HingeRotationAxis=EAxis::Z;
            Def.bEnableKneeTwistCorrection=true; Feet.LegsDefinition.Add(Def);
        }
        Local.ComponentPose.SetLinkNode(&Feet);
        Aim.Input.SetLinkNode(&Local);
        // Hand IK state, ABP_PlayerCharacter. Its target is the authored ik_hand_r,
        // including under mouse aim. LegIK preserves both arm segment lengths.
        AimedComponent.LocalPose.SetLinkNode(&Aim);
        RightHand.ComponentPose.SetLinkNode(&AimedComponent);
        FAnimLegIKDefinition Arm;
        Arm.IKFootBone.BoneName=TEXT("ik_hand_r"); Arm.FKFootBone.BoneName=TEXT("hand_r");
        Arm.NumBonesInLimb=2; Arm.FootBoneForwardAxis=EAxis::Y; Arm.HingeRotationAxis=EAxis::Z;
        Arm.bEnableRotationLimit=false; Arm.bEnableKneeTwistCorrection=false;
        RightHand.LegsDefinition.Add(Arm); RightHand.ReachPrecision=.01f; RightHand.MaxIterations=12;
        FinalPose.ComponentPose.SetLinkNode(&RightHand);
        // AS_Stand_Hit_F adds local deltas to the current pose, including an ongoing swing.
        HitOverlay.Base.SetLinkNode(&FinalPose);
        HitOverlay.Additive.SetLinkNode(&GuardHit);
        HitOverlay.Alpha=0.f;
    }
    virtual FAnimNode_Base* GetCustomRootNode() override {return &HitOverlay;}
    virtual void PreUpdate(UAnimInstance* Instance,float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(Instance,Dt);
        const auto& Anim=*CastChecked<USwordAnimation>(Instance);
        Offhand.BlendWeights[0] = 0.f;
        OffhandSample.Clip = Anim.OffhandTransition;
        if (OffhandSample.Clip && Anim.OffhandMontage && Anim.Montage_IsActive(Anim.OffhandMontage))
        {
            const float Length = Anim.OffhandMontage->GetPlayLength();
            const float Position = Anim.Montage_GetPosition(Anim.OffhandMontage);
            OffhandSample.Time = OffhandSample.Clip->GetPlayLength() * FMath::Clamp(Position / Length, 0.f, 1.f);
            Offhand.BlendWeights[0] = FMath::SmoothStep(0.f, .16f, Position) * FMath::SmoothStep(0.f, .20f, Length - Position);
        }
        Playback.Advance(Anim,Dt);
        Ground.BlendWeights[0]=0.f;
        for (const auto& S : Playback.States) if (S.Stride || S.Base!=S.Weapon) Ground.BlendWeights[0]+=S.Weight;
        // The reaction overrides the arms and torso, even on an idle enemy.
        float ReactionWeight,WeaponSource,ReactionTotal;
        GetSlotWeight(Reaction.SlotName,ReactionWeight,WeaponSource,ReactionTotal);
        if (FAnimWeight::IsRelevant(ReactionWeight)) Ground.BlendWeights[0]=1.f;
        Crouch=FMath::FInterpConstantTo(Crouch,Anim.bCrouching ? 1.f : 0.f,Dt,5.f);
        for (auto& Node : CrouchOffsets) Node.Alpha=Crouch;
        Feet.Alpha=Crouch;
        // The locomotion graph needs the source hand target. A strike already supplies the complete FK arm.
        float SlotWeight,SourceWeight,TotalWeight;
        GetSlotWeight(TEXT("DefaultSlot"),SlotWeight,SourceWeight,TotalWeight);
        RightHand.Alpha=SourceWeight*WeaponSource;
        Aim.Pitch=Anim.Pitch; Aim.Crouch=Crouch;
        Aim.Source=Anim.Aim;
        GuardHit.Clip=Anim.GuardHit;
        HitOverlay.Alpha=0.f;
        if (GuardHit.Clip && Anim.GuardHitStartTime>=0.)
        {
            GuardHit.Time=float(Instance->GetWorld()->GetTimeSeconds()-Anim.GuardHitStartTime);
            if (GuardHit.Time>=0.f && GuardHit.Time<GuardHit.Clip->GetPlayLength())
                HitOverlay.Alpha=1.f;
        }
    }
};
}

FAnimInstanceProxy* USwordAnimation::CreateAnimInstanceProxy(){return new FSwordProxy(this);}
void USwordAnimation::DestroyAnimInstanceProxy(FAnimInstanceProxy* P){delete static_cast<FSwordProxy*>(P);}

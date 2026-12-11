#include "WeaponTraceComponent.h"
#include "Animation/AnimInstance.h"
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

UWeaponTraceComponent::UWeaponTraceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UWeaponTraceComponent::Configure(UStaticMeshComponent* Weapon, UStaticMeshComponent* Offhand,
    UBoxComponent* Shape, UCombatAttributeComponent* Stats)
{
    Blade = Weapon;
    Shield = Offhand;
    GuardShape = Shape;
    Attributes = Stats;
}

void UWeaponTraceComponent::SetProfile(UWeaponAnimProfile* Value)
{
    CloseSwing();
    Profile = Value;
}

void UWeaponTraceComponent::SetGuarding(bool bGuarding, bool bWithShield, const FTransform* ShieldMount)
{
    Attributes->SetGuarding(bGuarding);
    bShield = bWithShield && Attributes->CanBlock();
    UpdateGuardShape(ShieldMount);
}

void UWeaponTraceComponent::BeginSwing(UAnimInstance* InAnimation, UAnimMontage* InMontage, const FWeaponAttack& Attack,
    float Multiplier, bool bFinisher)
{
    CloseSwing();
    Animation = InAnimation;
    Montage = InMontage;
    Swing = Attack;
    DamageScale = Multiplier;
    bFinisherSwing = bFinisher;
    ++SwingId;
    LastBlade = Blade->GetComponentTransform();
    LastPosition = 0.f;
}

bool UWeaponTraceComponent::IsGuardComponent(const UPrimitiveComponent* Component) const
{
    return Component != nullptr && Component == GuardShape.Get();
}

void UWeaponTraceComponent::SortContacts(TArray<FHitResult>& Contacts)
{
    auto Priority = [](const FHitResult& Hit) -> int32
    {
        if (Hit.bBlockingHit) return 0;
        if (const AActor* Target = Hit.GetActor())
            if (const auto* Defense = Target->FindComponentByClass<UWeaponTraceComponent>())
                if (Defense->IsGuardComponent(Hit.GetComponent()))
                    return 1;
        return 2;
    };
    Contacts.StableSort([&Priority](const FHitResult& A, const FHitResult& B)
    {
        if (!FMath::IsNearlyEqual(A.Time, B.Time, KINDA_SMALL_NUMBER))
            return A.Time < B.Time;
        return Priority(A) < Priority(B);
    });
}

void UWeaponTraceComponent::CloseSwing()
{
    Animation = nullptr;
    Montage = nullptr;
    Swing = {};
    HitThisSwing.Reset();
    bWindowOpen = false;
    bSoundPlayed = false;
}

void UWeaponTraceComponent::UpdateGuardShape(const FTransform* ShieldMount)
{
    auto* Prop = bShield ? Shield.Get() : nullptr;
    if (!Attributes->IsGuarding() || !Prop || !Prop->GetStaticMesh())
    {
        GuardShape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return;
    }
    const FBox Bounds = Prop->GetStaticMesh()->GetBoundingBox();
    const FTransform BoxCenter(Bounds.GetCenter());
    if (bShield && ShieldMount)
    {
        // Follow the wrist from the authored mount without inheriting first-person presentation offsets.
        GuardShape->AttachToComponent(Prop->GetAttachParent(), FAttachmentTransformRules::SnapToTargetIncludingScale);
        GuardShape->SetRelativeTransform(BoxCenter * *ShieldMount);
    }
    else
    {
        GuardShape->AttachToComponent(Prop, FAttachmentTransformRules::SnapToTargetIncludingScale);
        GuardShape->SetRelativeTransform(BoxCenter);
    }
    GuardShape->SetBoxExtent(Bounds.GetExtent() + FVector(2.f));
    GuardShape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void UWeaponTraceComponent::TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Delta, TickType, TickFunction);
    if (!Attributes) return;
    if (Profile && Profile->bAlignBetweenHands && !Attributes->IsFrozen())
        AlignBetweenHands();
    if (!Animation || !Montage || !Profile || Attributes->IsFrozen()) return;
    if (!Animation->Montage_IsActive(Montage)) { CloseSwing(); return; }

    const float Position = Animation->Montage_GetPosition(Montage);
    if (Position <= LastPosition) return;
    const FTransform Current = Blade->GetComponentTransform();
    const float Start = FMath::Max(LastPosition, Swing.ContactStart);
    const float End = FMath::Min(Position, Swing.ContactEnd);
    bWindowOpen = Position >= Swing.ContactStart && Position <= Swing.ContactEnd;
    if (Start <= End)
    {
        if (!bSoundPlayed && Swing.SwingSound)
        {
            bSoundPlayed = true;
            UGameplayStatics::PlaySoundAtLocation(this, Swing.SwingSound, Blade->GetComponentLocation());
        }
        FTransform From, To;
        From.Blend(LastBlade, Current, (Start - LastPosition) / (Position - LastPosition));
        To.Blend(LastBlade, Current, (End - LastPosition) / (Position - LastPosition));
        SweepBlade(From, To);
    }
    LastBlade = Current;
    LastPosition = Position;
}

void UWeaponTraceComponent::AlignBetweenHands()
{
    const auto* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !Blade) return;
    const auto* Mesh = Character->GetMesh();
    const FTransform Wrist = Mesh->GetSocketTransform(TEXT("hand_r"));
    const FVector RightPalm = FMath::Lerp(Wrist.GetLocation(), Mesh->GetSocketLocation(TEXT("middle_01_r")), .6);
    const FVector LeftPalm = FMath::Lerp(Mesh->GetSocketLocation(TEXT("hand_l")),
        Mesh->GetSocketLocation(TEXT("middle_01_l")), .6);
    const FVector Axis = (LeftPalm - RightPalm).GetSafeNormal();
    if (Axis.IsNearlyZero()) return;
    // These pack meshes are longitudinal in Z. Fit their shaft to the original hand tracks before sampling the sweep.
    const FQuat Rotation = FRotationMatrix::MakeFromZY(Axis, Wrist.GetUnitAxis(EAxis::Y)).ToQuat();
    const FVector Pivot = RightPalm + Axis * Profile->Grip.GetLocation().Z;
    Blade->SetWorldTransform(FTransform(Rotation, Pivot, Profile->Grip.GetScale3D()));
}

void UWeaponTraceComponent::SweepBlade(const FTransform& Previous, const FTransform& Current)
{
    constexpr float Radius = 4.f;
    const FVector Base = Profile->BladeBaseLocal;
    const FVector Tip = Profile->BladeTipLocal;
    const float Length = FVector::Distance(Current.TransformPosition(Base), Current.TransformPosition(Tip));
    const int32 BladeSteps = FMath::Clamp(FMath::CeilToInt(Length / Radius), 1, 64);
    const float Arc = Previous.GetRotation().AngularDistance(Current.GetRotation())
        * FMath::Max(Base.Size(), Tip.Size()) * Current.GetScale3D().GetAbsMax();
    const float Travel = FVector::Distance(Previous.GetLocation(), Current.GetLocation()) + Arc;
    const int32 TimeSteps = FMath::Clamp(FMath::CeilToInt(Travel / Radius), 1, 64);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DarkerBladeSweep), false, GetOwner());
    FCollisionObjectQueryParams SolidGeometry;
    SolidGeometry.AddObjectTypesToQuery(ECC_WorldStatic);
    SolidGeometry.AddObjectTypesToQuery(ECC_WorldDynamic);
    TArray<FHitResult> Contacts, Hits;
    FTransform From = Previous;
    for (int32 Step = 1; Step <= TimeSteps; ++Step)
    {
        FTransform To;
        To.Blend(Previous, Current, static_cast<float>(Step) / TimeSteps);
        Contacts.Reset();
        for (int32 Sample = 0; Sample <= BladeSteps; ++Sample)
        {
            const FVector Local = FMath::Lerp(Base, Tip, static_cast<float>(Sample) / BladeSteps);
            const FVector Start = From.TransformPosition(Local);
            const FVector End = To.TransformPosition(Local);
            Hits.Reset();
            GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, CombatChannel, FCollisionShape::MakeSphere(Radius), Query);
            Contacts.Append(Hits);
            Hits.Reset();
            GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, SolidGeometry, FCollisionShape::MakeSphere(Radius), Query);
            for (FHitResult& Surface : Hits)
            {
                if (!Surface.GetComponent() || Surface.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
                Surface.bBlockingHit = true;
                Contacts.Add(Surface);
            }
        }
        SortContacts(Contacts);
        for (const FHitResult& Hit : Contacts)
        {
            if (Hit.bBlockingHit)
            {
                CloseSwing();
                return;
            }
            if (ResolveContact(Hit)) return;
        }
        From = To;
    }
}

bool UWeaponTraceComponent::ResolveContact(const FHitResult& Hit)
{
    if (!Attributes || !Attributes->HasCombatAuthority()) return false;
    AActor* Target = Hit.GetActor();
    if (!Target || HitThisSwing.Contains(Target)) return false;
    auto* Defense = Target->FindComponentByClass<UWeaponTraceComponent>();
    if (!Defense || !Defense->Attributes || Defense->Attributes->GetHP() <= 0.f) return false;
    UCombatAttributeComponent* TargetStats = Defense->Attributes;
    const bool bEffectivePvP = Attributes->IsPvPEnabled() && TargetStats->IsPvPEnabled();
    if (!UCombatAttributeComponent::CanDamageTarget(Attributes, TargetStats, bEffectivePvP)) return false;
    const bool bDefensiveProp = Hit.GetComponent() == Defense->GuardShape;
    if (bDefensiveProp)
    {
        const FVector ToAttacker = (GetOwner()->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
        if (!TargetStats->IsGuarding() || FVector::DotProduct(Target->GetActorForwardVector(), ToAttacker) < .35)
            return false;
    }
    HitThisSwing.Add(Target);
    const FVector SoundPosition = Hit.Location;
    auto Spec = Attributes->MakeAttackHit(Profile->Damage, Profile->PoiseDamage, DamageScale);
    Spec.bShieldContact = bDefensiveProp;
    Spec.bAllowPvP = bEffectivePvP;
    const bool bFinisher = bFinisherSwing || TargetStats->GetEvent() == EWeaponCombatEvent::GuardBroken;
    const auto Result = TargetStats->ApplyCombatHit(Spec);
    if (Result.bEvaded || Result.Event == EWeaponCombatEvent::None) return false;
    Attributes->OnAttackResolved(Result, bFinisher);
    if (Result.bBlocked)
    {
        if (Defense->Profile && Defense->Profile->BlockSound)
            UGameplayStatics::PlaySoundAtLocation(this, Defense->Profile->BlockSound, SoundPosition);
        UE_LOG(LogTemp, Display, TEXT("M3 blade deflected swing=%u %s -> %s chip=%.1f guard=%.1f broken=%d"),
            SwingId, *GetNameSafe(GetOwner()), *GetNameSafe(Target), Result.Damage, TargetStats->GetGuardPoise(),
            Result.Event == EWeaponCombatEvent::GuardBroken);
        CloseSwing();
        Attributes->Interrupt(EWeaponCombatEvent::Deflected, DeflectedSeconds);
        return true;
    }

    if (Profile->HitSound)
        UGameplayStatics::PlaySoundAtLocation(this, Profile->HitSound, SoundPosition);
    Attributes->Notify(EWeaponCombatEvent::InflictedHit);
    Attributes->Hitstop();
    TargetStats->Hitstop();
    UE_LOG(LogTemp, Display, TEXT("M3 blade hit %s -> %s HP=%.1f poise=%.1f, local hitstop=45ms"),
        *GetNameSafe(GetOwner()), *GetNameSafe(Target), TargetStats->GetHP(), TargetStats->GetPoise());
    return false;
}

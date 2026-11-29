#if WITH_DEV_AUTOMATION_TESTS
#include "CombatAttributeComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "WeaponTraceComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkerWeaponContactPriorityTest, "DarkerRun.M3.WeaponTraceContactPriority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDarkerWeaponContactPriorityTest::RunTest(const FString& Parameters)
{
    AActor* Defender = NewObject<AActor>();
    auto* GuardBox = NewObject<UBoxComponent>(Defender);
    auto* TorsoBox = NewObject<UBoxComponent>(Defender);
    auto* Blade = NewObject<UStaticMeshComponent>(Defender);
    auto* Shield = NewObject<UStaticMeshComponent>(Defender);
    auto* Attrs = NewObject<UCombatAttributeComponent>(Defender);
    auto* Trace = NewObject<UWeaponTraceComponent>(Defender);
    Defender->AddOwnedComponent(GuardBox);
    Defender->AddOwnedComponent(TorsoBox);
    Defender->AddOwnedComponent(Blade);
    Defender->AddOwnedComponent(Shield);
    Defender->AddOwnedComponent(Attrs);
    Defender->AddOwnedComponent(Trace);
    Trace->Configure(Blade, Shield, GuardBox, Attrs);

    auto MakeHit = [Defender](UPrimitiveComponent* Comp, float Time, bool bBlocking = false)
    {
        FHitResult Hit;
        Hit.HitObjectHandle = FActorInstanceHandle(Defender);
        Hit.Component = Comp;
        Hit.Time = Time;
        Hit.bBlockingHit = bBlocking;
        return Hit;
    };

    // Case 1: Shield contacted earlier than body -> shield must win.
    {
        TArray<FHitResult> Contacts = {MakeHit(TorsoBox, 0.40f), MakeHit(GuardBox, 0.25f)};
        UWeaponTraceComponent::SortContacts(Contacts);
        TestTrue(TEXT("Shield-first orders guard component first"), Trace->IsGuardComponent(Contacts[0].GetComponent()));
    }

    // Case 2: Body contacted earlier than shield -> body must win.
    {
        TArray<FHitResult> Contacts = {MakeHit(GuardBox, 0.50f), MakeHit(TorsoBox, 0.20f)};
        UWeaponTraceComponent::SortContacts(Contacts);
        TestEqual(TEXT("Body-first orders torso component first"), Contacts[0].GetComponent(), static_cast<UPrimitiveComponent*>(TorsoBox));
    }

    // Case 3: Exact same-instant overlap (torso listed before shield) -> shield MUST take priority.
    {
        TArray<FHitResult> Contacts = {MakeHit(TorsoBox, 0.30f), MakeHit(GuardBox, 0.30f)};
        UWeaponTraceComponent::SortContacts(Contacts);
        TestTrue(TEXT("Same-instant shield+body overlap prioritizes guard component"), Trace->IsGuardComponent(Contacts[0].GetComponent()));
    }

    // Case 4: Same-instant world blocking geometry still stops swing first.
    {
        TArray<FHitResult> Contacts = {MakeHit(TorsoBox, 0.30f), MakeHit(GuardBox, 0.30f), MakeHit(TorsoBox, 0.30f, true)};
        UWeaponTraceComponent::SortContacts(Contacts);
        TestTrue(TEXT("Same-instant blocking world hit remains top priority"), Contacts[0].bBlockingHit);
        TestTrue(TEXT("Shield still precedes body after blocking hit"), Trace->IsGuardComponent(Contacts[1].GetComponent()));
    }
    return true;
}
#endif

#include "StealPulse.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStealPulseTest,"T3.StealPulse.Lifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FStealPulseTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient court"),World)) return false;
    auto* Arena=World->SpawnActor<AActor>();
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    StealPulse::FPool Pool;
    StealPulse::Prepare(Pool,Arena,Sphere);
    auto Visible=[&] {
        int Num=0;
        for (auto& Shell:Pool) Num+=Shell->IsVisible();
        return Num;
    };
    TestEqual(TEXT("Four registered lenses"),Pool.Num(),StealPulse::Count);
    TestEqual(TEXT("No pre-roll"),Visible(),0);
    for (auto& Shell:Pool)
    {
        TestTrue(TEXT("Registered"),Shell->IsRegistered());
        TestNotNull(TEXT("Dynamic lens"),Cast<UMaterialInstanceDynamic>(Shell->GetMaterial(0)));
    }
    for (FName Hero:{FName("mina_takahashi"),FName("soraia_vance"),FName("saran_batbayar")})
    {
        FMatch M;
        FName Names[]={Hero,"val_kovacs","camille_laurent","dani_reyes","ji_yeon_park","amara_okafor"};
        M.Start(-1,119,Names,180,true,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(3);
        M.RelayReceiver=1;
        M.Ball=V2(0,0);
        M.Z=1.5f;
        M.ResolveStop(0);
        const float Beat=M.StopLeft;
        TestEqual(TEXT("No delayed canvas ghost"),M.After,0.f);
        int Peak=0, Last=0, Lines=0;
        const FVector Palm(2,0,1.5);
        for (int Frame=1;Frame<=36;++Frame)
        {
            M.StopLeft=Beat-Frame/60.f;
            StealPulse::FCanvasLines(M).Draw([&]{ ++Lines; });
            StealPulse::Present(Pool,M,Palm,FLinearColor::Blue);
            Peak=FMath::Max(Peak,Visible());
            if (Visible()) Last=Frame;
            for (const auto& Shell:Pool)
                if (Shell->IsVisible())
                    TestTrue(TEXT("Lens stays on transfer"),FMath::IsWithinInclusive(Shell->GetComponentLocation().X,0.,200.));
        }
        TestEqual(TEXT("Zero canvas line calls"),Lines,0);
        TestEqual(TEXT("All four waves overlap"),Peak,StealPulse::Count);
        TestTrue(TEXT("Ends inside timing window"),Last>=21 && Last<=33);
        TestEqual(TEXT("No residual wake"),Visible(),0);
        M.StopLeft=Beat-.18f;
        StealPulse::Present(Pool,M,Palm,FLinearColor::Red);
        TestTrue(TEXT("Reusable"),Visible()>0);
        M.StopLeft=0;
        StealPulse::Present(Pool,M,Palm,FLinearColor::Red);
        TestEqual(TEXT("Mid-pulse reset"),Visible(),0);
        StealPulse::FCanvasLines(M).Draw([&]{ ++Lines; });
        TestEqual(TEXT("Reset restores lines"),Lines,1);
    }
    TestFalse(TEXT("Block keeps its effect"),StealPulse::Enabled(3,TEXT("GateSwat")));
    World->DestroyWorld(false);
    return true;
}
#endif

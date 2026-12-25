#include "TakeoffRipple.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "StealPulse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPressureWaveTest,"T3.PressureWave.Trio",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPressureWaveTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!World) return false;
    TakeoffRipple::FPool Pool;
    TakeoffRipple::Prepare(Pool,World->SpawnActor<AActor>(),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    TestEqual(TEXT("Fixed wave and wake budget"),Pool.Num(),15);
    const FVector Ball(2,1,2.3);
    for (const FName Id:{FName("amara_okafor"),FName("freya_lindqvist"),FName("defne_aksoy"),
        FName("nadege_pierre_louis"),FName("camille_laurent"),FName("luana_ferraz"),FName("sina_taufa")})
    {
        FMatch M;
        const FName Names[]={Id,"mina_takahashi","val_kovacs","saran_batbayar","dani_reyes","soraia_vance"};
        M.Start(-1,119,Names,180,true,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        const auto& D=M.Data[0];
        auto Draw=[&](float Swish=-1.f)
        {
            TakeoffRipple::Present(Pool,M,Ball,FLinearColor::Blue,Swish,FVector(M.Rim(0),3.05));
            int Visible=0;
            for (auto& Part:Pool) if (Part->IsVisible()) ++Visible;
            return Visible;
        };
        TestEqual(TEXT("No carry effect"),Draw(),0);
        if (!D.UltimatePoints)
        {
            M.Stopper=0;
            M.StopBall=V2(Ball);
            M.StopZ=Ball.Z;
            M.StopLeft=D.CinemaBeatWallS-.16f;
            const int Count=Draw();
            TestTrue(Id.ToString(),Count>=3);
            if (Id=="amara_okafor") TestEqual(TEXT("Hollow clap only"),Count,3);
            for (int I=3;I<Pool.Num();++I)
                if (Pool[I]->IsVisible())
                    TestTrue(TEXT("Block wakes stay elongated"),Pool[I]->GetComponentScale().X>Pool[I]->GetComponentScale().Y);
            M.StopLeft=D.CinemaBeatWallS-.46f;
            TestEqual(TEXT("No residual burst"),Draw(),0);
        }
        else
        {
            M.Caller=0;
            M.Ultimate=true;
            M.Origin=V2(2,0);
            M.Goal=M.Rim(0);
            M.Duration=D.UltimateFlightS;
            M.Phase=Id=="sina_taufa" ? EPlay::Dunk : EPlay::Shot;
            M.Elapsed=.16f;
            if (Id=="luana_ferraz")
            {
                TestTrue(TEXT("Twin spin wakes"),Draw()>6);
                M.Elapsed=D.UltimateTiming.BallRelease-D.UltimateTellS+.16f;
            }
            TestEqual(Id.ToString()+TEXT(" three fronts"),Draw(),3);
            if (Id=="camille_laurent" || Id=="sina_taufa")
            {
                for (int I=0;I<3 && Pool.Num()>I;++I)
                {
                    const double T=(.16-.064*I)/.285;
                    const double R=1.15*TakeoffRipple::Radius(T)*(1.-.095*I);
                    TestTrue(TEXT("Identical jumper and dunk fronts"),
                        FMath::IsNearlyEqual(Pool[I]->GetComponentScale().X,R,.001));
                    TestTrue(TEXT("Raised crest clears court"),Pool[I]->GetComponentLocation().Z>
                        13.*Pool[I]->GetComponentScale().Z);
                }
            }
            if (Id=="camille_laurent")
            {
                M.Elapsed=D.UltimateApexReleaseS+.23f;
                TestTrue(TEXT("Arc compression"),Draw()>3);
                M.Ultimate=false;
                M.Phase=EPlay::Inbound;
                M.ScoredReset=true;
                TestEqual(TEXT("Swish"),Draw(.16f),3);
            }
        }
        M.Phase=EPlay::Final;
        TestEqual(TEXT("Clear on final"),Draw(),0);
    }
    World->DestroyWorld(false);
    return true;
}
#endif

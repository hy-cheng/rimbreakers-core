#include "roster/roster.h"
#include "Match.h"
#include "DunkFlight.h"
#include "fixture.h"

CORE_TEST(FTrafficGatherTest, "T3.HUD.TrafficGather")
bool FTrafficGatherTest::RunTest(const FString&)
{
    // Critic lay3 at the X edge. Hold X beyond the release, with help
    // shading the lane. Contact may change travel but never the clock.
    constexpr float Dt=1.f/60;
    FMatch M;
    M.Start(0,73,nullptr,180,false);
    RimRoster::Deal(M);
    M.ConfigureQuickMatch();
    M.Data[0]=M.Data[1]; // Mina remains a layup finisher in traffic.
    M.A[0].ForwardRig=M.A[1].ForwardRig;
    M.T.HandleBands.Reset(); // Time a completed gather, independent of self-loss.
    M.Live=1;
    M.Gain(0);
    for (int I:M.Players()) M.A[I].P={-6.,double(I)};
    auto& H=M.A[0];
    const V2 Start=M.Rim(0)-V2(3.1,0);
    H.P=Start;
    H.Face=V2(1,0);
    H.Velocity=V2(.3,0);
    auto& Help=M.A[M.First(1)];
    Help.P=Start+V2(.8,.4);
    Help.Face=-H.Face;
    FCommands C;
    C.Shoot=C.Turbo=true;
    C.Move=V2(.63,0);
    M.Act(0,C,Dt);
    if (!TestTrue(TEXT("X starts one step immediately"),H.LayTake=="Layup_R" &&
        H.Lay>0 && H.Hold==0 && H.ShotCue()==EShotCue::Layup)) return false;
    const float Span=H.LaySpan, Authored=M.MoveTiming(H.MoveClip).LayTime;
    C.Shoot=false;
    int Tick=1;
    while (M.Phase==EPlay::Carry && Tick<60)
    {
        TestTrue(TEXT("Meter tracks moving gather"),
            FMath::IsNearlyEqual(H.LayElapsed,Tick*Dt,.0001f) && H.ShotCue()==EShotCue::Layup);
        M.Act(0,C,Dt);
        ++Tick;
    }
    const float Seconds=Tick*Dt;
    const double Travel=V2::Distance(Start,H.P);
    UE_LOG(LogTemp,Display,TEXT("TRAFFIC_GATHER lay3 X-to-release=%.3fs displacement=%.3fm span=%.3fs"),
        Seconds,Travel,Span);
    TestTrue(TEXT("Contact does not stretch release"),M.Phase==EPlay::Shot && M.Scoop &&
        Span>0 && Span<=Authored+.0001f && Seconds>=Span-.0001f && Seconds<Span+Dt+.0001f);
    TestTrue(TEXT("Carries forward"),H.P.X>Start.X);
    return true;
}

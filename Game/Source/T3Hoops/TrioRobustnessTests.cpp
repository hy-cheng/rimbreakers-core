#include "Match.h"
#include "CourtCamera.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// Bug Fixer crash pass. Free-running CPU triples on three release fixture
// seeds, framed every tick by the Behind the Play rail as ACourtHUD feeds it
// (Broadcast is a fixed HUD basis with no FCourtCamera state), through the
// possession swings, earned Ultimates and timed overtime. Checks
// only robustness: finite state, valid slots, one final and no stuck match.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioRobustness,"T3.Trio.Robustness.BehindPlayAndOvertime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioRobustness::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    int OvertimeSeeds=0;
    for (int Seed:{119,13,404})
    {
        FMatch M;
        M.Start(-1,Seed,nullptr,180,false,FString(),3);
        M.ConfigureQuickMatch();
        if (!TestEqual(TEXT("Six athletes"),M.PlayerCount(),6)) continue;
        FCourtCamera View;
        View.TeamSize=3;
        View.Load(3);
        // Assign directly: SetMode would persist a user preference.
        View.Mode=ECourtCameraMode::BehindPlay;
        int Frames=0, Swings=0, Finals=0, Fires=0, LastTeam=M.Team;
        bool Bad=false;
        M.OnUltimateActivated.AddLambda([&](int32){ ++Fires; });
        auto Fail=[&](const TCHAR* What)
        {
            AddError(FString::Printf(TEXT("Seed %d frame %d id %d phase %d: %s"),Seed,Frames,M.Id,int(M.Phase),What));
            Bad=true;
        };
        // Allow extra time for multiple periods and stoppages.
        while (M.Phase!=EPlay::Final && Frames<60*900 && !Bad)
        {
            // Tie the score through the last regulation second so the horn
            // starts overtime unless a release is already in flight.
            if (!M.OT && M.Time>0 && M.Time<=1 && M.Phase!=EPlay::Shot && M.Phase!=EPlay::Dunk)
                M.Score[1]=M.Score[0];
            M.Step(Dt,{});
            ++Frames;
            TArray<FVector,TInlineAllocator<2>> Points;
            Points.Add(FVector(M.Ball,M.Z+.14));
            if (M.Phase==EPlay::Carry || M.Phase==EPlay::Tell || M.Phase==EPlay::Dunk)
                Points.Add(FVector(M.A[M.Owner].P,0));
            View.Frame(M,Dt,16./9,Points);
            if (!FMath::IsFinite(View.Eye.X) || !FMath::IsFinite(View.Eye.Y) || !FMath::IsFinite(View.Eye.Z) ||
                !FMath::IsFinite(View.Basis.Yaw) || !FMath::IsFinite(View.Pitch) ||
                !FMath::IsFinite(View.ClipPlane(Points)))
                Fail(TEXT("Behind the Play camera not finite"));
            if (!M.IsPlayer(M.Owner) || (M.Team!=0 && M.Team!=1)) Fail(TEXT("Invalid owner or team"));
            if (!FMath::IsFinite(M.Ball.X) || !FMath::IsFinite(M.Ball.Y) || !FMath::IsFinite(M.Z) ||
                M.Ball.Size()>60) Fail(TEXT("Ball left the world"));
            for (int I:M.Players())
                if (!FMath::IsFinite(M.A[I].P.X) || !FMath::IsFinite(M.A[I].P.Y) || M.A[I].P.Size()>60)
                    Fail(TEXT("Athlete left the world"));
            if (M.Team!=LastTeam) { ++Swings; LastTeam=M.Team; }
            if (M.Phase==EPlay::Final) ++Finals;
        }
        if (Bad) continue;
        OvertimeSeeds+=M.OT>0;
        TestTrue(FString::Printf(TEXT("Seed %d reaches one final"),Seed),M.Phase==EPlay::Final && Finals==1);
        TestTrue(FString::Printf(TEXT("Seed %d swings possession"),Seed),Swings>=10);
        TestTrue(FString::Printf(TEXT("Seed %d ends on a decided score"),Seed),M.Score[0]!=M.Score[1]);
        UE_LOG(LogTemp,Display,TEXT("TRIO ROBUST seed=%d frames=%d swings=%d ultimates=%d ot=%d score=%d-%d"),
            Seed,Frames,Swings,Fires,int(M.OT),M.Score[0],M.Score[1]);
    }
    TestTrue(TEXT("Overtime exercised"),OvertimeSeeds>0);
    return true;
}
#endif

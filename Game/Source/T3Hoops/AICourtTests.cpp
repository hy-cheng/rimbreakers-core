#include "AICourt.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAICourtTest, "T3.Policy.Court.Boundary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAICourtTest::RunTest(const FString&)
{
    constexpr int Size = 3;
    {
        FMatch M;
        M.Start(-1, 73, nullptr, 180, true, FString(), Size);
        M.Gain(0);
        M.Live = 1.f; // Act skips the opening tick, even after Gain.
        TestTrue(TEXT("Boundary trial uses live movement"), M.LivePlay());
        for (int I : {0, M.First(1)})
        for (V2 Out : {V2(1,0), V2(-1,0), V2(0,1), V2(0,-1)})
        {
            auto& P = M.A[I];
            const V2 Edge = M.Bound(Out * 100.);
            auto& Plan = M.Plans[I];
            Plan.Target = Out * 100.;
            Plan.Id = M.Id;
            Plan.Selected = M.Selected;
            Plan.Phase = M.Phase;
            Plan.Owner = M.Owner;
            P.P = Edge - Out * .3;
            M.Steer(I, 1.f/60);
            TestTrue(TEXT("Both teams aim inside the court"), Plan.Target.Equals(Edge-Out*M.T.Decision.ArrivalM,1.e-5));
            const V2 Along(-Out.Y, Out.X);
            for (float Dt : {1.f/30, 1.f/60, 1.f/120})
            {
                const V2 V = HoopsAI::CourtVelocity(M,I,Out*8.+Along,Dt);
                TestTrue(TEXT("Brake before line and preserve tangent"),
                    ((P.P + V*Dt - Plan.Target)|Out) <= 1.e-6 && (V|Along)==1.);
            }
            P.P = Edge;
            TestTrue(TEXT("Free recovery from the line"), HoopsAI::CourtVelocity(M,I,-Out,1.f/60)==-Out);
        }
        {
            auto Trial = M;
            Trial.Harness = true;
            auto& Audit = Trial.Audit;
            const int D = Trial.First(1);
            const V2 Edge = Trial.Bound({0.,100.});
            Trial.A[D].P = Edge;
            Trial.MoveBy(D,{0.,1.},1.);
            Audit.CourtSample(Trial,D,Trial.A[D].P,false);
            TestTrue(TEXT("Off-ball request clamped on line"), Audit.OffballBounds.Projected==1 &&
                Audit.OffballBounds.Samples==1 && Audit.OffballBounds.Line==1 && !Audit.OffballBounds.Exits);
            const V2 Outside = Edge + V2(0.,.001);
            Audit.CourtSample(Trial,D,Outside,false);
            Audit.CourtSample(Trial,0,Outside,false);
            Trial.Selected = 0;
            Audit.CourtSample(Trial,0,Outside,false);
            TestTrue(TEXT("Separate physical exits by control and role"), Audit.OffballBounds.Exits==1 &&
                Audit.HandlerBounds.Exits==1 && Audit.PadBounds.Exits==1);
        }
        // An inherited sprint can cross even with the stick released.
        auto& H = M.A[0];
        H.P = M.Bound({100.,100.}) - V2(.01,.01);
        H.Velocity = {4.,4.};
        const V2 Corner = H.P;
        FCommands Run;
        Run.Move = V2(1,1).GetSafeNormal();
        Run.Turbo = true;
        M.Act(0,Run,1.f/30);
        TestTrue(TEXT("CPU brakes and keeps possession without snapping"),
            M.Phase==EPlay::Carry && H.P==Corner && H.Velocity.IsNearlyZero());
        M.Selected=0;
        M.Cpu[0]=false;
        H.Velocity = {4.,4.};
        M.Act(0,Run,1.f/30);
        TestTrue(TEXT("Human crossing still turns the ball over"), M.Phase==EPlay::Inbound && M.Team==1);
    }
    return true;
}
#endif

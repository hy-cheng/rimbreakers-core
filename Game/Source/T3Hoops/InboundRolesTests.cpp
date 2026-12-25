#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioBoundaryRoles,"T3.Trio.Inbound.BoundaryRoles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioBoundaryRoles::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (int Lost:{0,1})
    for (int HumanSide:{0,1})
    for (bool Carrier:{false,true})
    {
        const int Award=1-Lost;
        FMatch M;
        M.Start(HumanSide,119,nullptr,180,false,FString(),3);
        const int I=M.First(Lost);
        M.Gain(I);
        M.Live=3;
        for (int J:M.Players()) M.A[J].Mark=-1;
        if (Carrier)
        {
            // Drive the human carrier through the line using the live crossing check.
            M.Selected=I;
            M.A[I].P=M.Bound({100.,100.})-V2(.01,.01);
            M.A[I].Velocity={4.,4.};
            FCommands Run;
            Run.Move=V2(1,1).GetSafeNormal();
            Run.Turbo=true;
            M.Act(I,Run,1.f/30);
        }
        else
        {
            M.Phase=EPlay::Loose;
            M.Origin=M.Goal=M.Ball={0.,M.T.Width*.5+.1};
            M.Duration=.3f;
            M.Last=I;
            M.Travel(Dt);
        }
        if (!TestTrue(TEXT("Whistle awards only the other side"),
            M.Phase==EPlay::Inbound && M.Team==Award && M.TeamOf(M.Owner)==Award &&
            M.TeamOf(M.PassReceiver)==Award && M.PassReceiver!=M.Owner &&
            M.TeamOf(M.Selected)==HumanSide && (HumanSide!=Award || M.Selected==M.PassReceiver))) return false;
        const int Catcher=M.PassReceiver;
        int Marks[FMatch::MaxPlayers]{};
        for (int D:M.TeamPlayers(Lost))
        {
            const int J=Marks[D]=M.A[D].Mark;
            if (!TestTrue(TEXT("Unique offensive matchup assigned at whistle"),
                M.TeamOf(J)==Award && M.A[J].Mark==D)) return false;
            const V2 Gap=M.Formation[D]-M.Formation[J];
            TestTrue(TEXT("Set up goal-side of the assigned attacker"),
                (Gap|(M.Rim(Award)-M.Formation[J]))>0 && Gap.Size()<=M.DefenseRules.LockSpotM+.001);
        }
        for (int Frame=0;Frame<600 && M.Phase==EPlay::Inbound;++Frame)
        {
            for (int D:M.TeamPlayers(Lost))
            {
                const auto& P=M.A[D];
                if (!TestTrue(TEXT("Defense holds its matchup in bounds through pickup and flight"),
                    M.Team==Award && M.TeamOf(M.Owner)==Award && P.Mark==Marks[D] &&
                    P.Route==(P.Mark==Catcher ? ERoute::Face : ERoute::Deny) && P.P==M.Bound(P.P))) return false;
            }
            M.Step(Dt,{});
        }
        TestTrue(TEXT("Only awarded receiver gains live possession"),
            M.Phase==EPlay::Carry && M.Owner==Catcher && M.Team==Award);
    }
    return true;
}
#endif

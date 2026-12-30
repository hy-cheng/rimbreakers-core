#include "Match.h"
#include "AICourt.h"
#include "fixture.h"

CORE_TEST(FTrioOutletChoice, "T3.Trio.Inbound.OutletChoice")
bool FTrioOutletChoice::RunTest(const FString&)
{
    constexpr float Tick=1.f/60;
    for (int Side:{0,1})
    for (bool Press:{false,true})
    for (bool Manual:{false,true})
    {
        FMatch M;
        M.Start(Side,119,nullptr,180,!Manual);
        M.ConfigureQuickMatch();
        const int First=M.First(Side), Wing=First+2, D=M.First(1-Side);
        const double Sign=Side ? -1. : 1.;
        M.Gain(First);
        M.Initiator=First;
        M.Ball={4*Sign,M.T.Width*.5+.1};
        if (!Manual && !Press)
        {
            // A defender knocks the ball out after the set has already died.
            const int Trip=M.Id;
            auto& Set=M.Audit.Set;
            Set.Trip=Trip;
            Set.Decided=true;
            Set.Exit=HoopsAI::FSetCall::Denied;
            Set.Previous[Side]=2;
            Set.Forced=1;
            Set.FreelanceBalance[Side]=3;
            M.Audit.Trio.Id=Trip;
            M.Audit.Trio.Screens=1;
            M.Audit.Trio.Passes=2;
            M.ScreenWait[Side]=1;
            M.Audit.Picks[Wing].Trip=Trip;
            M.Audit.Picks[Wing].User=First;
            M.Audit.RimCutter=Wing;
            M.A[Wing].Cut=1.f;
            M.A[Wing].Cool=M.A[Wing].Cut+M.T.Partner.CutCooldownS;
            M.Phase=EPlay::Loose;
            M.Last=D;
            M.Duration=.3f;
            M.Clock=3;
            M.Origin=M.Goal=M.Ball;
            M.Travel(Tick);
            TestTrue(TEXT("A retained inbound has a fresh clock but costs no possession"),
                M.Phase==EPlay::Inbound && M.Id==Trip && M.Team==Side && M.Clock==M.T.Possession);
            TestTrue(TEXT("Clear the old denial, routes and screen on the retained ball"),
                Set.Exit==HoopsAI::FSetCall::None && !Set.Decided && Set.Phase<0 &&
                !M.Audit.Trio.Screens && !M.Audit.Trio.Passes && !M.ScreenWait[Side] &&
                !M.Audit.Picks[Wing].Active(Trip) && M.Audit.RimCutter<0);
            TestTrue(TEXT("The cutter can take a new opening after the inbound"),
                !M.A[Wing].Cut && !M.A[Wing].Cool);
            TestTrue(TEXT("Keep the play history, call balance and fixture selection"),
                Set.Previous[Side]==2 && Set.FreelanceBalance[Side]==3 && Set.Forced==1);
        }
        else M.Restart(Side,true);
        auto Place=[&](int I,V2 At) {
            M.A[I].P=M.A[I].Prev=M.Formation[I]=At;
            M.A[I].Velocity={};
        };
        Place(M.Owner,M.Formation[M.Owner]);
        Place(First,{2.4*Sign,4.5});
        Place(Wing,{6.3*Sign,4.5});
        Place(D,{2.4*Sign,4.05});
        Place(D+1,{Sign,-2});
        Place(D+2,{Sign,-4});
        M.InboundRead.Press=Press;
        M.InboundRead.Wait=.75f;
        M.InboundRead.OutletGuard=D;
        M.InboundRead.PressSpare=D+2;
        M.Elapsed=M.PickupS;
        M.ResetAge=2;
        M.Ball=M.Origin=M.A[M.Owner].P;
        M.Z=M.T.InboundHeight;
        const auto Release=[&](FMatch& G,int To) {
            FCommands Call;
            Call.Pass=Manual;
            G.Step(Tick,Call);
            TestTrue(TEXT("Commit the chosen outlet at release"),
                G.Elapsed>G.PickupS && G.PassReceiver==To && (!Manual || G.Selected==To));
            for (int N=0;N<120 && G.Phase==EPlay::Inbound;++N) G.Step(Tick,{});
            TestTrue(TEXT("The same outlet catches the pass"),
                G.Phase==EPlay::Carry && G.Owner==To && G.Clock==G.T.Possession);
        };
        {
            FMatch Open=M;
            Release(Open,Manual ? First : Wing);
        }
        if (Manual)
        {
            FCommands Change;
            Change.Shoot=true;
            M.Step(Tick,Change);
            TestTrue(TEXT("X alone selects the other player without releasing"),
                M.PassReceiver==Wing && M.Selected==Wing && M.Elapsed==M.PickupS);
            Place(D,M.A[Wing].P-V2(0,.45));
            Release(M,Wing);
            continue;
        }
        {
            FMatch Cut=M;
            Cut.InboundRead.Primary={.45f,Cut.A[First].P};
            Cut.InboundRead.Wait=.1f;
            Cut.Step(Tick,{});
            TestTrue(TEXT("Give a committed primary cut time to clear"),
                Cut.PassReceiver==First && Cut.Elapsed==Cut.PickupS);
            Cut.InboundRead.Wait=.75f;
            Release(Cut,Wing);
        }
        {
            FMatch Settled=M;
            Settled.A[D].P=Settled.Formation[D]={Sign,-5};
            Release(Settled,First);
        }
        {
            FMatch Down=M;
            Down.A[Wing].Down=1;
            Release(Down,First);
        }
        {
            FMatch Script=M;
            Script.NextReceiver=First;
            Script.Restart(Side,true);
            TestTrue(TEXT("A preassigned receiver stays fixed"),Script.InboundRead.Fixed);
            Script.Elapsed=Script.PickupS;
            Script.InboundRead.Wait=.75f;
            Script.ResetAge=2;
            Release(Script,First);
        }
        Place(D+1,(M.A[Wing].P+M.Origin)*.5);
        Release(M,First);
    }
    return passed;
}

CORE_TEST(FTrioBoundaryRoles, "T3.Trio.Inbound.BoundaryRoles")
bool FTrioBoundaryRoles::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (int Lost:{0,1})
    for (int HumanSide:{0,1})
    for (bool Carrier:{false,true})
    {
        const int Award=1-Lost;
        FMatch M;
        M.Start(HumanSide,119,nullptr,180,false);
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
            M.Act(I,Run,Dt);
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
            const V2 Spot=M.Formation[J], ToRim=M.Rim(Award)-Spot;
            // The inbounder starts beyond the line. The guard must stay
            // inside even when that makes the separation exceed LockSpotM.
            const V2 Goal=HoopsAI::CourtTarget(M,Spot+ToRim.GetSafeNormal()*M.DefenseRules.LockSpotM);
            TestTrue(TEXT("Set up in bounds and goal-side of the assigned attacker"),
                ((M.Formation[D]-Spot)|ToRim)>0 && M.Formation[D].Equals(Goal,.001));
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
            FCommands Call;
            Call.Pass=M.HumanControlled(Catcher) && !M.InboundRead.Called;
            M.Step(Dt,Call);
        }
        TestTrue(TEXT("Only awarded receiver gains live possession"),
            M.Phase==EPlay::Carry && M.Owner==Catcher && M.Team==Award);
    }
    return true;
}

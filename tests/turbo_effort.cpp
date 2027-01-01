#include "AITurbo.h"
#include "AITravel.h"
#include "LatePress.h"
#include "fixture.h"

namespace
{
constexpr float Tick=1.f/60;
void Setup(FMatch& M,int Side)
{
    M.Start(-1,119,nullptr,300,true);
    M.Gain(M.First(Side));
    M.Live=4;
    M.Clock=12;
    for (int I:M.Players())
    {
        auto& P=M.A[I];
        P.Cancel();
        P.Mark=(I+3)%6;
        P.P=P.Prev={0.,double(I)-3};
        P.Velocity={};
        P.Face={1,0};
        P.Fuel=P.TurboLimit=90;
        auto& Plan=M.Plans[I];
        Plan.Id=M.Id;
        Plan.Owner=M.Owner;
        Plan.Phase=EPlay::Carry;
    }
}
FCommands Step(FMatch& M,int I,bool Press=true)
{
    FCommands C;
    C.Move={1,0};
    C.Turbo=Press;
    M.CommitSprint(I,C,Tick);
    return C;
}
}

CORE_TEST(EffortDefaults,"Core.Turbo.Effort")
bool EffortDefaults::RunTest(const FString&)
{
    using HoopsAI::Turbo::Reserve;
    for (int Side:{0,1})
    {
        FMatch M;
        Setup(M,Side);
        const int I=M.First(Side)+1,J=M.First(1-Side)+1;
        auto& Style=M.Data[I].Style;
        TestTrue(TEXT("Old rosters are neutral on both ends"),Style.OffensiveEffort==70 && Style.DefensiveEffort==70);
        TestEqual(TEXT("Balanced protects the last third"),Reserve(M,I),30,.001);
        TestEqual(TEXT("Balanced applies to both teams"),Reserve(M,J),30,.001);
        M.TurboFocus[Side]=ETurboFocus::Offense;
        TestEqual(TEXT("Priority allows the full meter"),Reserve(M,I),0,.001);
        TestEqual(TEXT("Opponent stays balanced"),Reserve(M,J),30,.001);
        M.TurboFocus[Side]=ETurboFocus::Defense;
        TestEqual(TEXT("Saving for defense"),Reserve(M,I),60,.001);
        M.TurboFocus[Side]=ETurboFocus::Balanced;
        M.A[I].Fuel=65;
        Style.OffensiveEffort=35;
        Style.DefensiveEffort=95;
        TestFalse(TEXT("Low offensive effort passes on this sprint"),Step(M,I).Turbo);
        Style.OffensiveEffort=95;
        TestTrue(TEXT("An energetic attacker accepts the same request"),Step(M,I).Turbo);
        M.A[I].SprintCommit=0;
        M.Team=1-Side;
        M.Owner=M.First(M.Team);
        TestTrue(TEXT("Defensive effort applies after possession changes"),Reserve(M,I)<10);
        Style.DefensiveEffort=35;
        TestEqual(TEXT("Willingness is independent on defense"),Reserve(M,I),60,.001);
        M.TurboFocus[Side]=ETurboFocus::Offense;
        Style.DefensiveEffort=70;
        TestEqual(TEXT("Saving for offense"),Reserve(M,I),60,.001);
        TestEqual(TEXT("No refund on possession change"),M.A[I].Fuel,65,.001);
        M.A[I].TurboLimit=120;
        TestEqual(TEXT("Reserve scales with actual stamina"),Reserve(M,I),80,.001);
        M.Start(-1,119,nullptr,300,true);
        TestTrue(TEXT("No focus leaks into another game"),M.TurboFocus[Side]==ETurboFocus::Balanced);
    }
    return true;
}

CORE_TEST(EffortSprint,"Core.Turbo.Commitment")
bool EffortSprint::RunTest(const FString&)
{
    for (int Side:{0,1})
    {
        FMatch M;
        Setup(M,Side);
        const int I=M.First(1-Side)+1;
        auto& P=M.A[I];
        M.TurboFocus[1-Side]=ETurboFocus::Offense;
        M.Plans[I].Urgent=true;
        P.Route=ERoute::Recover;
        P.Fuel=81;
        TestFalse(TEXT("An ordinary recovery must also cover the first step"),Step(M,I).Turbo);
        P.Stance=Tick;
        TestFalse(TEXT("Opening out of a slide checks the very first paid tick"),Step(M,I).Turbo);
        P.Stance=0;
        P.Velocity={-4,0};
        TestFalse(TEXT("Braking can enable the burst after a paid turn"),Step(M,I).Turbo);
        P.Velocity={};
        TestEqual(TEXT("Declining a request incurs no cooldown"),P.SprintCommit,0,0);
        P.Fuel=85;
        M.SeatRules[I].SprintCostScale=1.3f;
        TestFalse(TEXT("More expensive gear is priced before takeoff"),Step(M,I).Turbo);
        M.SeatRules[I].SprintCostScale=1;
        for(int T=0;T<60;++T)
        {
            auto C=Step(M,I,T==0);
            TestTrue(TEXT("Keep the one second burst on tactical re-reads"),C.Turbo);
            M.Act(I,C,Tick);
            M.Live+=Tick;
        }
        TestTrue(TEXT("The actual sprint leaves the protected reserve"),P.Fuel>=60 && P.Fuel<65);
        for(int T=0;T<20 && P.SprintCommit>0;++T)
        {
            auto C=Step(M,I);
            M.Act(I,C,Tick);
            M.Live+=Tick;
        }
        TestTrue(TEXT("Stop before a stride would overdraw the reserve"),P.Fuel>=60 && P.Fuel<60.5f && P.SprintCommit<0);
        P.Mark=M.Owner;
        TestFalse(TEXT("A change of role cannot skip cooldown"),Step(M,I).Turbo);
        M.Selected=I;
        M.Human=1-Side;
        P.Fuel=12;
        TestTrue(TEXT("Direct control ignores AI budgets and latches"),Step(M,I).Turbo && P.SprintCommit==0);
    }
    return true;
}

CORE_TEST(EffortExceptions,"Core.Turbo.Threats")
bool EffortExceptions::RunTest(const FString&)
{
    for (int Side:{0,1})
    {
        FMatch M;
        Setup(M,Side);
        const int D=M.First(1-Side),J=D+1,I=M.Owner;
        M.TurboFocus[1-Side]=ETurboFocus::Offense;
        M.TurboFocus[Side]=ETurboFocus::Defense;
        for (int K:M.Players()) M.A[K].Fuel=25;
        TestTrue(TEXT("On-ball defender can spend"),Step(M,D).Turbo);
        M.A[D].SprintCommit=0;
        auto& Call=M.Audit.Trio;
        Call.Id=M.Id;
        Call.Retreating=true;
        Call.Stopper=J;
        TestFalse(TEXT("Old matchup cannot spend after the rotation"),Step(M,D).Turbo);
        TestTrue(TEXT("The actual stopper has the ball"),Step(M,J).Turbo);
        M.A[J].SprintCommit=0;
        Call.Retreating=false;
        M.A[J].Route=ERoute::Closeout;
        auto& Plan=M.Plans[J];
        Plan.Urgent=Plan.Palm=true;
        TestFalse(TEXT("An ordinary hands-up rotation is not a shot"),Step(M,J).Turbo);
        Plan.ChaseShot=true;
        TestTrue(TEXT("Close on a live shot"),Step(M,J).Turbo);
        M.A[J].SprintCommit=0;
        Plan.ChaseShot=false;
        Plan.ContestRun=true;
        TestTrue(TEXT("A helper can close a real shot without attempting a block"),Step(M,J).Turbo);
        M.A[J].SprintCommit=0;
        Plan.ContestRun=false;
        Call.PaintGuard=J;
        TestTrue(TEXT("The rotating paint guard can arrive before switching marks"),Step(M,J).Turbo);
        M.A[J].SprintCommit=0;
        Call.PaintGuard=-1;
        Call.PaintRunner=J;
        TestTrue(TEXT("Always try to save an uncovered rim"),Step(M,J).Turbo);
        M.A[J].SprintCommit=0;
        Call.Id--;
        TestFalse(TEXT("An old rotation cannot waive the reserve"),Step(M,J).Turbo);
        auto& Attack=M.Plans[I];
        Attack.Target=M.Rim(Side);
        Attack.Urgent=Attack.Run=true;
        Attack.RimFuel=1;
        TestFalse(TEXT("Ordinary bring-up conserves for defense"),Step(M,I).Turbo);
        Attack.AdvantageUntil=M.Live+.5f;
        TestTrue(TEXT("Take an earned driving lane"),Step(M,I).Turbo);
        M.Phase=EPlay::Pass;
        M.PassReceiver=I+1;
        TestTrue(TEXT("Run down the accepted pass"),Step(M,I+1).Turbo);
        TestFalse(TEXT("The spacer keeps the reserve"),Step(M,I+2).Turbo);
        M.Phase=EPlay::Dunk;
        FCommands Chase;
        Chase.Move={1,0};
        Chase.Turbo=true;
        M.CommitSprint(J,Chase,Tick,J);
        TestTrue(TEXT("The selected dunk challenger needs no previous rotation"),Chase.Turbo);

        Setup(M,Side);
        M.Time=12;
        M.Score[Side]=2;
        M.TurboFocus[1-Side]=ETurboFocus::Offense;
        const V2 In=M.Rim(Side).GetSafeNormal();
        M.A[I].P=M.Ball=-In*8.;
        for (int K=0;K<3;++K)
        {
            M.A[D+K].Fuel=25;
            M.A[D+K].P=M.Ball+In*(3.+K);
            M.Data[D+K].Pace=40+K*20;
        }
        const FLatePress Press(M);
        TestEqual(TEXT("Press hands the ball to the faster defender"),Press.Point,J);
        for (int K:{D,J})
        {
            FCommands C;
            Press.Apply(M,K,C);
            TestTrue(TEXT("Press requested a sprint"),C.Turbo);
            M.CommitSprint(K,C,Tick,Press.Point);
            TestTrue(TEXT("Only the new point can spend the reserve"),C.Turbo==(K==J));
        }
    }
    return true;
}

CORE_TEST(EffortGather,"Core.Turbo.Gather")
bool EffortGather::RunTest(const FString&)
{
    // Reproduce the last approach step on both ends. A launch that was
    // priced at pickup must not be lost when its timer or speed changes.
    for (int Side:{0,1})
    for (int Mode:{0,1,2,3,4,5})
    {
        FMatch M;
        Setup(M,Side);
        M.ConfigureQuickMatch();
        M.FirstStepEnabled=Mode!=0;
        const int I=M.Owner;
        const auto Down=M.Rim(Side).GetSafeNormal();
        for (int J:M.Players()) M.A[J].P=M.A[J].Prev=V2((J-2)*1.5,6.);
        auto& P=M.A[I];
        P.P=P.Prev=M.Ball=M.Rim(Side)-Down*5.15;
        P.Velocity=P.RunIn=Down*(Mode==2 ? 3.9 : 1.6);
        P.Face=Down;
        P.MidDrive=EMidDrive::Contact;
        P.Finish=EFinish::Lay;
        P.Sprinting=Mode==2;
        P.LaunchAt=M.Live-(Mode==2 ? .28f : 2.f);
        const float Age=Mode==2 ? M.Live-P.LaunchAt : 0.f;
        if (Mode==3) P.Fuel=1;
        if (Mode>=4)
        {
            // Barely enough for the base sprint, short of the extra launch
            // cost unless this seat has a reduction.
            P.Fuel=M.LeadSeconds(I,P.MidDrive,5.15f)*M.T.SprintCost+.01f;
            if (Mode==5)
            {
                M.SeatRules[I].SprintMode=2;
                M.SeatRules[I].SprintPower=.25f;
                M.SeatRules[I].SprintCostScale=.9f;
            }
        }
        const bool PaidRun=Mode!=3 && Mode!=4;
        const float Fuel=P.Fuel;
        M.StartLay(I,FMatch::DriveProfile(P.MidDrive),false);
        const float Lead=P.LeadEnd(M.MoveTiming(P.MoveClip));
        TestTrue(TEXT("Select an affordable approach"),Lead>.3f && P.LeadTurbo==PaidRun);
        const double Cap=M.Speed(I,P.LeadTurbo);
        const V2 Origin=P.P;
        double Overshoot=0, Slowest=100;
        for (int K=0;K<120 && P.LayElapsed<Lead;++K)
        {
            const auto Before=P.P;
            P.Prev=Before;
            M.AdvanceLay(I,false,Tick);
            const double Step=(P.P-Before)|Down;
            // On a split frame the authored layup can already be moving
            // faster than a jog. Bound each part by its own travel budget.
            const double Plant=P.TravelM*P.GroundRate/
                (M.MoveTiming(P.MoveClip).LayTime-(Lead-P.LeadS)*P.GroundRate);
            const double Limit=P.LayElapsed<=Lead ? Cap : FMath::Max(Cap,Plant);
            Overshoot=FMath::Max(Overshoot,Step/Tick-Limit);
            Slowest=FMath::Min(Slowest,Step/Tick);
            M.Live+=Tick;
        }
        TestTrue(TEXT("Arrive at the gather without a warp or a stop"),P.LayElapsed>=Lead &&
            Overshoot<.01 && Slowest>1.5);
        TestTrue(TEXT("Reach the paid handoff location"),((P.P-Origin)|Down)>=P.LeadM-.001);
        const double Paid=!PaidRun ? 0. : Mode==0 ? Lead : FirstStep::Cost(Age,Lead);
        TestEqual(TEXT("Spend the actual base and remaining launch cost once"),Fuel-P.Fuel,
            Paid*M.T.SprintCost*(Mode==5 ? .75*.9 : 1.),.001);
    }
    return true;
}

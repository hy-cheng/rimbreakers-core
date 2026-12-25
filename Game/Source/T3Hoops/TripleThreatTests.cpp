#include "TripleThreat.h"
#include "Match.h"
#include "AIAdvantage.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Logging/LogScopedVerbosityOverride.h"

namespace TripleThreatTests
{
using namespace TripleThreat;
constexpr float Tick=1.f/60;

static void Catch(FMatch& M,int N)
{
    M.Start(-1,119,nullptr,180,true,FString(),N);
    M.Gain(1);
    M.Phase=EPlay::Pass;
    M.Gain(0);
    M.Live=6;
    M.Clock=14;
    M.Transition=-1;
    const V2 In=M.Rim(0).GetSafeNormal();
    for (int K:M.Players())
    {
        auto& P=M.A[K];
        P.P=V2(-4,K<N ? 5 : -5);
        P.Mark=(K+N)%M.PlayerCount();
        P.Velocity={};
        P.Fuel=M.T.MaxTurbo;
        P.Route=ERoute::Space;
    }
    auto& H=M.A[0];
    H.P=M.Rim(0)-In*6.;
    H.Face=In;
    M.A[N].P=H.P+In*1.2;
    M.A[N].Face=-In;
    M.Data[0].Handle=M.Data[0].Range=90;
    M.Data[N].Steal=65;
    M.ThreatRules.HighUse=1;
    M.ThreatState.Mark=N;
}

// Use the real roll and motion clocks with finite forced odds. No seed search.
static void Odds(FMatch& M,bool Win)
{
    M.T.BreakBasePct=Win ? 100 : 0;
    M.T.HandleMinusGuardScale=0;
    M.T.BreakMaxPct=100;
    M.ThreatRules.FakeQuality=1;
    M.ThreatRules.ChainChance=0;
}

static void Begin(FMatch& M,EMove Move)
{
    auto& S=M.ThreatState;
    S.Move=Move;
    S.Fakes=1;
    S.InitialGap=1.2f;
    if (Move==EMove::Pump) M.PumpFake(0,true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTReactions,"T3.TripleThreat.Reactions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTTReactions::RunTest(const FString&)
{
    for (int N:{2,3})
    for (EMove Move:{EMove::Pump,EMove::Jab})
    for (bool Win:{false,true})
    {
        FMatch M;
        Catch(M,N);
        M.Selected=N; // A live human defender uses exactly the same reaction.
        Odds(M,Win);
        Begin(M,Move);
        auto& S=M.ThreatState;
        auto& Q=M.A[N];
        FCommands C;
        for (int K=0;K<60 && !S.Rolled;++K) Resolve(M,0,C,Tick);
        TestTrue(TEXT("One reaction roll at the sell"),S.Rolled && S.Bit==Win);
        TestTrue(TEXT("Sell uses the fake clock, not the entire crossover"),S.Age<.4f);
        TestTrue(TEXT("Bite is shared with Advantage"),HoopsAI::Advantage(M,0).Beaten==Win);
        TestTrue(TEXT("No prior dribble"),!M.A[0].DeadDribble && !M.A[0].CrossAge);
        if (Win)
        {
            TestTrue(TEXT("Recoverable bite"),Q.Broken && Q.Lock>=.35f && Q.Lock<=.601f);
            TestTrue(TEXT("Pump lunges and jab leans"),(Q.Bite.Lunge>0)==(Move==EMove::Pump));
        }
        const float StartFuel=M.A[0].Fuel;
        int Reads=0;
        while (S.Holding() && Reads++<12)
        {
            M.AdvanceBite(N,Tick,{});
            Resolve(M,0,C,Tick);
        }
        TestTrue(TEXT("Immediate counter"),Reads<=12 && S.Move==(Win ? EMove::BlowBy : EMove::Retreat));
        TestTrue(TEXT("Attack or retreat direction"),((C.Move|M.A[0].Face)>0)==Win);
        TestTrue(TEXT("Only the burst calls for turbo"),C.Turbo==Win);
        const V2 Start=M.A[0].P;
        for (int K=0;K<22;++K)
        {
            M.Act(0,C,Tick);
            if (!K) TestTrue(TEXT("First step spends sprint cost once"),FMath::IsNearlyEqual(
                M.A[0].Fuel,StartFuel-(Win ? M.T.SprintCost*Tick : 0.f)));
            M.Act(N,{},Tick);
            Resolve(M,0,C,Tick);
        }
        TestTrue(TEXT("Physical separation with possession"),M.Owner==0 &&
            ((M.A[0].P-Start)|M.A[0].Face)*(Win ? 1 : -1)>.2 && !Q.Bowl.StumbleSpan);
        // A recovering jab defender stays farther up court than a lunging
        // defender. Give the runner the remaining drive to clear that gap.
        if (Win)
        {
            for (int K=22; K*Tick<M.ThreatRules.DriveS && !S.Past && S.Move==EMove::BlowBy; ++K)
            {
                M.Act(0,C,Tick);
                M.Act(N,{},Tick);
                Resolve(M,0,C,Tick);
            }
            TestTrue(TEXT("Past the bitten defender inside the drive"),S.Past &&
                M.Owner==0 && ((M.A[0].P-Q.P)|(M.Rim(M.Team)-M.A[0].P))>0 && !Q.Bowl.StumbleSpan);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTExits,"T3.TripleThreat.Exits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTTExits::RunTest(const FString&)
{
    for (int N:{2,3})
    {
        FMatch M;
        Catch(M,N);
        FCommands C;
        auto& H=M.A[0];
        auto& Q=M.A[N];
        auto& S=M.ThreatState;
        M.LocalTeams=true;
        M.Cpu[0]=false;
        C.Pass=true;
        TestTrue(TEXT("Local human command untouched"),!Resolve(M,0,C,Tick) && C.Pass);
        M.LocalTeams=false;
        TestFalse(TEXT("No re-entry after eligibility closes"),Resolve(M,0,C,Tick));
        Catch(M,N);
        TestTrue(TEXT("Guarded catch settles"),Resolve(M,0,C,Tick) && S.Move==EMove::Settle && !C.Pass);
        TestTrue(TEXT("Ball can still be poked on receipt"),M.Window(0,0));
        TestFalse(TEXT("Do not forecast a strip after securing the ball"),M.Window(0,M.ThreatRules.SettleS));
        M.Travel(Tick);
        TestEqual(TEXT("Held at hip"),M.Z,1.f);
        Begin(M,EMove::Jab);
        Q.P+=H.Face;
        Resolve(M,0,C,Tick);
        TestTrue(TEXT("Shoot the sag immediately"),C.Shoot && M.Plans[0].Hold>=M.T.ReadTime);
        M.Act(0,C,Tick);
        TestTrue(TEXT("Normal shot gather"),H.Hold>0);
        Catch(M,N);
        Odds(M,true);
        Begin(M,EMove::Pump);
        M.A[N+1].Route=ERoute::Help;
        M.A[N+1].Mark=1;
        M.Audit.Help.Id=M.Id;
        M.Audit.Help.Handler=0;
        M.Audit.Help.Point=N;
        M.Audit.Help.Until=M.Live+1;
        M.Audit.Help.Vacated=1;
        M.Audit.Help.Helper=N+1;
        for (int K=0;K<60 && S.Holding();++K) Resolve(M,0,C,Tick);
        TestTrue(TEXT("Kick to vacated slot"),C.Pass && C.PassTarget==1);
        Catch(M,N);
        Odds(M,true);
        Begin(M,EMove::Pump);
        M.A[N+1].P=M.Rim(0);
        M.Data[0].Range=100;
        M.Clock=M.T.Shot.DesperationBelowS;
        const V2 Feet=H.P;
        for (int K=0;K<60 && S.Holding();++K) Resolve(M,0,C,Tick);
        TestTrue(TEXT("Pump bite with no time for a drive shoots at once"),C.Shoot && C.Move.IsNearlyZero());
        M.Act(0,C,Tick);
        TestTrue(TEXT("Standard jumper from the same feet"),H.P==Feet && H.Hold>0 && H.Finish==EFinish::Jumper);
        Catch(M,N);
        Odds(M,true);
        Begin(M,EMove::Jab);
        for (int K=0;K<60 && !S.Bit;++K) Resolve(M,0,C,Tick);
        H.Fuel=0;
        TestTrue(TEXT("Empty tank still attacks with a rip"),Choose(M,0,C)==EMove::Rip);
        H.Fuel=M.T.SprintCost*M.ThreatRules.ShoulderS;
        TestTrue(TEXT("One turbo step is enough after the bite"),Choose(M,0,C)==EMove::BlowBy);
        H.Fuel=M.T.MaxTurbo;
        for (int K=0;K<90;++K) M.AdvanceBite(N,Tick,{});
        Q.P=H.P+H.Face*(M.T.Gap+.01);
        Q.Stance=Q.Plant=M.T.PlantTime;
        Resolve(M,0,C,1.f);
        TestTrue(TEXT("Missed window is a normal rip"),S.Move==EMove::Rip && !C.Turbo);
        M.Data[0].Power=M.Data[N].Power;
        M.Sweep(0,H.Face*.2,Tick);
        TestTrue(TEXT("Recovered mark contests the rip"),Q.Bowl.Resolved && !Q.Bowl.StumbleSpan && M.Owner==0);
        Catch(M,N);
        Odds(M,false);
        M.ThreatRules.ChainChance=1;
        Begin(M,EMove::Jab);
        for (int K=0;K<60 && S.Move==EMove::Jab;++K) Resolve(M,0,C,Tick);
        TestTrue(TEXT("Miss can chain into pump"),S.Move==EMove::Pump && S.Fakes==2);
        for (int K=0;K<60 && S.Holding();++K) Resolve(M,0,C,Tick);
        TestTrue(TEXT("Two misses reset"),S.Move==EMove::Retreat);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTBiteMath,"T3.TripleThreat.BiteMath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTTBiteMath::RunTest(const FString&)
{
    for (int N:{2,3})
    {
        FMatch M;
        Catch(M,N);
        const float Quality=M.ThreatRules.FakeQuality;
        const float Base=M.BreakChance(0,N,false,Quality);
        TestTrue(TEXT("Elite vs average"),Base>=35 && Base<=55);
        TestTrue(TEXT("Same mark learns"),M.BreakChance(0,N,true,Quality)<Base);

        // Compare the same catch across a single uninterrupted sequence of
        // real rolls. Keep these trials separate from live match telemetry.
        M.Harness=false;
        const auto Handler=M.A[0], Defender=M.A[N];
        constexpr int Trials=512;
        for (int Guard:{65,95})
        for (EMove Move:{EMove::Jab,EMove::Pump})
        {
            int Bites=0;
            for (int K=0;K<Trials;++K)
            {
                LOG_SCOPE_VERBOSITY_OVERRIDE(LogTemp,ELogVerbosity::Warning);
                M.A[0]=Handler;
                M.A[N]=Defender;
                M.Data[N].Steal=Guard;
                if (Guard==95) M.A[N].Stance=M.T.PlantTime;
                M.ThreatState={};
                M.ThreatState.Mark=N;
                Begin(M,Move);
                FCommands C;
                for (int Step=0;Step<30 && !M.ThreatState.Rolled;++Step)
                    Resolve(M,0,C,Tick);
                if (!TestTrue(TEXT("Trial reached the sell"),M.ThreatState.Rolled)) return false;
                Bites+=M.ThreatState.Bit;
            }
            UE_LOG(LogTemp,Display,TEXT("TT trials size=%d guard=%d move=%s bitten=%d/%d"),
                N,Guard,Move==EMove::Jab ? TEXT("Jab") : TEXT("Pump"),Bites,Trials);
            TestTrue(TEXT("Elite fake succeeds sometimes against an average guard, rarely against discipline"),
                Guard==65 ? Bites>=Trials*.35 && Bites<=Trials*.55 : Bites<Trials*.15);
        }
        M.A[0]=Handler;
        M.A[N]=Defender;
        M.Data[N].Steal=95;
        M.A[N].Stance=M.T.PlantTime;
        const float Disciplined=M.BreakChance(0,N,false,Quality);
        TestTrue(TEXT("Disciplined defender stays home"),Disciplined<Base*.35f);
        M.A[N].Fuel=0;
        TestTrue(TEXT("Fatigue reduces discipline"),M.BreakChance(0,N,false,Quality)>Disciplined);
        TestTrue(TEXT("Real shooter"),Threat(M,0)>.95f);
        M.A[0].P={};
        TestTrue(TEXT("Range is local to the spot"),Threat(M,0)<.1f);
        M.Data[0].Range=40;
        M.A[0].P=M.Rim(0)*.5;
        TestEqual(TEXT("Non-shooter cannot sell a jump"),M.BreakChance(0,N,false,Quality*Threat(M,0)),0.f);
    }
    return true;
}
}
#endif

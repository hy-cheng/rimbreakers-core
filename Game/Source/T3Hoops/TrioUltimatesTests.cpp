#include "roster/roster.h"
#include "TrioUltimates.h"
#include "Match.h"

#include "fixture.h"

namespace TrioUltimateTests
{
constexpr float Frame=1.f/60;
struct FCase
{
    const TCHAR* Test;
    const TCHAR* Hero;
    double Distance;
};
static const FCase Cases[]={
    {TEXT("CircuitBreaker"),TEXT("val_kovacs"),5},
    {TEXT("OrbitalThree"),TEXT("camille_laurent"),7},
    {TEXT("DoubleTake"),TEXT("dani_reyes"),4},
    {TEXT("VanishingAct"),TEXT("ji_yeon_park"),3},
    {TEXT("NoFlyZone"),TEXT("amara_okafor"),2.5},
    {TEXT("ShortCircuit"),TEXT("mina_takahashi"),4},
    {TEXT("DeadAngle"),TEXT("soraia_vance"),9},
    {TEXT("IronGate"),TEXT("freya_lindqvist"),4},
    {TEXT("Landslide"),TEXT("sina_taufa"),3},
    {TEXT("Spotlight"),TEXT("ishani_menon"),5.5},
    {TEXT("DoubleExposure"),TEXT("luana_ferraz"),3},
    {TEXT("LightsOut"),TEXT("tala_dizon"),5.95},
    {TEXT("TotalEclipse"),TEXT("defne_aksoy"),5},
    {TEXT("RaptorDive"),TEXT("nadege_pierre_louis"),4},
    {TEXT("SixWalls"),TEXT("saran_batbayar"),4},
    {TEXT("PickSix"),TEXT("nour_el_sayed"),0}
};

// Rotate a real kit through every slot. Mirror only the court, never the indices.
static void Stage(FMatch& M,int Size,int Caster,const FCase& Case)
{
    FName Names[FMatch::MaxPlayers];
    int Next=0;
    for (int J=0;J<2*Size;++J)
    {
        if (FName(Cases[Next].Hero)==FName(Case.Hero)) ++Next;
        Names[J]=J==Caster ? FName(Case.Hero) : FName(Cases[Next++].Hero);
    }
    M.Start(-1,119,Names,180,true);
    RimRoster::Deal(M);
    M.ConfigureQuickMatch();
    const auto& D=M.Data[Caster];
    const FString& K=D.UltimatePrimary;
    const int H=D.UltimatePoints ? Caster : M.Opponents(Caster).Last();
    M.Gain(H);
    M.Live=M.ControlAt=M.Takeaway=2;
    const V2 Hoop=M.Rim(M.Team), Forward=Hoop.GetSafeNormal();
    auto& P=M.A[H];
    // 3v3 arc cap (19 Dec): scoring Ultimates start inside the arc; Air Mail throws from the frontcourt.
    const double Out=Case.Distance;
    P.P=K=="SplitLaser" ? Hoop*.25 : Hoop-Forward*Out;
    P.Face=Forward;
    const auto Outlets=M.Teammates(H), Defense=M.Opponents(H);
    for (int J:Outlets)
        M.A[J].P=Hoop-Forward*1.5+V2(0,J==Outlets[0] ? -2 : 2);
    for (int J:Defense)
    {
        auto& Q=M.A[J];
        Q.P=P.P+Forward*1.2+V2(0,J==Defense.Last() ? 0 : J==Defense[0] ? 1.4 : -1.4);
        Q.Face=(P.P-Q.P).GetSafeNormal();
    }
    auto& A=M.A[Caster];
    A.Meter=M.ChargeCost(Caster);
    M.Ball=P.P;
    if (D.UltimatePoints) return;
    M.Origin=P.P;
    M.Goal=Hoop;
    M.Duration=1;
    M.Elapsed=.1f;
    M.Phase=EPlay::Shot;
    A.P=Hoop-Forward*2;
    if (K=="ChasePin") { M.Phase=EPlay::Dunk; A.P=P.P-Forward; }
    if (K=="LaneCutOutlet")
    {
        M.Phase=EPlay::Pass;
        M.PassReceiver=M.Teammates(H).Last();
        M.Goal=M.A[M.PassReceiver].P;
        A.P=(P.P+M.Goal)*.5;
    }
    if (K=="CageStrip")
    {
        M.Phase=EPlay::Carry;
        for (int J:M.TeamPlayers(M.TeamOf(Caster))) M.A[J].Pinch=D.UltimateArmS;
    }
    A.Face=(P.P-A.P).GetSafeNormal();
    A.Plant=M.T.PlantTime;
}

CORE_TEST(FUltimateBoundary, "T3.TrioUltimates.Boundary")
bool FUltimateBoundary::RunTest(const FString&)
{
    for (const auto& Case:Cases)
    for (int Side:{0,1})
    for (double Wing:{-1.,1.})
    for (double Offset:{1.6,3.5,6.995})
    {
        FMatch M;
        const int I=Side*3;
        Stage(M,3,I,Case);
        if (!M.UltimateDunks(M.Data[I].UltimatePrimary)) continue;
        M.Human=Side;
        M.Selected=I;
        M.Cpu[I]=false;
        auto& P=M.A[I];
        P.P=P.Prev=M.Ball=V2((Side?-1.:1.)*(M.T.Length*.5-.005),Wing*Offset);
        P.Face=V2(Side?-1:1,0);
        const FString Label=FString::Printf(TEXT("%s side %d wing %.3f"),Case.Test,Side,Wing*Offset);
        if (!TestTrue(Label+TEXT(" commits"),M.Commit(I,{}))) return false;
        for (int N=0;N<600 && M.Phase!=EPlay::Inbound;++N)
        {
            M.Travel(Frame);
            if (M.Phase==EPlay::Inbound) break;
            if (!TestTrue(Label+TEXT(" controlled finish stays in bounds"),
                M.Phase!=EPlay::Loose && M.Ball==M.Bound(M.Ball) && M.A[M.Owner].P==M.Bound(M.A[M.Owner].P))) return false;
        }
        TestTrue(Label+TEXT(" scores"),M.Score[Side]>0 && M.ScoredReset);
    }
    return true;
}

CORE_TEST(FTrioUltimateWindow, "T3.Policy.Three.UltimateWindow")
bool FTrioUltimateWindow::RunTest(const FString&)
{
    for (const auto& Case : Cases)
    {
        const bool Relay = FName(Case.Hero) == "nour_el_sayed";
        if (!Relay && FName(Case.Hero) != "camille_laurent") continue;
        const int I = Relay ? 1 : 2;
        FMatch M;
        Stage(M,3,I,Case);
        M.Harness = true;
        M.LocalTeams = true;
        for (int J : M.Players()) M.Cpu[J] = J == I;
        if (!Relay)
        {
            // The same CPU touch crosses half court long past the old catch timer.
            const V2 Hoop = M.Rim(M.Team);
            M.A[I].Caught = M.Data[I].UltimateCatchS + 5.f;
            for (int J : M.Opponents(I)) M.A[J].P = -Hoop + V2(0, (J%3 - 1)*2.);
            M.Ball = M.A[I].P = -Hoop * .1;
            M.Setup(I,M);
            TestFalse(TEXT("No backcourt Orbital press"), M.Plans[I].Edge.Ultimate);
            M.Plans[I] = {};
            // 20 Dec (director): Orbital Three starts near or behind the 3pt line, not from mid-range.
            M.Ball = M.A[I].P = Hoop - Hoop.GetSafeNormal()*4.;
            TestFalse(TEXT("No mid-range Orbital press"), M.Setup(I,M) && M.Plans[I].Edge.Ultimate);
            M.Plans[I] = {};
            M.Ball = M.A[I].P = Hoop - Hoop.GetSafeNormal()*(M.ThreeLine() - .5);
            TestTrue(TEXT("CPU keeps the near-the-line Orbital press after a long carry"),
                M.Setup(I,M) && M.Plans[I].Edge.Ultimate && !M.Plans[I].Edge.Pass);
            M.Plans[I] = {};
        }
        // Stage the audit between the safe read with no explicit edge and
        // action resolution. Keep the next planner read out of this tick.
        M.NextRead = M.Live + 1;
        M.Audit.Charges.Add(FCharge{I,M.Live});
        M.Audit.Charges.Add(FCharge{I,M.Live});
        auto &First = M.Audit.Charges[0];
        First.ObserveSafe(M.Live + Frame);
        First.PendingSkip = true;
        TestTrue(TEXT("The CPU has a legal implicit press"),M.CanUltimate(I,{}));
        M.Step(Frame,{});
        const auto &Used = M.Audit.Charges[0];
        TestTrue(TEXT("An accepted implicit press serves the first safe read without a skip"),
            Used.Fire == M.Live && Used.Response() == 0 && !Used.Skips && !Used.PendingSkip);
        TestTrue(TEXT("A second charge remains unobserved"),
            M.Audit.Charges[1].Fire < 0 && M.Audit.Charges[1].FirstSafe < 0);
    }

    FMatch M;
    Stage(M,3,2,Cases[1]);
    M.Harness = true;
    M.LocalTeams = true;
    for (int J : M.Players()) M.Cpu[J] = false;
    M.Data[2].Trigger = TEXT("Manual");
    M.NextRead = M.Live + 1;
    M.Audit.Charges.Add(FCharge{2,M.Live});
    auto &Window = M.Audit.Charges[0];
    Window.ObserveSafe(M.Live + Frame);
    Window.PendingSkip = true;
    M.Step(Frame,{});
    TestTrue(TEXT("A manual trigger without an edge neither fires nor masks the miss"),
        Window.Fire < 0 && Window.Skips == 1 && !Window.PendingSkip && M.CanAfford(2));
    M.Script[2].Ultimate = true;
    M.Step(Frame,{});
    const auto &Late = M.Audit.Charges[0];
    TestTrue(TEXT("A later explicit press preserves the real miss exactly once"),
        Late.Fire == M.Live && Late.Response() > 0 && Late.Skips == 1);
    return true;
}

CORE_TEST(FK2Horn, "T3.TrioUltimates.FinalRelease")
bool FK2Horn::RunTest(const FString&)
{
    for (bool Released:{false,true})
    {
        FMatch M;
        constexpr int I=5;
        Stage(M,3,I,Cases[0]); // Circuit Breaker
        M.Score[0]=1;
        M.Time=M.Data[I].UltimateTellS+(Released ? Frame : -Frame);
        int Payoffs=0;
        M.OnUltimateResolved.AddLambda([&](int32){ ++Payoffs; });
        if (!TestTrue(TEXT("Short clock skips the splash"),M.Commit(I,{}) && !M.LegendaryFrozen())) continue;
        const int Id=M.Id;
        M.Travel(M.Duration-(Released ? 0.f : Frame));
        M.Time=Frame*.5f;
        for (int N=0;N<240 && M.Phase!=EPlay::Final;++N) M.Step(Frame,{});
        TestTrue(TEXT("Committed Circuit Breaker counts before or after the tell ends"),M.Phase==EPlay::Final &&
            M.Score[1]==M.Data[I].UltimatePoints && Payoffs==1 &&
            M.Id==Id && !M.Charge(I));
    }
    return true;
}
}

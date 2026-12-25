#include "Match.h"
#include "CardState.h"
#include "LightsOut.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// 19 Dec (director, 3v3): no Ultimate dunk or alley-oop starts from beyond the three-point line or half
// court. The one shared check, FMatch::CanUltimate (UltimateLaunchSpot + UltimatePartner), refuses:
//  - a self-dunk carrier or Ricochet's thrower outside InsideDunkArc ("beyond the arc"),
//  - Air Mail's passer in the backcourt ("backcourt"),
//  - a lob or laser receiver outside the arc, and Return to Sender's relay partner in the backcourt.
// ReleaseUltimate rechecks the receiver. Commit, the ready card, UltimateBlocker and the AI read that check.
// Runs on the default court (6.0 m arc, no corner line) and the scaled arena (6.1 m arc, 5.70 m corners).
namespace UltimateArc
{
struct FStage
{
    FMatch M;
    V2 Hoop, Axis;
};

static void Start(FStage& S,FName Hero,const TCHAR* Court)
{
    const FName Trio[]={Hero,"luana_ferraz","camille_laurent","amara_okafor","mina_takahashi","soraia_vance"};
    auto& M=S.M;
    M.Start(-1,119,Trio,180,true,FString(Court),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=M.ControlAt=M.Takeaway=2;
    M.Grace=0;
    M.MadePossession=M.MadeBackcourt=false;
    S.Hoop=M.Rim(M.Team);
    S.Axis=V2(FMath::Sign(S.Hoop.X),0);
    for (int J:M.Players())
    {
        M.A[J].Cancel();
        M.A[J].Velocity={};
    }
    const auto Mates=M.Teammates(0);
    for (int N=0;N<Mates.Num();++N) M.A[Mates[N]].P=S.Hoop-S.Axis*1.5+V2(0,N ? 2. : -2.);
}

// Carrier at At, facing the rim, rivals close in front (Dani, Ji and Tala need them), just caught (Sina).
static void Carry(FStage& S,V2 At)
{
    auto& M=S.M;
    auto& H=M.A[0];
    H.P=M.Ball=At;
    H.Face=(S.Hoop-At).GetSafeNormal();
    H.Caught=0;
    H.Meter=M.ChargeCost(0,true);
    const auto Rivals=M.Opponents(0);
    for (int N=0;N<Rivals.Num();++N)
    {
        auto& Q=M.A[Rivals[N]];
        Q.P=At+H.Face*1.2+V2(0,N==0 ? 0. : N==1 ? 1.4 : -1.4);
        Q.Face=-H.Face;
    }
}

static V2 Aim(const FStage& S) { return (S.Hoop-S.M.A[0].P).GetSafeNormal(); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateArcCapTest,"T3.Ultimates.ArcCap",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUltimateArcCapTest::RunTest(const FString&)
{
    using namespace UltimateArc;
    const TCHAR* const Courts[]={TEXT(""),TEXT("Court_Scale85_Test")};
    for (const TCHAR* Court:Courts)
    {
    const FString On=FString::Printf(TEXT("[%s] "),*Court ? Court : TEXT("default court"));
    // Every gate below reads one predicate; prove its geometry first.
    {
        FStage S;
        Start(S,"dani_reyes",Court);
        const auto& M=S.M;
        const double Arc=M.ThreeLine();
        TestTrue(On+TEXT("three-point radius is configured"),Arc>5.85);
        TestTrue(On+TEXT("inside the arc"),M.InsideDunkArc(S.Hoop-S.Axis*(Arc-.5)));
        TestFalse(On+TEXT("on the line is outside"),M.InsideDunkArc(S.Hoop-S.Axis*Arc));
        TestFalse(On+TEXT("beyond the arc"),M.InsideDunkArc(S.Hoop-S.Axis*(Arc+.4)));
        if (M.CornerThreeM>0) TestFalse(On+TEXT("corner three"),M.InsideDunkArc(S.Hoop-S.Axis+V2(0,M.CornerThreeM+.2)));
        TestFalse(On+TEXT("backcourt"),M.InsideDunkArc(-S.Hoop*.25));
        TestTrue(On+TEXT("frontcourt"),M.InFrontcourt(S.Hoop*.25));
        TestFalse(On+TEXT("backcourt is not frontcourt"),M.InFrontcourt(-S.Hoop*.25));
    }

    // Self-dunk kits and Ricochet's thrower: legal inside, refused beyond the arc, in the corner and in the
    // backcourt by the shared check, the reason, the ready card and Commit.
    for (const FName Id:{FName("val_kovacs"),FName("dani_reyes"),FName("ji_yeon_park"),FName("sina_taufa"),
        FName("tala_dizon"),FName("ishani_menon")})
    {
        FStage S;
        Start(S,Id,Court);
        auto& M=S.M;
        const FString Kit=M.Data[0].UltimatePrimary;
        const FString Who=On+Id.ToString();
        if (!TestTrue(Who+TEXT(" is an Ultimate dunk kit"),FMatch::UltimateDunks(Kit) && Kit!="SplitLaser"))
            continue;
        const double Arc=M.ThreeLine();
        // Ankle Tax needs a Lights Out finish (about 5.9 m); inside the arc but short of it is "too close".
        const bool Tala=Kit=="ShammgodDunk";
        if (Tala)
        {
            Carry(S,S.Hoop-S.Axis*5.5);
            TestFalse(Who+TEXT(" at 5.5 m has no finish"),LightsOut::ShammgodFits(5.5));
            TestFalse(Who+TEXT(" at 5.5 m: illegal"),M.CanUltimate(0,Aim(S)));
            TestEqual(Who+TEXT(" at 5.5 m: reason"),M.UltimateBlocker(0,Aim(S)),FString(TEXT("too close")));
        }
        Carry(S,S.Hoop-S.Axis*(Tala ? 5.95 : 5.85));
        const FString Inside=Who+TEXT(" inside the arc: ");
        TestTrue(Inside+TEXT("legal"),M.CanUltimate(0,Aim(S)));
        TestEqual(Inside+TEXT("no reason"),M.UltimateBlocker(0,Aim(S)),FString());
        TestTrue(Inside+TEXT("ready card"),FCardState(M,0,Aim(S)).CanFire);
        struct FSpot { const TCHAR* Name; V2 At; };
        const FSpot Outside[]={
            {TEXT("beyond the arc"),S.Hoop-S.Axis*(Arc+.4)},
            {TEXT("corner three"),S.Hoop-S.Axis+V2(0,M.CornerThreeM+.2)},
            {TEXT("backcourt"),-S.Hoop*.25}};
        for (const auto& Spot:Outside)
        {
            if (M.CornerThreeM<=0 && Spot.Name==Outside[1].Name) continue;
            Carry(S,Spot.At);
            const FString Label=Who+TEXT(" ")+Spot.Name+TEXT(": ");
            TestFalse(Label+TEXT("illegal"),M.CanUltimate(0,Aim(S)));
            TestEqual(Label+TEXT("reason"),M.UltimateBlocker(0,Aim(S)),FString(TEXT("beyond the arc")));
            TestFalse(Label+TEXT("ready card agrees"),FCardState(M,0,Aim(S)).CanFire);
            FMatch Try=M;
            TestFalse(Label+TEXT("commit refused"),Try.Commit(0,Aim(S)));
            TestTrue(Label+TEXT("nothing launched"),!Try.Ultimate && Try.Owner==0 && Try.Phase==EPlay::Carry);
        }
    }

    // Ricochet (Ishani): the catch and takeoff are strictly inside the arc; release rechecks the runner.
    {
        FStage S;
        Start(S,"ishani_menon",Court);
        auto& M=S.M;
        const double Arc=M.ThreeLine();
        const auto Mates=M.Teammates(0);
        const int Runner=Mates[0], Other=Mates.Last();
        Carry(S,S.Hoop-S.Axis*(Arc-.5)+V2(0,-2.));
        M.A[Other].P=S.Hoop-S.Axis*(Arc+1.)+V2(0,3.);
        M.A[Runner].P=S.Hoop-S.Axis*(Arc+.4)+V2(0,2.);
        TestTrue(On+TEXT("Ricochet runner beyond the arc is inside the 12 m circle"),
            V2::Distance(M.A[Runner].P,S.Hoop)<=M.Data[0].UltimatePartnerRimM);
        TestEqual(On+TEXT("Ricochet: no receiver beyond the arc"),M.UltimatePartner(0,{}),INDEX_NONE);
        TestFalse(On+TEXT("Ricochet: receiver beyond the arc is illegal"),M.CanUltimate(0,{}));
        TestEqual(On+TEXT("Ricochet: reason"),M.UltimateBlocker(0,{}),FString(TEXT("no partner")));
        if (M.CornerThreeM>0)
        {
            M.A[Runner].P=S.Hoop-S.Axis+V2(0,M.CornerThreeM+.2);
            TestEqual(On+TEXT("Ricochet: no receiver in the corner"),M.UltimatePartner(0,{}),INDEX_NONE);
        }
        M.A[Runner].P=S.Hoop-S.Axis*1.5+V2(0,2.);
        TestEqual(On+TEXT("Ricochet: receiver inside"),M.UltimatePartner(0,{}),Runner);
        FMatch Stay=M;
        if (TestTrue(On+TEXT("Ricochet: commit inside"),Stay.Commit(0,{})) &&
            TestEqual(On+TEXT("Ricochet: bound runner"),Stay.RelayReceiver,Runner))
        {
            FMatch Drift=Stay;
            Stay.ReleaseUltimate();
            TestTrue(On+TEXT("Ricochet: runner inside catches the lob"),Stay.Ultimate && Stay.Owner==Runner);
            Drift.A[Runner].P=S.Hoop-S.Axis*(Arc+.4)+V2(0,2.);
            Drift.ReleaseUltimate();
            TestTrue(On+TEXT("Ricochet: runner drifted beyond the arc: no guaranteed slam"),
                !Drift.Ultimate && Drift.Phase==EPlay::Loose);
        }
    }

    // Air Mail (Nour): thrown only from the frontcourt, caught only inside the arc.
    {
        FStage S;
        Start(S,"nour_el_sayed",Court);
        auto& M=S.M;
        const double Arc=M.ThreeLine();
        const auto Mates=M.Teammates(0);
        const int Runner=Mates[0], Other=Mates.Last();
        Carry(S,S.Hoop*.25);
        M.A[Other].P=M.A[0].P-S.Axis*5.;
        M.A[Runner].P=S.Hoop-S.Axis*2.;
        TestTrue(On+TEXT("Air Mail: frontcourt passer, runner inside"),M.CanUltimate(0,{}) && M.UltimatePartner(0,{})==Runner);
        M.A[Runner].P=S.Hoop-S.Axis*(Arc+.4);
        TestEqual(On+TEXT("Air Mail: no receiver beyond the arc"),M.UltimatePartner(0,{}),INDEX_NONE);
        TestFalse(On+TEXT("Air Mail: receiver beyond the arc is illegal"),M.CanUltimate(0,{}));
        M.A[Runner].P=S.Hoop-S.Axis*2.;
        Carry(S,-S.Hoop*.25);
        TestFalse(On+TEXT("Air Mail: backcourt passer is illegal"),M.CanUltimate(0,{}));
        TestEqual(On+TEXT("Air Mail: backcourt reason"),M.UltimateBlocker(0,{}),FString(TEXT("backcourt")));
        TestFalse(On+TEXT("Air Mail: backcourt ready card"),FCardState(M,0).CanFire);
        FMatch Try=M;
        TestFalse(On+TEXT("Air Mail: backcourt commit refused"),Try.Commit(0,{}));
    }

    // Return to Sender (Val): the relay partner throws the lob back, so she stands in the frontcourt;
    // Val herself takes off inside the arc (above).
    {
        FStage S;
        Start(S,"val_kovacs",Court);
        auto& M=S.M;
        const double Arc=M.ThreeLine();
        const auto Mates=M.Teammates(0);
        Carry(S,S.Hoop-S.Axis*(Arc-.5));
        for (int J:Mates) M.A[J].P=-S.Hoop*.25+V2(0,J==Mates[0] ? 2. : -2.);
        TestEqual(On+TEXT("Return to Sender: no backcourt relay partner"),M.UltimatePartner(0,{}),INDEX_NONE);
        TestFalse(On+TEXT("Return to Sender: backcourt relay partner is illegal"),M.CanUltimate(0,{}));
        TestEqual(On+TEXT("Return to Sender: reason"),M.UltimateBlocker(0,{}),FString(TEXT("no partner")));
        M.A[Mates.Last()].P=S.Hoop*.25;
        TestEqual(On+TEXT("Return to Sender: frontcourt relay partner"),M.UltimatePartner(0,{}),Mates.Last());
        TestTrue(On+TEXT("Return to Sender: legal with a frontcourt partner"),M.CanUltimate(0,{}));
    }
    }
    return true;
}
#endif

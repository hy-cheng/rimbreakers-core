#include "Match.h"
#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// 20 Dec (director, 3v3): a person's LB press fires every scoring Ultimate anywhere in its rough range:
// the offensive half for dunk drives and feeds, or near or behind the 3pt line for Orbital Three
// (FMatch::PressAnywhere, FMatch::OrbitalRange).
// No defender, distance band, catch timer, live-stop window, angle or lane condition; pass Ultimates take the
// best frontcourt teammate and lead her to a plant inside the stripe. Outside the range the press is
// refused with a hint that names the range. CPU athletes keep their full read.
namespace UltimatePress
{
struct FStage
{
    FMatch M;
    V2 Hoop, Axis;
    double Arc=6;
};

static void Start(FStage& S,FName Hero,bool Person)
{
    const FName Trio[]={Hero,"luana_ferraz","camille_laurent","amara_okafor","mina_takahashi","soraia_vance"};
    auto& M=S.M;
    M.Start(Person ? 0 : -1,119,Trio,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    if (Person) M.Selected=0;
    else { M.Human=1; M.Selected=3; }
    M.Live=M.ControlAt=M.Takeaway=2;
    M.Grace=0;
    M.MadePossession=M.MadeBackcourt=false;
    S.Hoop=M.Rim(M.Team);
    S.Axis=V2(FMath::Sign(S.Hoop.X),0);
    S.Arc=M.ThreeLine();
    for (int J:M.Players())
    {
        M.A[J].Cancel();
        M.A[J].Velocity={};
        M.A[J].Face=S.Axis;
    }
    // No pressure: every defender stands deep in the other half.
    const auto Rivals=M.Opponents(0);
    for (int N=0;N<Rivals.Num();++N) M.A[Rivals[N]].P=-S.Hoop*.7+V2(0,3.*(N-1));
}

// Layout 0: both teammates in the frontcourt but outside the arc. Layout 1: one teammate inside the arc
// directly behind the carrier (wrong side of the lead line), the other in the backcourt, a defender in the lane.
static void Place(FStage& S,V2 At,int Layout)
{
    auto& M=S.M;
    auto& H=M.A[0];
    H.P=M.Ball=At;
    H.Face=(S.Hoop-At).GetSafeNormal();
    H.Caught=100;
    H.Meter=M.ChargeCost(0,true);
    const auto Mates=M.Teammates(0);
    if (Layout==0)
    {
        M.A[Mates[0]].P=S.Hoop-S.Axis*(S.Arc+1.5)+V2(0,3.5);
        M.A[Mates[1]].P=S.Hoop-S.Axis*(S.Arc+1.5)-V2(0,3.5);
    }
    else
    {
        const V2 Out=(At-S.Hoop).GetSafeNormal();
        const double Behind=FMath::Min(V2::Distance(At,S.Hoop)+1.,S.Arc-.6);
        M.A[Mates[0]].P=S.Hoop+Out*Behind+V2(0,.8);
        M.A[Mates[1]].P=-S.Hoop*.5;
        M.A[M.Opponents(0)[0]].P=(At+M.A[Mates[0]].P)*.5;
        // Traffic: a second defender squared up in the carrier's face, inside tell poke reach.
        auto& Q=M.A[M.Opponents(0)[1]];
        Q.P=At+H.Face*.7;
        Q.Face=-H.Face;
        Q.Fuel=M.T.MaxTurbo;
    }
}

static V2 Aim(const FStage& S) { return (S.Hoop-S.M.A[0].P).GetSafeNormal(); }

static bool Press(FStage& S)
{
    FCommands In;
    In.Ultimate=true;
    In.Move=Aim(S);
    S.M.Step(1.f/60,In);
    return S.M.Caller==0 && (S.M.Phase==EPlay::Tell || S.M.LegendaryFrozen());
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimatePressAnywhereTest,"T3.Ultimates.PressAnywhere",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUltimatePressAnywhereTest::RunTest(const FString&)
{
    using namespace UltimatePress;
    const FName Heroes[]={"val_kovacs","sina_taufa","dani_reyes","ji_yeon_park","luana_ferraz","tala_dizon",
        "camille_laurent","ishani_menon","nour_el_sayed"};
    int Checked=0;
    for (const FName Id:Heroes)
    {
        FStage Base;
        Start(Base,Id,true);
        const FString K=Base.M.Data[0].UltimatePrimary;
        const bool Half=FMatch::HalfCourtUltimate(K);
        const bool Pass=K=="PartnerMonsterDunk" || K=="BlindGlassLob" || K=="SplitLaser";
        const FString Who=Id.ToString()+TEXT(" ")+K;
        TestTrue(Who+TEXT(" is a person's press"),Base.M.PressAnywhere(0) && Base.M.Data[0].UltimatePoints>0);
        TestEqual(Who+TEXT(" rough range"),Half,K=="ApexThree" || FMatch::UltimateDunks(K));
        const double Arc=Base.Arc;
        const V2 Wing=V2(-Base.Axis.X,0).GetRotated(40.);
        const bool Orbital=K=="ApexThree";
        // Orbital Three (20 Dec): at most OrbitalInsideM inside the line, so its near spots sit 0.3-0.9 m inside.
        TArray<V2> Spots=Orbital ?
            TArray<V2>{Base.Hoop-Base.Axis*(Arc-.9),Base.Hoop+Wing*(Arc-.3),Base.Hoop-Base.Axis*Arc} :
            TArray<V2>{Base.Hoop-Base.Axis*1.2,Base.Hoop+Wing*3.5,Base.Hoop-Base.Axis*(Arc-.3)};
        if (Half) Spots.Append({Base.Hoop-Base.Axis*(Arc+1.5),Base.Axis*.6});
        for (const V2 At:Spots)
        for (int Layout=0;Layout<(Pass ? 2 : 1);++Layout)
        {
            FStage S=Base;
            Place(S,At,Layout);
            auto& M=S.M;
            const FString Spot=FString::Printf(TEXT("%s at %.1f m layout %d: "),*Who,V2::Distance(At,S.Hoop),Layout);
            TestTrue(Spot+TEXT("legal"),M.CanFireUltimate(0,Aim(S)));
            TestEqual(Spot+TEXT("no reason"),M.UltimateBlocker(0,Aim(S)),FString());
            TestTrue(Spot+TEXT("ready card"),FCardState(M,0,Aim(S)).CanFire);
            if (!TestTrue(Spot+TEXT("LB fires at once"),Press(S))) continue;
            const int Points=M.Data[0].UltimatePoints;
            // Pass Ultimates in traffic: the live sim (defender AI included) runs the whole tell and no
            // ordinary poke can strip the carrier.
            if (Layout==1)
            {
                const int Face=M.Opponents(0)[1];
                for (int Tick=0;Tick<60*5 && M.Phase==EPlay::Tell;++Tick)
                {
                    if (M.LegendaryFrozen()) { M.Step(M.LegendaryDurationS,{}); continue; }
                    for (const float Ahead:{0.f,.1f,.2f})
                        if (M.Window(0,Ahead) || M.CanPoke(Face,M.Origin,Ahead)) { AddError(Spot+TEXT("tell is pokeable")); Tick=60*5; break; }
                    M.Step(1.f/60,{});
                }
                TestTrue(Spot+TEXT("launched through traffic"),M.Ultimate && M.TeamOf(M.Owner)==0);
            }
            const bool Drive=Layout==0 && FMatch::UltimateDunks(K) && K!="BlindGlassLob" &&
                K!="SplitLaser" && V2::Distance(At,S.Hoop)>FMatch::DunkPlantM;
            bool Fed=false, FloorBounce=false, Airborne=false;
            for (int Tick=0;Tick<60*12 && !M.Score[0];++Tick)
            {
                if (M.LegendaryFrozen()) { M.Step(M.LegendaryDurationS,{}); continue; }
                M.Travel(1.f/60);
                if (M.RunningToDunk())
                {
                    if (M.Z<.35f) FloorBounce=true;
                    TestTrue(Spot+TEXT("drive stays grounded"),M.Height(0)<.001f);
                }
                if (!Airborne && M.Phase==EPlay::Dunk && M.Height(M.Owner)>.001f)
                {
                    Airborne=true;
                    TestTrue(Spot+TEXT("takeoff inside stripe"),M.InsideDunkPlant(M.A[M.Owner].P));
                }
                if (!Fed && M.Ultimate && M.Phase==EPlay::Dunk && M.Owner!=0 && M.IsTeammate(0,M.Owner))
                {
                    Fed=true;
                    TestTrue(Spot+TEXT("receiver plants inside stripe"),M.InsideDunkPlant(M.FeedSpot));
                }
            }
            if (Drive) TestTrue(Spot+TEXT("deep press dribbles before jumping"),FloorBounce && Airborne);
            TestEqual(Spot+TEXT("scores"),M.Score[0],Points);
            if ((K=="BlindGlassLob" || K=="SplitLaser") && !Fed) AddError(Spot+TEXT("no teammate slam"));
            ++Checked;
        }

        // Outside the rough range: refused, nothing spent, and the press names the range.
        TArray<V2> Out={-Base.Hoop*.3};
        if (!Half) Out.Add(Base.Hoop-Base.Axis*(Arc+.6));
        // Orbital Three from the paint or mid-range: too close, back out to the line.
        if (Orbital) Out.Append({Base.Hoop-Base.Axis*1.2,Base.Hoop+Wing*3.5,Base.Hoop-Base.Axis*(Arc-1.2)});
        for (const V2 At:Out)
        {
            FStage S=Base;
            Place(S,At,0);
            auto& M=S.M;
            const bool Backcourt=!M.InFrontcourt(At);
            const bool Close=Orbital && !Backcourt;
            const FString Spot=FString::Printf(TEXT("%s %s %.1f m: "),*Who,
                Backcourt ? TEXT("in the backcourt") : Close ? TEXT("too close") : TEXT("beyond the arc"),V2::Distance(At,S.Hoop));
            TestFalse(Spot+TEXT("illegal"),M.CanUltimate(0,Aim(S)));
            TestEqual(Spot+TEXT("reason"),M.UltimateBlocker(0,Aim(S)),
                FString(Close ? TEXT("too close") : Half ? TEXT("backcourt") : TEXT("beyond the arc")));
            TestFalse(Spot+TEXT("ready card agrees"),FCardState(M,0,Aim(S)).CanFire);
            const float Meter=M.A[0].Meter;
            TestFalse(Spot+TEXT("press refused"),Press(S));
            TestTrue(Spot+TEXT("still carrying, meter kept"),M.Phase==EPlay::Carry && M.Owner==0 && M.A[0].Meter==Meter);
            TestEqual(Spot+TEXT("hint"),M.Reason,FString(Close ? TEXT("BACK OUT TO THE 3PT LINE") :
                Half ? TEXT("CROSS HALF COURT") : TEXT("GET INSIDE THE 3PT ARC")));
        }
    }
    TestTrue(TEXT("every spot exercised"),Checked>=9*3);

    // CPU athletes keep the full read: Double Take still needs a defender, Air Mail a live stop.
    for (const FName Id:{FName("dani_reyes"),FName("nour_el_sayed")})
    {
        FStage S;
        Start(S,Id,false);
        Place(S,S.Hoop-S.Axis*3.,0);
        TestFalse(Id.ToString()+TEXT(" CPU is not a person's press"),S.M.PressAnywhere(0));
        TestFalse(Id.ToString()+TEXT(" CPU keeps its conditions"),S.M.CanUltimate(0,Aim(S)));
    }
    return true;
}
#endif

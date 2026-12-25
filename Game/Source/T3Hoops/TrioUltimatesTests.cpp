#include "TrioUltimates.h"
#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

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
    M.Start(-1,119,Names,180,true,FString(),Size);
    M.ConfigureQuickMatch();
    const auto& D=M.Data[Caster];
    const FString& K=D.UltimatePrimary;
    const int H=D.UltimatePoints ? Caster : M.Opponents(Caster).Last();
    M.Gain(H);
    M.Live=M.ControlAt=M.Takeaway=2;
    const V2 Hoop=M.Rim(M.Team), Forward=Hoop.GetSafeNormal();
    auto& P=M.A[H];
    // 3v3 arc cap (19 Dec): scoring Ultimates start inside the arc; Air Mail throws from the frontcourt.
    // Ankle Tax keeps its shared 6 m minimum outside 3v3.
    const double Out=Size!=3 && K=="ShammgodDunk" ? 8. : Case.Distance;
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
    A.Meter=M.ChargeCost(Caster,true);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateBoundary,"T3.TrioUltimates.Boundary",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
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

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FK2Kit,"T3.TrioUltimates.Kits",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
void FK2Kit::GetTests(TArray<FString>& Names,TArray<FString>& Commands) const
{
    for (int Size:{2,3})
        for (int N=0;N<int(UE_ARRAY_COUNT(Cases));++N)
        {
            Names.Add(FString::Printf(TEXT("%dv%d.%s"),Size,Size,Cases[N].Test));
            Commands.Add(FString::FromInt(Size*100+N));
        }
}

bool FK2Kit::RunTest(const FString& Parameters)
{
    const int Code=FCString::Atoi(*Parameters), Size=Code/100;
    const auto& Case=Cases[Code%100];
    for (int I=0;I<2*Size;++I)
    {
        FMatch M;
        Stage(M,Size,I,Case);
        const FString Label=FString::Printf(TEXT("%s slot %d "),Case.Test,I);
        const auto& D=M.Data[I];
        const auto& K=D.UltimatePrimary;
        const int H=M.Owner, Id=M.Id, Attack=M.Team, Side=M.TeamOf(I);
        const bool Partner=K=="BlindGlassLob" || K=="SplitLaser";
        const bool Relay=Partner || K=="PartnerMonsterDunk" || K=="CageStrip" || K=="LaneCutOutlet";
        const auto Options=M.Teammates(I);
        const int Choice=Options.Last();
        const V2 Aim=(M.A[Choice].P-M.A[I].P).GetSafeNormal();
        const int Cost=M.ChargeCost(I,true);
        TestTrue(Label+TEXT("earned budget"),M.EarnedSpecials());
        M.A[I].Meter=Cost-1;
        TestFalse(Label+TEXT("unfunded"),M.Commit(I,Aim));
        M.A[I].Meter=Cost;
        M.A[I].Down=1;
        TestFalse(Label+TEXT("down"),M.Commit(I,Aim));
        M.A[I].Down=0;
        if (Relay)
        {
            for (int J:Options)
            {
                auto Other=M;
                const V2 To=(Other.A[J].P-Other.A[I].P).GetSafeNormal();
                TestEqual(Label+TEXT("aimed partner"),TrioUltimates::Bind(Other,I,To),J);
                if (Options.Num()<2) continue;
                Other.A[J].Down=1;
                const int Remaining=J==Choice ? Options[0] : Choice;
                TestTrue(Label+TEXT("sole legal partner"),Other.Commit(I,Aim) && Other.RelayReceiver==Remaining);
            }
            for (int J:Options) M.A[J].Down=1;
            TestEqual(Label+TEXT("empty binding"),TrioUltimates::Bind(M,I,Aim),INDEX_NONE);
            TestFalse(Label+TEXT("no partner"),M.Commit(I,Aim));
            for (int J:Options) M.A[J].Down=0;
        }
        TestTrue(Label+TEXT("no rejected debit"),M.A[I].Meter==Cost && M.TeamUsesLeft(I,true)==MAX_int32);
        int Starts=0,Stops=0,Splashes=0,Scorer=-1,Passer=-1;
        FActionBannerQueue Queue;
        const auto Before=M.Action;
        M.OnUltimateActivated.AddLambda([&](int32 J){ ++Starts; TestEqual(Label+TEXT("caster"),J,I); });
        M.OnUltimateResolved.AddLambda([&](int32 J){
            ++Stops;
            Queue.ResolvedAthlete=J;
            Scorer=M.Owner;
            Passer=M.Passer;
        });
        M.OnLegendaryUltimate.AddLambda([&](int32 J){ ++Splashes; TestEqual(Label+TEXT("splash hero"),J,I); });
        const bool Legendary=Size==3 ? D.UltimatePoints>0 : M.CanLegendaryFreeze(I);
        if (!TestTrue(Label+TEXT("legal press"),M.Commit(I,Aim))) continue;
        TestEqual(Label+TEXT("splash count"),Splashes,int(Legendary));
        TestEqual(Label+TEXT("relay binding"),M.RelayReceiver,Relay ? Choice : INDEX_NONE);
        if (Legendary)
        {
            const auto Frozen=M;
            M.Step(M.LegendaryDurationS*.5f,{});
            for (int J:M.Players()) TestEqual(Label+TEXT("frozen feet"),M.A[J].P,Frozen.A[J].P);
            TestTrue(Label+TEXT("freeze holds ball and tell"),M.Ball==Frozen.Ball && M.Elapsed==Frozen.Elapsed && !Stops);
            M.Step(M.LegendaryDurationS*.5f,{});
        }
        for (int FrameIndex=0;FrameIndex<20 && M.PendingBlock.Counter;++FrameIndex)
        {
            TestEqual(Label+TEXT("no stop before contact"),Stops,0);
            M.Act(I,{},Frame);
            M.Travel(Frame);
        }
        if (D.UltimatePoints)
        {
            TestTrue(Label+TEXT("tell"),M.Phase==EPlay::Tell && M.Duration==D.UltimateTellS && M.Caller==I);
            const int Mark=M.Opponents(I).Last();
            // A real strip ends the tell and cannot restore the spent charge.
            for (float At:{D.UltimatePokeStartS-.01f,D.UltimatePokeStartS,D.UltimatePokeEndS,D.UltimatePokeEndS+.01f})
            {
                auto Strip=M;
                Strip.Travel(At);
                Strip.A[Mark].P=Strip.A[I].P+V2(0,.8);
                Strip.A[Mark].Face=V2(0,-1);
                Strip.A[Mark].Victim=I;
                Strip.Steal(Mark);
                const bool Open=At>=D.UltimatePokeStartS && At<=D.UltimatePokeEndS;
                TestTrue(Label+TEXT("poke window"),Strip.Owner==(Open ? Mark : I) &&
                    Strip.Phase==(Open ? EPlay::Carry : EPlay::Tell) && Strip.Id==Id+int(Open) &&
                    !Strip.Charge(I,true) && !Strip.Score[Attack]);
            }
            if (Partner)
            {
                M.A[Choice].P+=V2(0,-.75);
                if (Size==3) M.A[Options[0]].P=M.A[Choice].P+V2(0,1);
            }
            const V2 Feet=M.A[Choice].P;
            if (Partner)
                TestEqual(Label+TEXT("live intercept endpoint"),TrioUltimates::ResolveRelay(M,I),Feet);
            M.Travel(M.Duration);
            if (!TestTrue(Label+TEXT("one launch"),M.Ultimate && M.Owner==(Partner ? Choice : I))) continue;
            if (Partner) TestEqual(Label+TEXT("fresh feed"),M.FeedSpot,Feet);
            if (K=="SplitLaser")
            {
                for (int J:M.Opponents(I)) M.A[J].P=M.Ball+V2(0,.5);
                M.Z=M.T.Hand;
                M.UltimateReaches(Frame);
                TestEqual(Label+TEXT("all free hands reach"),int(M.UltimateReached),M.TeamMask(1-Attack));
                for (int J:M.Opponents(I)) M.A[J].FinishClip=NAME_None;
                M.UltimateReaches(Frame);
                for (int J:M.Opponents(I))
                    TestTrue(Label+TEXT("no repeat swipe"),M.A[J].FinishClip.IsNone());
            }
            if (K=="DoubleSpinFade" || K=="ShammgodDunk" || K=="PivotSpinDunk")
                TestEqual(Label+TEXT("paired defender"),M.A[I].TargetMark,Mark);
            int Jumps=0,Ankles=0;
            int JumpMask=0;
            M.OnBlockJump.AddLambda([&](int J,int,float){ ++Jumps; JumpMask|=1<<J; });
            M.UI_AnkleBreaker.AddLambda([&](int J,int Victim){
                ++Ankles;
                TestTrue(Label+TEXT("only bound ankle"),J==I && Victim==Mark);
            });
            const bool Break=K=="PartnerMonsterDunk" || K=="VerticalMonsterDunk";
            const bool Wave=K=="ApexThree";
            if (Wave || Break)
            {
                for (int J:M.Players()) if (J!=I) M.A[J].P=M.Rim(Attack)+V2(0,1);
                M.A[Mark].P=M.Rim(Attack)+V2(0,4);
            }
            if (K=="UpAndUnder")
            {
                auto Peak=M;
                Peak.SeekFinish(I,D.UltimateTiming.FakePeak);
                for (int J:M.Opponents(I)) M.A[J].P=Peak.A[I].P+V2(0,2);
            }
            for (int F=0;F<360 && M.Ultimate;++F) M.Travel(Frame);
            TestTrue(Label+TEXT("score once"),M.Score[Attack]==D.UltimatePoints
                && M.Phase==EPlay::Inbound && Scorer==(Partner ? Choice : I));
            if (Partner) TestEqual(Label+TEXT("one assist source"),Passer,I);
            if (Break || Wave)
                for (int J:M.Players())
                {
                    const bool Inside=J!=I && J!=Mark;
                    TestEqual(Label+TEXT("blast"),bool(M.Victims&(1<<J)),Break && Inside);
                    TestEqual(Label+TEXT("wave"),M.A[J].Pose=="React_Wave",Wave && Inside && M.TeamOf(J)!=Attack);
                }
            if (K=="UpAndUnder") TestTrue(Label+TEXT("one bite per rival"),Jumps==Size && JumpMask==M.TeamMask(1-Attack));
            if (K=="ShammgodDunk") TestEqual(Label+TEXT("one ankle"),Ankles,1);
        }
        else
        {
            TestEqual(Label+TEXT("one defensive credit"),M.BoxScore[I].Blocks+M.BoxScore[I].Steals,1);
            TestEqual(Label+TEXT("rejection credit"),M.BoxScore[I].Blocks,D.UltimateBlock.Late ? 1 : 0);
            TestTrue(Label+TEXT("single stop"),M.Stopper==I && M.Stopped==H && M.Phase==EPlay::Carry &&
                M.Owner==(K=="LaneCutOutlet" ? Choice : I) && M.Ball==M.A[M.Owner].P && !M.Score[Attack]);
            TestEqual(Label+TEXT("only shooter falls"),M.Victims,D.UltimateGetUpS>0 ? 1<<H : 0);
        }
        Queue.EndStep(Before,M.Action,Id,M.Live);
        TestTrue(Label+TEXT("one banner"),Queue.Active.Kind==EActionBanner::Ultimate && Queue.Active.Hero==I &&
            Queue.Pending.Kind==EActionBanner::None);
        TestTrue(Label+TEXT("one use"),Starts==1 && Stops==1 && M.Id==Id+1 && M.Economy.Uses[I][true]==1);
        for (int J:M.TeamPlayers(Side))
            TestTrue(Label+TEXT("no self funding or second use"),!M.A[J].Meter && !M.TeamPower(M.TeamOf(J)) && !M.CanAfford(J,true));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioUltimateWindow,"T3.Policy.Three.UltimateWindow",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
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
        Window.Fire < 0 && Window.Skips == 1 && !Window.PendingSkip && M.CanAfford(2,true));
    M.Script[2].Ultimate = true;
    M.Step(Frame,{});
    const auto &Late = M.Audit.Charges[0];
    TestTrue(TEXT("A later explicit press preserves the real miss exactly once"),
        Late.Fire == M.Live && Late.Response() > 0 && Late.Skips == 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FK2Counter,"T3.TrioUltimates.CounterPriority",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FK2Counter::RunTest(const FString&)
{
    for (int Side:{0,1})
    {
        // Amara mirrors the caller and leaves the paint. Freya must beat Mina
        // in the remaining action order, even though Mina has the lower slot.
        FName Names[]={"val_kovacs","soraia_vance","ji_yeon_park","mina_takahashi","freya_lindqvist","amara_okafor"};
        if (Side) for (int I=0;I<3;++I) Swap(Names[I],Names[I+3]);
        FMatch M;
        M.Start(-1,119,Names,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.LocalTeams=true;
        for (int J:M.Players()) M.Cpu[J]=false;
        const int H=M.First(Side)+2;
        const auto Guards=M.RivalOrder(H);
        M.Gain(H);
        M.Live=2;
        const int Id=M.Id;
        const V2 Rim=M.Rim(Side), Axis=Rim.GetSafeNormal();
        M.Ball=M.A[H].P=Rim-Axis*3;
        M.A[H].Meter=M.ChargeCost(H,true);
        for (int J:Guards)
        {
            auto& Q=M.A[J];
            Q.P=M.Ball+Axis*1.5+V2(0,J-Guards[1]);
            Q.Face=(M.Ball-Q.P).GetSafeNormal();
            Q.Meter=M.ChargeCost(J,true);
            Q.Plant=M.T.PlantTime;
            M.Script[J].Stance=M.Script[J].Ultimate=true;
        }
        if (!TestTrue(TEXT("Pivot under pressure"),M.Commit(H,{}))) continue;
        for (int J:Guards) TestTrue(TEXT("All three have a legal answer"),M.CanUltimate(J,{}));
        auto Late=M;
        Late.Travel(Late.Duration);
        for (int J:Guards) TestFalse(TEXT("No counter after lock"),Late.Commit(J,{}));
        M.A[Guards[0]].P=-Rim;
        TestFalse(TEXT("Leaving the paint closes No Fly Zone"),M.CanUltimate(Guards[0],{}));
        int Answers=0,Resolved=0;
        M.OnUltimateActivated.AddLambda([&](int32){ ++Answers; });
        M.OnUltimateResolved.AddLambda([&](int32){ ++Resolved; });
        M.Step(Frame,{});
        if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
        TestTrue(TEXT("First remaining legal defender wins once"),Answers==1 && Resolved==1 &&
            M.Stopper==Guards[1] && M.Stopped==H && M.Owner==Guards[1] && M.Id==Id+1 && !M.Score[Side]);
        for (int J:Guards)
            TestEqual(TEXT("Only the winner spends"),M.A[J].Meter,J==Guards[1] ? 0 : M.ChargeCost(J,true));
        M.Time=0;
        M.Horn();
        TestTrue(TEXT("A tie preserves individual balances in overtime"),M.OT && !M.Charge(H,true) &&
            !M.Charge(Guards[1],true) && M.CanAfford(Guards[2],true));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FK2Binding,"T3.TrioUltimates.Binding",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FK2Binding::RunTest(const FString&)
{
    for (int Size:{2,3})
    for (int I:{Size-1,2*Size-1})
    {
        FMatch M;
        auto Setup=[&](const TCHAR* Name)
        {
            for (const auto& Case:Cases)
                if (FCString::Strcmp(Name,Case.Test)==0) { Stage(M,Size,I,Case); return; }
            AddError(TEXT("Missing kit fixture"));
        };
        Setup(TEXT("SixWalls"));
        const auto Helpers=M.Teammates(I);
        const V2 Aim=(M.A[Helpers[0]].P-M.A[I].P).GetSafeNormal();
        for (int J:Helpers) M.A[J].Pinch=0;
        M.A[I].Pinch=M.Data[I].UltimateArmS-Frame;
        TestFalse(TEXT("Caster one frame short cannot arm Six Walls"),M.Commit(I,Aim));
        TestTrue(TEXT("Rejected trap preserves charge"),M.CanAfford(I,true));
        M.A[I].Pinch=M.Data[I].UltimateArmS;
        TestTrue(TEXT("Solo trap binds an available outlet"),M.Commit(I,Aim) && M.RelayReceiver==Helpers[0]);

        Setup(TEXT("VanishingAct"));
        const auto Defense=M.Opponents(I);
        const int Mark=TrioUltimates::Bind(M,I,{});
        if (!TestEqual(TEXT("Nearest pressure at press"),Mark,Defense.Last())) continue;
        if (!TestTrue(TEXT("Pivot locks at commit"),M.Commit(I,{}) && M.A[I].TargetMark==Mark &&
            M.RelayReceiver==INDEX_NONE)) continue;
        M.A[Mark].P=-M.Rim(M.Team);
        M.Travel(M.Duration);
        TestEqual(TEXT("No retarget when the mark backs away"),TrioUltimates::VictimMask(M,I),1<<Mark);
        const auto& Timing=M.Data[I].UltimateTiming;
        M.Elapsed=(Timing.SpinStart+Timing.SpinEnd)*.5f;
        M.Z=M.T.Hand;
        for (int J:Defense) if (J!=Mark) M.A[J].P=M.Ball+V2(0,.5);
        M.UltimateReaches(Frame);
        TestEqual(TEXT("Help cannot take the missing mark's reach"),int(M.UltimateReached),0);
        M.A[Mark].P=M.Ball-V2(0,.5);
        M.UltimateReaches(Frame);
        TestEqual(TEXT("Returning mark can still reach"),int(M.UltimateReached),1<<Mark);
        M.A[I].TargetMark=Helpers[0];
        TestEqual(TEXT("Friendly slot cannot reach"),TrioUltimates::VictimMask(M,I),0);

        Setup(TEXT("NoFlyZone"));
        M.Origin=M.Rim(M.Team)-M.Rim(M.Team).GetSafeNormal()*9;
        TestFalse(TEXT("Outside jumper is safe"),M.Commit(I,{}));
        Setup(TEXT("ShortCircuit"));
        M.Elapsed=M.Duration;
        TestFalse(TEXT("Falling ball is safe"),M.Commit(I,{}));
        M.Phase=EPlay::Carry;
        M.A[M.Owner].Committed=true;
        TestTrue(TEXT("Committed handler can be stripped"),M.Commit(I,{}) && M.Stopped==Defense.Last());

        Setup(TEXT("DoubleTake"));
        if (!TestTrue(TEXT("Double Take press"),M.Commit(I,{}))) continue;
        M.Travel(M.Duration);
        const auto& D=M.Data[I];
        auto Peak=M;
        Peak.SeekFinish(I,D.UltimateTiming.FakePeak);
        const V2 At=Peak.A[I].P;
        M.A[Defense[0]].P=At+V2(0,D.UltimateRadiusM);
        M.A[Defense[1]].P=At-V2(0,D.UltimateRadiusM+.02);
        for (int J:Defense) if (J!=Defense[0] && J!=Defense[1])
        {
            M.A[J].P=At+V2(0,1);
            M.A[J].Air=.1f;
        }
        M.Travel(D.UltimateTiming.FakePeak-D.UltimateTellS+.01f);
        TestTrue(TEXT("Peak excludes an escape"),M.A[Defense[0]].NormalJump && !M.A[Defense[1]].Air);
        if (Defense.Num()>2) TestEqual(TEXT("Peak preserves an existing jump"),M.A[Defense[2]].Air,.1f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FK2Lane,"T3.TrioUltimates.MovingRelay",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FK2Lane::RunTest(const FString&)
{
    for (int Size:{2,3})
    {
        const int Target=Size-1, Guard=2*Size-1;
        FName Names[FMatch::MaxPlayers]={"ishani_menon","amara_okafor","mina_takahashi","dani_reyes","val_kovacs"};
        Names[Target]="ji_yeon_park";
        Names[Guard]="soraia_vance";
        FMatch M;
        M.Start(-1,119,Names,180,true,FString(),Size);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=2;
        // 3v3 arc cap: Spotlight is thrown from inside the arc; the guard keeps the same spot on the lane.
        const double Out=Size==3 ? 5.5 : 10.;
        M.A[0].P=M.Ball=M.Rim(0)-V2(Out,0);
        for (int J:M.Teammates(0)) M.A[J].P=M.Rim(0)-V2(1,J==Target ? -3 : 3);
        M.A[Guard].P=M.A[0].P+V2((Out-1.)*5./9.,2);
        M.A[Guard].Face=(M.Ball-M.A[Guard].P).GetSafeNormal();
        for (int J:{0,Guard}) M.A[J].Meter=M.ChargeCost(J,true);
        if (!TestTrue(TEXT("Spotlight selects Ji-Yeon"),M.Commit(0,V2(0,1)) && M.RelayReceiver==Target)) continue;
        const int Id=M.Id;
        const V2 Start=M.A[Target].P;
        TestTrue(TEXT("Initial tell is interceptable"),M.CanUltimate(Guard,{}));
        M.RelayReceiver=INDEX_NONE;
        TestFalse(TEXT("No lane without a binding"),M.CanUltimate(Guard,{}));
        M.RelayReceiver=Target;
        M.A[Target].P=M.Origin+V2(M.Data[Guard].UltimateMinLengthM-.01,0);
        TestFalse(TEXT("Shortening the pass closes Dead Angle"),M.Commit(Guard,{}));
        M.A[Target].P=Start-V2(1,0);
        auto Answer=M;
        TestTrue(TEXT("One steal and outlet"),Answer.Commit(Guard,{}) && Answer.Stopped==0 &&
            Answer.IsTeammate(Guard,Answer.Owner) && Answer.Id==Id+1 && !Answer.Ultimate);
        M.Travel(M.Duration);
        TestTrue(TEXT("Release refreshes the selected feet and closes the counter"),M.Owner==Target &&
            M.FeedSpot==M.A[Target].P && !M.Commit(Guard,{}));
        TestEqual(TEXT("Receiving a lob does not inherit the receiver's pivot kit"),
            TrioUltimates::VictimMask(M,M.Owner),M.TeamMask(1));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FK2Horn,"T3.TrioUltimates.FinalRelease",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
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
            M.Id==Id && !M.Charge(I,true));
    }
    return true;
}
}
#endif

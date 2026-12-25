#include "Match.h"
#include "DribbleRead.h"
#include "FrameMods.h"
#include "ShotOpenness.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// One resolution for every dribble move (DribbleRead.h), measured through the live FMatch::Step
// path: B from the handler against a set defender in front, human or AI on either side.
namespace DribbleReadTest
{
enum class EDef : uint8 { Ai, Read, Bite, Hard, StealIn, StealLate };
static const TCHAR* DefName(EDef D)
{
    switch (D)
    {
    case EDef::Ai: return TEXT("ai");
    case EDef::Read: return TEXT("perfect read");
    case EDef::Bite: return TEXT("bite the fake");
    case EDef::Hard: return TEXT("hard bite");
    case EDef::StealIn: return TEXT("steal in window");
    default: return TEXT("steal mistimed");
    }
}

struct FCase
{
    int Gap=0;
    bool Lock=false, Sig=false, AiHandler=false;
    EDef Def=EDef::Ai;
};

struct FTally
{
    int Moves=0, Stays=0, Bites=0, Terrible=0, Turnover=0;
    int Steals=0, Fumbles=0, Held=0, Missed=0, Attempts=0, ReadTrue=0, Untargeted=0, Locked=0;
    // Why a reach whiffed: outside the exposure timing, or out of reach (range, facing, shielded hand).
    int MissWindow=0, MissReach=0, Signed=0;
    // Exact contact trace from Steal() (FGuardRead::Contact*): when each reach landed against
    // the exposure window, the ball hand, and which CanPoke term failed.
    int Contacts=0, Early=0, Inside=0, Late=0, LeftHand=0, Why[6]={};
    // Press-age evidence: AI reaches that left, their age against the reaction, and any early one.
    int Presses=0, EarlyPresses=0;
    float PressSum=0, ReactSum=0, MinLead=100;
    float AgeMinusOpen=0, Open=0, Close=0;
    TMap<FName,int> Clips;
    // Per-move evidence: moves, stays, bites (incl. misses), terribly, steals, fumbles, attempts, presses.
    TMap<FName,TArray<int>> ByClip;
    float Pct(int N) const { return Moves ? 100.f*N/Moves : 0.f; }
};

static FMatch MakeBase()
{
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=3;
    return M;
}

static void Run(const FMatch& Base,const FCase& Case,int Trial,FTally& Out)
{
    constexpr float Dt=1.f/60;
    FMatch M=Base;
    M.LocalTeams=true;
    for (int K=0;K<M.PlayerCount();++K) { M.Cpu[K]=true; M.Script[K]={}; }
    const int J=M.Opponents(0)[0];
    M.Cpu[0]=false;
    M.Cpu[J]=Case.Def==EDef::Ai;
    // Paired trials: every AI condition draws the same streams for trial K (common random
    // numbers), so a modifier row differs from Even by the modifier, not by its seed.
    const int Seed=7919*Trial+13*int(Case.Def);
    M.Rand.Initialize(Seed);
    M.HandleRolls.Initialize(Seed^0x1111);
    M.BiteRolls.Initialize(Seed^0x2222);
    M.ReadRolls.Initialize(Seed^0x3333);
    // Guard frame on both sides: the move table, without forwards' plain-dribble exposure.
    M.A[0].ForwardRig=M.A[J].ForwardRig=false;
    // Exact equality at gap 0: Handle == Guard and Pace == Pace.
    // One handler athlete for every condition, so the LT+B row's matched control is the same
    // athlete without LT. Her SigDribble (InAndOut) plays at Handle 60, as every Signature Move
    // plays at any rating.
    M.Data[0].Id="dani_reyes";
    M.Data[0].Handle=60+Case.Gap/2;
    M.Data[J].Steal=60-Case.Gap/2;
    M.Data[J].Pace=M.Data[0].Pace;
    auto& H=M.A[0];
    auto& Q=M.A[J];
    const V2 Rim=M.Rim(0), Out2=(V2(0,0)-Rim).GetSafeNormal(), Side(-Out2.Y,Out2.X);
    H.P=Rim+Out2*7.;
    H.Face=-Out2;
    H.Velocity={};
    H.Fuel=80;
    H.Mark=J;
    // AI conditions play a representative B context mix, mirrored: neutral B in reach (Between),
    // neutral B from 1.4 m (Quick), and B with the stick away from her (StepBack), each from
    // either hand. B and LT+B only: no right-stick moves (director, r13). Scripted defenders keep
    // the one Between geometry their assertions describe.
    const int Variant=Case.Def==EDef::Ai ? Trial%6 : 0;
    const int Kind=Case.Sig ? 0 : Variant%3;
    H.Left=Variant>=3;
    Q.P=H.P-Out2*(Kind==1 ? 1.4 : 1.);
    Q.Face=Out2;
    Q.Velocity={};
    Q.Stance=Q.Plant=1.f;
    Q.Mark=0;
    int Slot=0;
    for (int K=0;K<M.PlayerCount();++K)
        if (K!=0 && K!=J)
        {
            const double Lane=Slot%2 ? 1. : -1.;
            M.A[K].P=Rim+Out2*(3.+2.*(Slot/2))+Side*(Lane*6.);
            M.A[K].Velocity={};
            ++Slot;
        }
    const int Before=H.Turnovers;
    auto Force=[&]
    {
        if (!Case.Lock) return;
        Q.GuardState.Handler=M.Owner;
        Q.GuardState.RunTarget=-1;
    };
    for (int K=0;K<6;++K) { Force(); M.Step(Dt,{}); }
    FCommands Press;
    Press.Pick=true;
    if (Kind==2) Press.Move=Out2;
    Press.SigHeld=Case.Sig;
    M.Script[0]=Press;
    Force();
    // The AI plans on the first tick it sees the move, before lockdown assist runs.
    if (Case.Lock) Out.Locked+=M.IsLockedDown(J);
    M.Step(Dt,{});
    Force();
    M.Script[0]={};
    if (Case.AiHandler) M.Cpu[0]=true;
    const float Serial=H.LastCross;
    if (!H.CrossAge || H.TargetMark!=J)
    {
        ++Out.Untargeted;
        if (!H.CrossAge) return;
    }
    ++Out.Moves;
    Out.Signed+=H.SigMove==SigMoves::EMove::Handle;
    Out.Clips.FindOrAdd(H.MoveClip)++;
    const FName Clip=H.MoveClip;
    const auto& R=M.T.DefenderReads;
    bool Lost=false, Fumble=false, Bite=false, Severe=false, Held=false, Missed=false, Pressed=false;
    int After=0;
    bool FireWindow=true, FireReach=true;
    for (int K=0;K<180;++K)
    {
        if (Q.Reach>0 && Q.Reach-Dt<=.0001f)
        {
            FireWindow=M.Owner==0 && M.Window(0,Q.Reach);
            FireReach=M.Owner==0 && M.CanPoke(J,H.P,Q.Reach,true);
        }
        if (Case.Def!=EDef::Ai)
        {
            // A scripted human defender on the same command path.
            FCommands C;
            if (H.CrossAge && H.LastCross==Serial)
            {
                const auto& D=M.MoveTiming(H.MoveClip);
                const V2 Fake=H.Read.Fake;
                const bool Reacting=H.CrossAge>=D.SellS+.05f;
                if (Case.Def==EDef::Read && Reacting) C.Move=-Fake*.6;
                if ((Case.Def==EDef::Bite || Case.Def==EDef::Hard) && Reacting && !H.Read.Resolved)
                {
                    C.Move=Fake;
                    C.Turbo=Case.Def==EDef::Hard;
                }
                if (Case.Def==EDef::StealIn && !Pressed && M.CanPoke(J,H.P,M.T.Poke)) C.Reach=Pressed=true;
                if (Case.Def==EDef::StealLate && !Pressed && H.CrossAge>=D.FirstExposureSEnd+.05f) C.Reach=Pressed=true;
            }
            M.Script[J]=C;
        }
        M.Step(Dt,{});
        if (H.Read.Won && !Bite && !Severe)
        {
            Severe=R.TotallyBit.Contains(Q.Bite.Clip);
            Bite=!Severe;
        }
        if (Q.Whiff>0)
        {
            if (Q.Whiff>=M.T.Miss*.75f && !Missed)
            {
                Missed=true;
                Out.MissWindow+=!FireWindow;
                Out.MissReach+=FireWindow && !FireReach;
            }
            else Held=true;
        }
        if (M.Phase==EPlay::Loose && !Q.Reach) Fumble=true;
        if (M.Team!=M.TeamOf(0) || M.A[0].Turnovers>Before)
        {
            Lost=true;
            break;
        }
        if (!H.CrossAge && !H.Extra && ++After>20) break;
    }
    const auto& G=Q.GuardRead;
    if (G.ContactAge>=0)
    {
        ++Out.Contacts;
        Out.AgeMinusOpen+=G.ContactAge-G.ContactOpen;
        Out.Open=G.ContactOpen;
        Out.Close=G.ContactClose;
        (G.ContactAge<G.ContactOpen-UE_KINDA_SMALL_NUMBER ? Out.Early : G.ContactAge>G.ContactClose+UE_KINDA_SMALL_NUMBER ? Out.Late : Out.Inside)++;
        Out.LeftHand+=G.ContactLeft;
        for (int B=0;B<6;++B) Out.Why[B]+=(G.MissWhy>>B)&1;
    }
    if (Case.Def==EDef::Ai && G.Move==Serial)
    {
        if (G.PressedAt>=0)
        {
            ++Out.Presses;
            Out.PressSum+=G.PressedAt;
            Out.ReactSum+=G.ReactAge;
            Out.MinLead=FMath::Min(Out.MinLead,G.PressedAt-G.ReactAge);
            Out.EarlyPresses+=G.PressedAt<G.ReactAge-1e-4f;
        }
        Out.ReadTrue+=G.Choice==0;
        Out.Attempts+=G.PressAge>=0;
    }
    {
        auto& Row=Out.ByClip.FindOrAdd(Clip);
        if (Row.Num()<8) Row.SetNumZeroed(8);
        ++Row[0];
        Row[1]+=!Lost && !Severe && !Bite && !Missed;
        Row[2]+=!Lost && !Severe && (Bite || Missed);
        Row[3]+=!Lost && Severe;
        Row[4]+=Lost && !Fumble;
        Row[5]+=Lost && Fumble;
        Row[6]+=Case.Def==EDef::Ai && G.Move==Serial && G.PressAge>=0;
        Row[7]+=Case.Def==EDef::Ai && G.Move==Serial && G.PressedAt>=0;
    }
    Out.Held+=Held && !Missed;
    Out.Missed+=Missed;
    if (Lost)
    {
        ++Out.Turnover;
        (Fumble ? Out.Fumbles : Out.Steals)++;
    }
    else if (Severe) ++Out.Terrible;
    else if (Bite || Missed) ++Out.Bites;
    else ++Out.Stays;
}

static FString Label(const FCase& C)
{
    return FString::Printf(TEXT("%s gap=%+d%s%s%s"),DefName(C.Def),C.Gap,C.Lock ? TEXT(" lockdown") : TEXT(""),
        C.Sig ? TEXT(" LT+B") : TEXT(""),C.AiHandler ? TEXT(" ai-handler") : TEXT(" human-handler"));
}

static FTally Measure(const FMatch& Base,const FCase& Case,int Trials)
{
    FTally T;
    for (int K=0;K<Trials;++K) Run(Base,Case,K,T);
    FString Clips;
    for (const auto& Pair : T.Clips) Clips+=FString::Printf(TEXT(" %s:%d"),*Pair.Key.ToString(),Pair.Value);
    UE_LOG(LogTemp,Display,TEXT("DRIBBLE OUTCOMES %s moves=%d stays=%.1f bites=%.1f terribly=%.1f turnover=%.1f | steals=%d fumbles=%d held=%d missed=%d readTrue=%d attempts=%d untargeted=%d locked=%d missWindow=%d missReach=%d sig=%d |%s"),
        *Label(Case),T.Moves,T.Pct(T.Stays),T.Pct(T.Bites),T.Pct(T.Terrible),T.Pct(T.Turnover),
        T.Steals,T.Fumbles,T.Held,T.Missed,T.ReadTrue,T.Attempts,T.Untargeted,T.Locked,T.MissWindow,T.MissReach,T.Signed,*Clips);
    UE_LOG(LogTemp,Display,TEXT("DRIBBLE CONTACT %s contacts=%d early=%d inside=%d late=%d window=[%.3f,%.3f] meanAgeMinusOpen=%.3f leftHand=%d | why victim=%d state=%d window=%d hand=%d range=%d facing=%d"),
        *Label(Case),T.Contacts,T.Early,T.Inside,T.Late,T.Open,T.Close,T.Contacts ? T.AgeMinusOpen/T.Contacts : 0.f,T.LeftHand,
        T.Why[0],T.Why[1],T.Why[2],T.Why[3],T.Why[4],T.Why[5]);
    for (const auto& Pair : T.ByClip)
    {
        const auto& R=Pair.Value;
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE MOVE %s clip=%s moves=%d stays=%d bites=%d terribly=%d steals=%d fumbles=%d attempts=%d presses=%d"),
            *Label(Case),*Pair.Key.ToString(),R[0],R[1],R[2],R[3],R[4],R[5],R[6],R[7]);
    }
    UE_LOG(LogTemp,Display,TEXT("DRIBBLE PRESS %s presses=%d early=%d meanPress=%.3f meanReact=%.3f minLead=%.3f"),
        *Label(Case),T.Presses,T.EarlyPresses,T.Presses ? T.PressSum/T.Presses : 0.f,T.Presses ? T.ReactSum/T.Presses : 0.f,T.Presses ? T.MinLead : 0.f);
    return T;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDribbleOutcomesTest,"T3.Rules.DribbleOutcomes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDribbleOutcomesTest::RunTest(const FString&)
{
    using namespace DribbleReadTest;
    const FMatch Base=MakeBase();
    constexpr int Trials=200;
    // AI defenders through the shared path: rating gaps, lockdown, the signature edge.
    TMap<int,FTally> ByGap;
    for (int Gap:{-20,-10,0,10,20}) ByGap.Add(Gap,Measure(Base,{Gap},Trials));
    const FTally Lock=Measure(Base,{0,true},Trials);
    const FTally Sig=Measure(Base,{0,false,true},Trials);
    const FTally AiHandler=Measure(Base,{0,false,false,true},Trials);
    const FTally& Even=ByGap[0];
    // Regression: an AI reach never leaves before the defender has reacted to the move.
    int Early=Lock.EarlyPresses+Sig.EarlyPresses+AiHandler.EarlyPresses, Presses=Lock.Presses+Sig.Presses+AiHandler.Presses;
    for (const auto& Pair : ByGap) { Early+=Pair.Value.EarlyPresses; Presses+=Pair.Value.Presses; }
    TestEqual(FString::Printf(TEXT("No AI press before its reaction (%d presses)"),Presses),Early,0);
    TestTrue(TEXT("Moves were played"),Even.Moves>=Trials*9/10);
    TestTrue(FString::Printf(TEXT("Even ratings near 50/25/5/20 (%.1f/%.1f/%.1f/%.1f)"),
        Even.Pct(Even.Stays),Even.Pct(Even.Bites),Even.Pct(Even.Terrible),Even.Pct(Even.Turnover)),
        FMath::Abs(Even.Pct(Even.Stays)-50)<=10 && FMath::Abs(Even.Pct(Even.Bites)-25)<=8 &&
        FMath::Abs(Even.Pct(Even.Terrible)-5)<=4 && FMath::Abs(Even.Pct(Even.Turnover)-20)<=7);
    const FTally& Elite=ByGap[20];
    const FTally& Weak=ByGap[-20];
    TestTrue(TEXT("An elite handler gets more bites and fewer turnovers"),
        Elite.Pct(Elite.Bites+Elite.Terrible)>Even.Pct(Even.Bites+Even.Terrible)+8 && Elite.Pct(Elite.Turnover)<Even.Pct(Even.Turnover)-5);
    TestTrue(TEXT("A weak handler gets fewer bites and more turnovers"),
        Weak.Pct(Weak.Bites+Weak.Terrible)<Even.Pct(Even.Bites+Even.Terrible)-8 && Weak.Pct(Weak.Turnover)>Even.Pct(Even.Turnover)+5);
    TestTrue(TEXT("Lockdown pushes toward stays and turnovers"),
        Lock.Pct(Lock.Bites+Lock.Terrible)<Even.Pct(Even.Bites+Even.Terrible) && Lock.Pct(Lock.Turnover)>Even.Pct(Even.Turnover));
    TestTrue(FString::Printf(TEXT("LT+B plays a paid Signature Move (%d of %d)"),Sig.Signed,Sig.Moves),Sig.Moves>0 && Sig.Signed>=Sig.Moves*9/10);
    TestTrue(TEXT("The signature edge is modest and favourable"),
        Sig.Pct(Sig.Turnover)<=Even.Pct(Even.Turnover) && Sig.Pct(Sig.Bites+Sig.Terrible)>=Even.Pct(Even.Bites+Even.Terrible));
    TestTrue(TEXT("No AI-only roll: the AI handler seat resolves like the human one"),
        FMath::Abs(AiHandler.Pct(AiHandler.Turnover)-Even.Pct(Even.Turnover))<=8);

    // Scripted human defenders, against human and AI handlers.
    constexpr int Scripted=60;
    for (bool Ai:{false,true})
    {
        FCase C;
        C.AiHandler=Ai;
        C.Def=EDef::Read;
        const FTally Read=Measure(Base,C,Scripted);
        TestTrue(Label(C)+TEXT(": a perfect read stays"),Read.Moves>0 && !Read.Bites && !Read.Terrible && !Read.Steals);
        C.Def=EDef::Bite;
        const FTally Bite=Measure(Base,C,Scripted);
        TestTrue(Label(C)+TEXT(": biting the fake is beaten"),Bite.Moves>0 && Bite.Bites>=Bite.Moves-Bite.Fumbles && !Bite.Terrible);
        C.Def=EDef::Hard;
        const FTally Hard=Measure(Base,C,Scripted);
        TestTrue(Label(C)+TEXT(": a turbo commit bites terribly"),Hard.Moves>0 && Hard.Terrible>=Hard.Moves-Hard.Fumbles);
        C.Def=EDef::StealIn;
        const FTally In=Measure(Base,C,Scripted);
        FMatch Equal=Base;
        const int J=Equal.Opponents(0)[0];
        Equal.Data[0].Handle=Equal.Data[J].Steal=60;
        Equal.Data[J].Pace=Equal.Data[0].Pace;
        const float Strip=100.f*DribbleRead::StripChance(Equal,0,J);
        TestTrue(FString::Printf(TEXT("%s: a reach in the window strips near %.0f%% (%d steals, %d held of %d)"),
            *Label(C),Strip,In.Steals,In.Held,In.Moves),
            In.Moves>0 && In.Steals>0 && In.Held>0 && !In.Bites && !In.Terrible);
        C.Def=EDef::StealLate;
        const FTally Late=Measure(Base,C,Scripted);
        TestTrue(Label(C)+TEXT(": a mistimed reach is the handler's advantage"),
            Late.Moves>0 && !Late.Steals && Late.Missed+Late.Terrible>=Late.Moves-Late.Fumbles);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrameModsHandleTest,"T3.Rules.FrameModsHandle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrameModsHandleTest::RunTest(const FString&)
{
    // Frame tuning, Handle side (BASKETBALL_FIRST.md "Frame tuning", FRAME_BALANCE.md 1).
    const auto& Fwd=FrameMods(true);
    const auto& Grd=FrameMods(false);
    TestTrue(TEXT("Forward row"),Fwd.HandleDelta==-12 && Fwd.PlainDribbleExposed && FMath::IsNearlyEqual(Fwd.FumbleCap,.35f));
    TestTrue(TEXT("Guards are unchanged"),Grd.HandleDelta==0 && !Grd.PlainDribbleExposed && Grd.FumbleCap==1.f &&
        Grd.PassSpeedScale==1.f && Grd.BlockReachM==0.f && Grd.SealBonus==0.f);
    TestEqual(TEXT("Effective and rated Handle round-trip"),RatedHandle(EffectiveHandle(55,true),true),55);
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Roster"),Roster)) return false;
    for (int I=0;I<M.PlayerCount();++I)
    {
        const auto* Row=Roster->FindRow<FAthleteRow>(M.Data[I].Id,TEXT("FrameMods"));
        if (Row && !M.Data[I].Id.IsNone())
            TestEqual(*FString::Printf(TEXT("%s plays at effective Handle"),*M.Data[I].Id.ToString()),
                M.Data[I].Handle,EffectiveHandle(Row->Handle,Row->AppliesHandlePenalty(M.A[I].ForwardRig)));
        TestEqual(TEXT("Card frame matches the rig"),IsForwardHero(M.Data[I].Id),M.A[I].ForwardRig);
    }
    // Plain dribble under lockdown: a forward is exposed for PlainWindowS after each bounce, a guard never.
    M.Gain(0);
    M.Live=3;
    const int J=M.Opponents(0)[0];
    auto Setup=[&](FMatch& G,bool Forward,double Gap,float Phase)
    {
        auto& H=G.A[0];
        auto& Q=G.A[J];
        H.ForwardRig=Forward;
        H.CrossAge=H.Lay=H.Extra=0;
        H.Committed=false;
        const V2 In=(G.Rim(0)-H.P).GetSafeNormal();
        Q.P=H.P+In*Gap;
        Q.Face=-In;
        Q.Velocity=H.Velocity={};
        Q.GuardState.Handler=G.Owner;
        Q.GuardState.RunTarget=-1;
        G.Dribbling=true;
        G.DribbleBeat.Phase=Phase;
    };
    const float Rate=CarryBounce::TravelRate(0.f);
    const float Early=.5f*DribbleRead::Rules().PlainWindowS*Rate, Late=(DribbleRead::Rules().PlainWindowS+.1f)*Rate;
    {
        FMatch G=M;
        Setup(G,true,.8,Early);
        TestTrue(TEXT("Locked-down forward is exposed just after the bounce"),G.IsLockedDown(J) && DribbleRead::PlainOpen(G,0,0) && G.Window(0,0));
        Setup(G,true,.8,Late);
        TestFalse(TEXT("Closed later in the bounce"),DribbleRead::PlainOpen(G,0,0));
        Setup(G,false,.8,Early);
        TestFalse(TEXT("A guard has no plain-dribble exposure"),DribbleRead::PlainOpen(G,0,0) || G.Window(0,0));
        Setup(G,true,1.2,Early);
        TestFalse(TEXT("Beyond PlainEngageM is not exposed"),DribbleRead::PlainOpen(G,0,0));
        Setup(G,true,.8,Early);
        G.A[0].CrossAge=UE_SMALL_NUMBER;
        TestFalse(TEXT("A move ends plain exposure"),DribbleRead::PlainOpen(G,0,0));
    }
    {
        FMatch G=M;
        G.Data[0].Handle=40;
        G.Data[J].Steal=60;
        TestTrue(TEXT("Plain strip formula"),FMath::IsNearlyEqual(DribbleRead::PlainStripChance(G,0,J),.18f,.001f));
        G.Data[J].Steal=99;
        TestTrue(TEXT("Plain strip clamps at 30%"),FMath::IsNearlyEqual(DribbleRead::PlainStripChance(G,0,J),.30f,.001f));
    }
    {
        // One roll per bounce: the second poke in the same bounce is an ordinary miss.
        FMatch G=M;
        Setup(G,true,.8,Early);
        G.A[0].PlainRolledAt=DribbleRead::BounceAt(G,0);
        auto& Q=G.A[J];
        Q.Victim=G.Owner;
        Q.Reach=0;
        G.Steal(J);
        TestTrue(TEXT("Only one poke roll per bounce"),G.Owner==0 && Q.Whiff>=G.T.Miss*.99f);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEarnedSpaceTest,"T3.Rules.EarnedSpace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FEarnedSpaceTest::RunTest(const FString&)
{
    // Earned space (BASKETBALL_FIRST.md "Shot openness"): ShotOpenness::Earned on the bitten defender.
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=3;
    const auto& R=DribbleRead::Rules();
    const int J=M.Opponents(0)[0], K=M.Opponents(0)[1];
    auto& H=M.A[0];
    auto& Q=M.A[J];
    auto Place=[&](double Gap,bool Facing)
    {
        const V2 In=(M.Rim(0)-H.P).GetSafeNormal();
        Q.P=H.P+In*Gap;
        Q.Face=Facing ? -In : In;
        Q.Bite={};
    };
    TestEqual(TEXT("No window before a bite"),ShotOpenness::Earned(M,J).Scale,1.f);
    DribbleRead::Earn(M,J,false,1);
    auto E=ShotOpenness::Earned(M,J);
    TestTrue(TEXT("A bite scales his contest"),FMath::IsNearlyEqual(E.Scale,R.EarnBitesScale) &&
        FString(E.Source)==TEXT("bites") && FMath::IsNearlyEqual(E.Until,M.Live+R.EarnBitesS));
    TestEqual(TEXT("Only the defender who bit"),ShotOpenness::Earned(M,K).Scale,1.f);
    M.Live+=.3f;
    DribbleRead::Earn(M,J,true,1);
    E=ShotOpenness::Earned(M,J);
    TestTrue(TEXT("A new bite refreshes, never stacks"),FMath::IsNearlyEqual(E.Scale,R.EarnTerriblyScale) &&
        FString(E.Source)==TEXT("bites terribly") && FMath::IsNearlyEqual(E.Until,M.Live+R.EarnTerriblyS));
    // Back within EarnRecoverM and facing ends it early, after he has been away; it stays ended.
    Place(R.EarnRecoverM+.5,true);
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Still beaten while away"),ShotOpenness::Earned(M,J).Scale<1.f);
    Place(R.EarnRecoverM-.2,false);
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Close but not facing is not back"),ShotOpenness::Earned(M,J).Scale<1.f);
    Place(R.EarnRecoverM-.2,true);
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Back and facing ends it"),ShotOpenness::Earned(M,J).Scale,1.f);
    Place(R.EarnRecoverM+.5,true);
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Ended stays ended"),ShotOpenness::Earned(M,J).Scale,1.f);
    // Expiry at Until.
    DribbleRead::Earn(M,J,false,1);
    M.Live+=R.EarnBitesS+.01f;
    TestEqual(TEXT("Window ends at Until"),ShotOpenness::Earned(M,J).Scale,1.f);
    // Catch-fake sources: a jab, and a pump fake once he lunges.
    DribbleRead::Earn(M,J,false,2);
    TestEqual(TEXT("Jab label"),FString(ShotOpenness::Earned(M,J).Source),FString(TEXT("jab")));
    Q.Bite.Lunge=1;
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Pump label"),FString(ShotOpenness::Earned(M,J).Source),FString(TEXT("pump")));
    // A held-ball pump fake: a defender who leaves his feet bit it terribly.
    Q.EarnedBite={};
    Q.Bite={};
    H.Pose="PumpFake";
    H.PoseTime=.3f;
    Q.Air=.2f;
    DribbleRead::TrackEarned(M);
    E=ShotOpenness::Earned(M,J);
    TestTrue(TEXT("Jumping at a pump fake"),FString(E.Source)==TEXT("pump") && FMath::IsNearlyEqual(E.Scale,R.EarnTerriblyScale) &&
        FMath::IsNearlyEqual(E.Until,M.Live+R.EarnTerriblyS));
    const float PumpUntil=E.Until;
    M.Live+=.1f;
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Still airborne does not extend it"),FMath::IsNearlyEqual(ShotOpenness::Earned(M,J).Until,PumpUntil));
    Q.Air=0;
    H.Pose=NAME_None;
    H.PoseTime=0;
    // Screens: caught for the rest of the span, laid out terribly.
    auto& S=M.A[K];
    S.EarnedBite={};
    S.Bowl.ScreenId=M.Id;
    S.Bowl.ScreenLeft=.6f;
    S.Bowl.ScreenResult=EScreenResult::Caught;
    DribbleRead::TrackEarned(M);
    E=ShotOpenness::Earned(M,K);
    TestTrue(TEXT("Caught on a screen"),FString(E.Source)==TEXT("screen") && FMath::IsNearlyEqual(E.Scale,R.EarnBitesScale) &&
        FMath::IsNearlyEqual(E.Until,M.Live+.6f));
    S.EarnedBite={};
    S.Bowl.ScreenResult=EScreenResult::LaidOut;
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Laid out on a screen"),FMath::IsNearlyEqual(ShotOpenness::Earned(M,K).Scale,R.EarnTerriblyScale));
    S.EarnedBite={};
    S.Bowl.ScreenResult=EScreenResult::Over;
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Fighting over a screen earns nothing"),ShotOpenness::Earned(M,K).Scale,1.f);
    S.Bowl={};
    UE_LOG(LogTemp,Display,TEXT("EARNED SPACE bites=x%.2f/%.2fs terribly=x%.2f/%.2fs recover=%.2fm facingCos=%.2f"),
        R.EarnBitesScale,R.EarnBitesS,R.EarnTerriblyScale,R.EarnTerriblyS,R.EarnRecoverM,ShotOpenness::FacingCos);
    return true;
}
#endif

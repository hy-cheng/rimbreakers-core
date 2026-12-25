#include "AITendencies.h"
#include "TripleThreat.h"
#include "Scouting.h"
#include "ShotOpenness.h"
#include "AITripleThreat.h"
#include "AIAdvantage.h"
#include "CourtReport.h"
#include "Misc/ConfigCacheIni.h"

namespace TripleThreat
{
void FRules::Load()
{
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("PerimeterM"),PerimeterM,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("StandingMps"),StandingMps,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("VisibleS"),VisibleS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("HighHandle"),HighHandle,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("HighUse"),HighUse,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("LowUse"),LowUse,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("ReadUse"),ReadUse,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("MaxReadS"),MaxReadS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("SettleS"),SettleS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("PumpS"),PumpS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("JabS"),JabS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("ReadS"),ReadS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("ChainChance"),ChainChance,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("RangeFloor"),RangeFloor,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("RangeFull"),RangeFull,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("DeepPenaltyPerM"),DeepPenaltyPerM,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("PumpChance"),PumpChance,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("DisciplineGuard"),DisciplineGuard,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("DisciplineSlope"),DisciplineSlope,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("StancePenalty"),StancePenalty,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("SpentBonus"),SpentBonus,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("FakeQuality"),FakeQuality,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("TimingBonus"),TimingBonus,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("RepeatScale"),RepeatScale,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("WindowMinS"),WindowMinS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("WindowMaxS"),WindowMaxS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("SagM"),SagM,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("RetreatS"),RetreatS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("DriveS"),DriveS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("ShoulderS"),ShoulderS,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("ShoulderBias"),ShoulderBias,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("LaunchFraction"),LaunchFraction,GGameIni);
    GConfig->GetFloat(TEXT("TripleThreat"),TEXT("LungeM"),LungeM,GGameIni);
    ReadS=FMath::Clamp(ReadS,0.f,.2f);
    WindowMinS=FMath::Max(WindowMinS,ReadS+UE_KINDA_SMALL_NUMBER);
    WindowMaxS=FMath::Max(WindowMinS,WindowMaxS);
    HighHandle=FMath::Max(1.f,HighHandle);
    VisibleS=FMath::Clamp(VisibleS,0.f,SettleS);
    MaxReadS=FMath::Max(SettleS,MaxReadS);
    RepeatScale=FMath::Clamp(RepeatScale,0.f,1.f);
}

#if WITH_EDITOR
// Isolate a wing catch for editorcapture. Only stage the initial alignment
// and feed. Release the entire court to the live AI on receipt, including
// both decision and bite streams, defender movement and any help.
void Practice(FMatch& M,int I,FCommands& Command)
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("TripleThreatProof"));
    if (!Enabled || !M.Harness || M.Id!=1 || M.Live>=3 ||
        M.Owner!=M.First(M.Team) || (M.Phase!=EPlay::Carry && M.Phase!=EPlay::Pass)) return;
    const int Handler=M.Owner, Wing=Handler+1;
    const V2 In=M.Rim(M.Team).GetSafeNormal();
    const V2 Spot=M.Rim(M.Team)-In*5.7+V2(0,1.6);
    const V2 Feed=Spot-In*1.8-V2(0,4.8);
    auto& P=M.A[I];
    Command={};
    if (M.Live<1.7f && M.Phase==EPlay::Carry)
    {
        const int Lane=I%M.TeamSize;
        const bool Attack=M.TeamOf(I)==M.Team;
        const V2 Spacing=Lane==0 ? Feed : Lane==1 ? Spot : Spot-In*2+V2(0,3.8);
        const V2 At=Attack ? Spacing : Spacing+In*(Lane==0 ? 2. : 1.35);
        M.MoveBy(I,At-P.P,V2::Distance(At,P.P));
        P.Velocity={};
        P.Face=I==Handler ? (Spot-Feed).GetSafeNormal() : Attack ? In : -In;
        P.Mark=(I+M.TeamSize)%M.PlayerCount();
    }
    if (M.Live>=1.7f && M.Phase==EPlay::Carry && I==Handler)
    {
        Command.Pass=true;
        Command.PassTarget=Wing;
        Command.Move=(Spot-Feed).GetSafeNormal();
    }
}
#endif

float Threat(const FMatch& M,int I)
{
    const auto& R=M.ThreatRules;
    const float Deep=FMath::Max(0.f,float(V2::Distance(M.A[I].P,M.Rim(M.TeamOf(I))))-M.T.Arc);
    return FMath::SmoothStep(R.RangeFloor,R.RangeFull,M.Data[I].Range-Deep*R.DeepPenaltyPerM);
}

bool Guarded(const FMatch& M,int I)
{
    for (int J:M.RivalOrder(I))
    {
        const auto& Q=M.A[J];
        if (!Q.Down && !Q.Stun && !Q.Broken && !Q.Air && V2::Distance(Q.P,M.A[I].P)<=M.T.Pass.OpenM)
            return true;
    }
    return false;
}

static bool ReportCatch(const FMatch& M)
{
#if WITH_EDITOR
    static const bool Film=FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof"));
    if (Film) return true;
#endif
    return M.Harness;
}

static bool Manual(const FMatch& M,int I)
{
    return (M.Basics || M.LocalTeams) ? !M.Cpu[I] : I==M.Selected;
}

static bool Eligible(const FMatch& M,int I)
{
    return M.Phase==EPlay::Carry && M.Owner==I && M.IsTeammate(I,M.Passer) &&
        !M.Basics &&
        M.A[I].Free() && !M.A[I].DeadDribble && !M.A[I].Stun;
}

EMove Choose(const FMatch& M,int I,FCommands& Exit,bool* CanSettle, float* ShotHold)
{
    if (ShotHold) *ShotHold = 0;
    if (CanSettle) *CanSettle=false;
    const auto& S=M.ThreatState;
    if (!Eligible(M,I) || Manual(M,I) || (S.Move!=EMove::Catch && !S.Holding())) return EMove::None;
    const EMove Want=HoopsAI::PlanTripleThreat(M,I,Exit,CanSettle,ShotHold);
    if (S.Bit)
    {
        if (Want==EMove::Pass || (S.Move==EMove::Pump && Want==EMove::Shoot)) return Want;
        // The fake already beat the set defender. Budget the turbo step
        // at the normal sprint rate, without buying a second dribble move.
        const float LaunchCost=M.T.SprintCost*M.ThreatRules.ShoulderS;
        return M.BiteRecovery(M.A[S.Mark])>0 && M.A[I].Fuel>=LaunchCost ?
            EMove::BlowBy : EMove::Rip;
    }
    return Want;
}

const TCHAR* Label(EMove Move)
{
    switch (Move)
    {
        case EMove::Settle: return TEXT("Settle");
        case EMove::Jab: return TEXT("Jab");
        case EMove::Pump: return TEXT("Pump");
        case EMove::BlowBy: return TEXT("BlowBy");
        case EMove::Rip: return TEXT("Rip");
        case EMove::Pass: return TEXT("Pass");
        case EMove::Shoot: return TEXT("Shoot");
        case EMove::Retreat: return TEXT("Retreat");
        default: return TEXT("None");
    }
}

static void Sell(FMatch& M,int I,V2 Side)
{
    auto& S=M.ThreatState;
    const auto& R=M.ThreatRules;
    auto& H=M.A[I];
    auto& Q=M.A[S.Mark];
    const bool Pump=S.Move==EMove::Pump;
    const float Weight=Pump ? Threat(M,I) : 1.f;
    // A defender already moving into the sell is easier to turn than
    // a square one. Use the same lateral commitment cue as TrackRead.
    const V2 SellAxis=Pump ? (H.P-Q.P).GetSafeNormal() : Side;
    const bool Timed=(Q.Velocity|SellAxis)>M.T.DefenderReads.FakeSideSpeedMps;
    const float Quality=FMath::Min(1.f,R.FakeQuality+(Timed ? R.TimingBonus : 0.f))*Weight;
    H.Read={};
    H.Read.Fake=Side;
    H.TargetMark=S.Mark;
    const auto& B=M.T.DefenderReads;
    M.Odds=M.BreakChance(I,S.Mark,S.Fakes>1,Quality);
    H.Read.Severe=!Pump && M.Data[I].Handle-M.Data[S.Mark].Steal>=B.HandleMargin &&
        M.ThreatRolls.FRand()*100<B.AnkleBreakerPct;
    S.Rolled=true;
    S.Bit=M.ResolveRead(I,true);
    if (S.Bit)
    {
        const float Skill=FMath::Min(1.f,M.Data[I].Handle/R.HighHandle);
        const float Window=FMath::Lerp(R.WindowMinS,R.WindowMaxS,Quality*Skill);
        Q.Bite.Rate=FMath::Max(UE_SMALL_NUMBER,M.BiteRecovery(Q)/Window);
        Q.Bite.CatchSide=(Q.Bite.Facing^H.Read.Fake)>0 ? 1 : -1;
        Q.Bite.Scale=Pump ? 0.f : Skill;
        Q.Bite.Lunge=Pump ? Weight*Skill*R.LungeM : 0.f;
        Q.Lock=M.BiteRecovery(Q);
    }
    if (M.Harness) COURT_REPORT(TEXT("TT FAKE seed=%d live=%.3f actor=%d move=%s bit=%d id=%d handle=%d guard=%d mark=%d odds=%.2f lock=%.3f"),
        M.Audit.Seed,M.Live,I,Label(S.Move),int(S.Bit),M.Id,M.Data[I].Handle,M.Data[S.Mark].Steal,S.Mark,M.Odds,S.Bit ? Q.Lock : 0.f);
}

static void Drive(FMatch& M,int I,FCommands& C)
{
    const auto& S=M.ThreatState;
    const auto& R=M.ThreatRules;
    auto& H=M.A[I];
    const V2 In=(M.Rim(M.Team)-H.P).GetSafeNormal();
    const V2 Across(-In.Y,In.X);
    C={};
    C.Turbo=S.Move==EMove::BlowBy;
    if (S.Move==EMove::Retreat) C.Move=-In;
    else if (S.Move==EMove::Rip && !S.PopStride.IsNearlyZero() && S.Age<R.ShoulderS)
    {
        C.Move=S.PopStride;
        C.Turbo=H.Hot || H.Fuel>=M.T.DunkCost+M.T.SprintCost*(R.ShoulderS-S.Age);
    }
    else if (S.Fakes && S.Age<R.ShoulderS) C.Move=(In-Across*(S.Side*R.ShoulderBias)).GetSafeNormal();
    else C.Move=In;
    // At the boundary slide along the line instead of dribbling out of play.
    const V2 Goal=H.P+C.Move*M.Speed(I,C.Turbo)*R.ShoulderS;
    C.Move=(M.Bound(Goal)-H.P).GetSafeNormal();
    if (C.Turbo && !S.Age) H.GuardState.Reaction={}; // Act spends turbo per tick.
}

bool Resolve(FMatch& M,int I,FCommands& C,float Dt)
{
    auto& S=M.ThreatState;
    auto& H=M.A[I];
    const auto& R=M.ThreatRules;
    if (S.Move==EMove::None) return false;
    if (!Eligible(M,I)) { S={}; return false; }
    if (Manual(M,I))
    {
        if (S.Move==EMove::Pump)
        {
            S.Age+=Dt;
            if (S.Age<R.PumpS && !C.Pass && !C.Shoot) { C={}; return true; }
            H.PoseTime=0;
            S.Move=EMove::Settle;
            S.Age=R.PumpS;
        }
        // The human owns every input, including an edge buffered in flight.
        const bool Action=!C.Move.IsNearlyZero() || !C.Flick.IsNearlyZero() || C.Spin || C.Lob ||
            C.Stance || C.Palm || C.Turbo || C.Pass || C.Shoot || C.Release || C.Reach || C.Jump ||
            C.Ultimate || C.Special || C.SpecialUp || C.SigHeld || C.Post || C.Pick || C.PlainLob;
        const bool Catch=S.Move==EMove::Catch;
        const bool Hold=!Action && (Catch ? H.Velocity.Size()<R.StandingMps : S.Move==EMove::Settle);
        if (ReportCatch(M) && (Catch || !Hold))
            COURT_REPORT(TEXT("TT HUMAN seed=%d live=%.3f actor=%d id=%d catch=%d speed=%.3f action=%d used=%d age=%.3f"),
                M.Audit.Seed,M.Live,I,M.Id,int(Catch),H.Velocity.Size(),int(Action),int(Hold),S.Age);
        if (!Hold) { S={}; return false; }
        if (Catch)
        {
            S.Move=EMove::Settle;
            S.StartS=M.Live;
            S.Side=H.Left ? -1 : 1;
            H.Velocity={};
        }
        else S.Age+=Dt;
        return true;
    }
    S.Age+=Dt;
    if (S.Move==EMove::BlowBy || S.Move==EMove::Rip || S.Move==EMove::Retreat)
    {
        const bool Back=S.Move==EMove::Retreat;
        if (S.Move==EMove::BlowBy && !S.Past && ((H.P-M.A[S.Mark].P)|(M.Rim(M.Team)-H.P))>0)
        {
            S.Past=true;
            if (M.Harness) COURT_REPORT(TEXT("TT PAST seed=%d live=%.3f actor=%d id=%d mark=%d elapsed=%.3f"),
                M.Audit.Seed,M.Live,I,M.Id,S.Mark,S.Age);
        }
        // A pop keeps its outside stride for the same shoulder beat as a jab.
        // Then let the advantage planner steer around the recovering hip.
        // An unrelated pick must not cancel an ordinary receiver's rip.
        const auto& Plan=M.Plans[I];
        const bool Handoff=S.Move==EMove::Rip && !S.Fakes && Plan.Owner==I &&
            Plan.Id==M.Id && Plan.AdvantageUntil>M.Live && (HoopsAI::IsKickCatch(M,I) ||
                (!S.PopStride.IsNearlyZero() && S.Age>=R.ShoulderS));
        if (Handoff || S.Age>=(Back ? R.RetreatS : R.DriveS) || (!Back && (C.Pass || C.Shoot || C.Ultimate)))
        {
            S={};
            return false;
        }
        Drive(M,I,C);
        return true;
    }

    FCommands Exit;
    float CatchHold=0;
    EMove Next=EMove::None;
    if (S.Move==EMove::Catch)
    {
        S.Mark=M.NearestOpponent(I);
        S.Side=H.Left ? -1 : 1;
        bool CanSettle=false;
        S.StartS=M.Live;
        Next=Choose(M,I,Exit,&CanSettle,&CatchHold);
        const bool Tight=Guarded(M,I);
        if (Next==EMove::Settle)
        {
            // Handle affects the sell after the plant, never whether the receiver gets set.
            const float Use=!Tight ? R.ReadUse : M.Data[I].Handle>=R.HighHandle ? R.HighUse : R.LowUse;
            const double Range=V2::Distance(H.P,M.Rim(M.Team));
            const auto Bias=HoopsAI::FPlayerTendency::Read(M,I);
            const float Sell=Bias.SellChance(Use,Range,M,I);
            // Show a quick jab or shot fake against a set defender in the
            // midrange too. Open catches and clear drives already exited.
            const bool FaceUp=M.TeamSize==3 && Tight && Range>M.T.DunkRadius &&
                Range<=M.T.Shot.OrdinaryThreeMaxM;
            const float Chance=FaceUp ? Sell+.4f*(1.f-Sell) : Sell;
            S.TryFake=M.ThreatRolls.FRand()<Chance && (FaceUp || Range>=R.PerimeterM || Sell>Use);
            const float Reserve=S.TryFake ? FMath::Max(R.JabS,R.PumpS)+R.ReadS+Dt : Dt;
            const float MinRead=M.TeamSize==3 ? R.TrioReadMinS : R.SettleS;
            const float MaxRead=M.TeamSize==3 ? R.TrioReadMaxS : R.MaxReadS;
            S.WaitS=FaceUp && S.TryFake ? M.ThreatRolls.FRandRange(R.SettleS,R.MaxReadS) :
                M.ThreatRolls.FRandRange(MinRead,FMath::Max(MinRead,MaxRead-Reserve));
            S.NextLookS=R.VisibleS;
        }
        if (ReportCatch(M))
        {
            const auto Space=ShotOpenness::Read(M,I,H.P,EFinish::Jumper);
            COURT_REPORT(TEXT("TT CATCH seed=%d live=%.3f actor=%d high=%d guarded=%d used=%d id=%d half=%d eligible=%d range=%.3f wait=%.3f speed=%.3f band=%d earned=%d choice=%s"),
                M.Audit.Seed,M.Live,I,int(M.Data[I].Handle>=R.HighHandle),int(Tight),int(Next==EMove::Settle),M.Id,
                int((H.P|M.Rim(M.Team))>0 && !HoopsAI::Transition(M)),int(CanSettle),V2::Distance(H.P,M.Rim(M.Team)),S.WaitS,
                H.Velocity.Size(),int(Space.Band),int(Space.Earned),Label(Next));
        }
    }
    else if (S.Move==EMove::Settle)
    {
        const auto Edge=HoopsAI::Advantage(M,I);
        const bool Trio=M.TeamSize==3;
        const bool Urgent=M.Breakaway(I) || Edge.Beaten || (!Trio && Edge.Receiver>=0) ||
            HoopsAI::Deadline(M)<=(Trio ? R.QuickClockS : M.T.Shot.DesperationBelowS);
        if (S.Age+UE_KINDA_SMALL_NUMBER<R.VisibleS && !(Trio && Urgent)) { C={}; return true; }
        if (!Urgent && S.Age<(S.WaitS>0 ? S.WaitS : R.SettleS))
        {
            C={};
            if (!Trio || S.Age+UE_KINDA_SMALL_NUMBER<S.NextLookS) return true;
            S.NextLookS=S.Age+1.f/M.T.Decision.Hz;
            Next=Choose(M,I,Exit,nullptr,&CatchHold);
            if (Next==EMove::Settle) return true;
        }
        else if (!Urgent || Edge.Beaten) Next=Choose(M,I,Exit);
    }
    else
    {
        const bool Pump=S.Move==EMove::Pump;
        const float Gap=V2::Distance(H.P,M.A[S.Mark].P);
        // BiteAtS stores the crossover's fumble cue plus the authored
        // BiteOffsetS. Apply only the offset to the much shorter jab.
        const auto& Quick=M.MoveTiming(S.Side>0 ? "OB_Quick_R" : "OB_Quick_L");
        const float SellAt=Pump ? R.PumpS : FMath::Max(0.f,R.JabS+(Quick.BiteAtS-Quick.FumbleS));
        if (!S.Bit && !Pump && Gap>=S.InitialGap+R.SagM && !Guarded(M,I))
            Next=EMove::Shoot;
        else
        {
            if (!S.Rolled && S.Age>=SellAt)
            {
                const V2 In=(M.Rim(M.Team)-H.P).GetSafeNormal();
                Sell(M,I,V2(-In.Y,In.X)*S.Side);
            }
            if (S.Age<SellAt+R.ReadS) { C={}; return true; }
            Next=Choose(M,I,Exit);
        }
    }
    if (S.WaitS>0 && (Next==EMove::Jab || Next==EMove::Pump) &&
        M.Live-S.StartS+(Next==EMove::Jab ? R.JabS : R.PumpS)+R.ReadS>(M.TeamSize==3 ? R.TrioReadMaxS : R.MaxReadS)+Dt)
        Next=S.Fakes ? EMove::Retreat : EMove::None;
    if (ReportCatch(M) && Next!=EMove::Settle && Next!=EMove::Jab && Next!=EMove::Pump)
        COURT_REPORT(TEXT("TT DECISION seed=%d live=%.3f actor=%d id=%d move=%s held=%.3f"),
            M.Audit.Seed,M.Live,I,M.Id,Next==EMove::None ? TEXT("Planner") : Label(Next),M.Live-S.StartS);
    if (Next==EMove::None) { S={}; return false; }
    if (Next==EMove::BlowBy || (Next==EMove::Rip && S.Fakes)) H.Left=S.Side>0;
    C={};
    S.Age=0;
    S.Move=Next;
    if (Next==EMove::Rip) S.PopStride=Exit.Move;
    if (S.Holding())
    {
        H.Velocity={};
        if (Next!=EMove::Settle)
        {
            const int Target=M.NearestOpponent(I);
            if (S.Mark!=Target) S.Fakes=0;
            S.Mark=Target;
            ++S.Fakes;
            S.InitialGap=V2::Distance(H.P,M.A[Target].P);
            S.Rolled=S.Bit=false;
            if (Next==EMove::Pump) M.PumpFake(I,true);
        }
        return true;
    }
    if (M.Harness) COURT_REPORT(TEXT("TT EXIT seed=%d live=%.3f actor=%d move=%s bit=%d id=%d mark=%d fuel=%.2f window=%.3f"),
        M.Audit.Seed,M.Live,I,Label(Next),int(S.Bit),M.Id,S.Mark,H.Fuel,M.BiteRecovery(M.A[S.Mark]));
    if (H.Pose=="OB_Pump_Fake") H.PoseTime=0;
    H.Read={};
    H.TargetMark=-1;
    if (Next==EMove::Shoot || Next==EMove::Pass)
    {
        if (Next==EMove::Shoot)
        {
            if (Exit.Shoot) C=Exit;
            C.Shoot=true;
            M.Plans[I].FollowFake=false;
            M.Plans[I].Hold=CatchHold>=M.T.ReadTime ? CatchHold : HoopsAI::FPlanRead(M,I).Look(C).Hold;
        }
        else
        {
            C=Exit;
            HoopsAI::CommitKick(M,I,C);
        }
        S={};
    }
    else Drive(M,I,C);
    return true;
}
}

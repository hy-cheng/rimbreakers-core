#include "LightsOut.h"
#include "Match.h"
#include "CourtReport.h"
#include "StealSkills.h"
#include "TrioSkills.h"
#include "TrioUltimates.h"
#include "AITendencies.h"

void FMatch::TracePlay(const TCHAR* Stage,int I) const
{
    if(!Harness) return;
    const FString Locks=FString::JoinBy(Players(),TEXT(","),[&](int J) {
        return FString::Printf(TEXT("%.3f"),A[J].Down);
    });
    COURT_REPORT(TEXT("PLAY stage=%s id=%d live=%.3f game=%.3f clock=%.3f actor=%d kit=%s owner=%d caller=%d phase=%d age=%.3f pos=%.2f,%.2f meter=%d awards=%d victims=%d locks=%s grace=%.3f repair=%.3f"),
        Stage,Id,Live,Time,Clock,I,*Data[I].Id.ToString(),Owner,Caller,int(Phase),Elapsed,A[I].P.X,A[I].P.Y,
        int(A[I].Meter),int(A[I].Awards),Victims,*Locks,Grace,Repair);
}

void FMatch::Award(int I, int Category, int Amount)
{
    if (!HasUltimate(I)) return;
    if (EarnedSpecials()) { Earn(I,Category); return; }
    auto &P = A[I];
    if (P.Awards & Category)
        return;
    P.Awards |= Category;
    int Before = P.Meter;
    P.Meter += Amount;
    if(Harness)
        for(int N=Before/T.MeterMax;N<P.Meter/T.MeterMax;++N)
            Audit.Charges.Add(FCharge{I,Live});
    UE_LOG(LogTemp, Display, TEXT("T3 %.3f id=%d actor=%d award=%d meter=%+d owner=%d"), Live, Id, I,
           Category, P.Meter - Before, Owner);
}
void FMatch::Change(int Side, bool Overtime)
{
    if (Id && Side == Team && !Overtime)
        return;
    // A fumble is a live ball. Only a defensive recovery or a lost inbound
    // changes possession. Own-team recoveries and a new period cost no turnover.
    if (!Overtime && Side!=Team && Phase==EPlay::Loose && !LooseMove.IsNone() && IsPlayer(Last))
        ++A[Last].Turnovers;
    if (EarnedSpecials())
    {
        if (Id && Harness) COURT_REPORT(TEXT("PACE CHANGE id=%d live=%.3f"),Id,Live);
        Economy.Blocker=Economy.Challenger=-1;
        Economy.Any=false;
        Economy.Screener=-1;
        for (int J:Players()) Economy.OffBallM[J]=0;
    }
    for (int I:Players())
    {
        if (Id && !Overtime && !EarnedSpecials())
            Award(I, 0, T.Shared);
        A[I].Awards = 0;
        A[I].Cut = A[I].Help = A[I].Plant = 0;
        A[I].LayContest = ContestedLayup::ETake::Base; // Dead ball: A21's contested layup take ends.
    }
    BoardAt=-100;
    ControlAt=Live;
    Takeaway=-100;
    for(auto& Q:ActiveAthletes()) Q.Passive=false;
    Put = false;
    ++Id;
    // Start already chose for the tip. Retained possessions return above.
    if (Id > 1 || Team != Side)
        Initiator = HoopsAI::PreferredInitiator(*this, Side, Id);
}
void FMatch::Beat(int I)
{
    Freeze = T.Freeze;
    if (!Data[I].UltimateBlock.Late) Flash = T.Flash;
    Pop = 1.17f;
    Star = I;
    Banner = Data[I].UltimateName.ToUpper();
    auto &P = A[I];
    P.Pose = Team == TeamOf(I) && Phase != EPlay::Carry ? "Ultimate_Offense" : "Ultimate_Defense";
    P.PoseTime = T.Notice;
    Event(Banner, I);
}
void FMatch::Reject(int I, FString Why)
{
    UE_LOG(LogTemp, Display, TEXT("T3 %.3f id=%d actor=%d reject=%s owner=%d"), Live, Id, I, *Why, Owner);
    if (I == Selected)
    {
        Reason = Why;
        RejectTime = T.Denial;
    }
}

bool FMatch::Rising() const
{
    if (Phase==EPlay::Shot && !Ultimate)
    {
        // Read the shared flight, so jumper, bank and layup rise exactly as they fly.
        const float U=Elapsed/FMath::Max(Duration,.001f);
        return U<1 && ShotPoint(FMath::Min(U+.001f,1.f)).Z>ShotPoint(U).Z;
    }
    return Phase == EPlay::Dunk ||
           (Phase == EPlay::Shot &&
            T.RimHeight - T.Hand +
                    PI * (T.ShotLift + (Bank ? T.BankLift : 0)) * FMath::Cos(PI * Elapsed / Duration) >
                0);
}
bool FMatch::AnswersTell(int I) const
{
    // Manual windups resist ordinary reaches, but a charged defensive
    // Ultimate can still answer them using the usual matchup rules.
    if (IsPlayer(Owner) && (ShotSetup[Owner] || Data[Owner].UltimatePrimary=="ProtectedDunk")) return false;
    const auto& Answers=Data[I].UltimateAnswers;
    if (Answers.IsEmpty()) return true;
    TArray<FString> Allowed;
    Answers.ParseIntoArray(Allowed,TEXT("|"));
    return Allowed.Contains(Data[Owner].UltimatePrimary);
}

bool FMatch::WaitingForInbound(int I) const
{
    // Every scoring Ultimate waits, Auto or Manual. Defensive kits never do.
    if (!MadeBackcourt || TeamOf(I)!=Team || !Data[I].UltimatePoints) return false;
    return Phase==EPlay::Inbound || (Live-ControlAt<3.f && Ball.X*Rim(Team).X<0);
}

bool FMatch::PickSixFallback(int I) const
{
    return MadePossession && !MadeBackcourt && TeamOf(I)==Team && UltimateWaitAt[I]>=0 &&
        Live-UltimateWaitAt[I]>=PickSixFallbackS;
}

bool FMatch::LaneCutCovers(int I, V2 Start, V2 From, V2 End) const
{
    const auto& D=Data[I];
    return V2::Distance(Start,End)>=D.UltimateMinLengthM &&
        FMath::PointDistToSegment(FVector(A[I].P,0),FVector(From,0),FVector(End,0))<=D.UltimateRangeM;
}

namespace
{
// The rim zone and the shot origin describe the play, not the defender's reach.
const TCHAR* CounterReachBlocker(const FMatch& M,int I)
{
    const auto& K=M.Data[I].UltimatePrimary;
    // A trailing defender can chase from behind the shooter. A back
    // turned to the shooter cannot start a pin, even during the tell.
    if (K=="ChasePin" || K=="BlackoutPin")
        return M.CanSeeShooter(M.A[I]) ? nullptr : TEXT("face the ball");
    if (K!="FacingSnatch" && K!="RimCatch" && K!="GateSwat") return nullptr;
    struct FReach { float Hijack=2.f, NoFly=2.5f, Seat=2.5f; };
    static const auto Limits=[] {
        FReach R;
        GConfig->GetFloat(TEXT("CounterReach"),TEXT("HijackM"),R.Hijack,GGameIni);
        GConfig->GetFloat(TEXT("CounterReach"),TEXT("NoFlyZoneM"),R.NoFly,GGameIni);
        GConfig->GetFloat(TEXT("CounterReach"),TEXT("SeatFillerM"),R.Seat,GGameIni);
        return R;
    }();
    const auto& P=M.A[I];
    const auto& Target=M.A[M.Owner].P;
    const double Reach=K=="FacingSnatch" ? Limits.Hijack : K=="GateSwat" ? Limits.Seat : Limits.NoFly;
    if (V2::Distance(P.P,Target)>Reach) return TEXT("too far");
    if (!M.Facing(P,Target)) return TEXT("face the ball");
    // Hijack takes a released ball immediately. Live shot blocks
    // retain their separate predicted palm check.
    if (K=="FacingSnatch" && M.Phase==EPlay::Shot)
    {
        if (V2::Distance(P.P,M.Ball)>Reach) return TEXT("too far");
        if (!M.Facing(P,M.Ball)) return TEXT("face the ball");
    }
    return nullptr;
}
}

FUltimateActivation FMatch::ActivationFor(int I) const
{
    using Act = FUltimateActivation;
    auto Rule = Data[I].UltimateActivation;
    if (Rule.ManualZone!=Act::EZone::Inherit && PressAnywhere(I))
    {
        Rule.Zone=Rule.ManualZone;
        Rule.MinM=Rule.MaxM=Rule.ArcMarginM=Rule.MaxBeyondM=0;
    }
    return Rule;
}

int FMatch::ActivationSide(int I) const
{
    using Basket = FUltimateActivation::EBasket;
    switch (Data[I].UltimateActivation.Basket)
    {
    case Basket::Own:      return 1-TeamOf(I);
    case Basket::Opponent: return TeamOf(I);
    default:               return Team;
    }
}

FMatch::EActivationBlock FMatch::UltimateLocationBlock(int I,V2 At) const
{
    using Block = EActivationBlock;
    using Zone = FUltimateActivation::EZone;
    if (!HasUltimate(I) || !Data[I].UltimateActivation.Valid()) return Block::Invalid;
    const auto Rule=ActivationFor(I);
    const int Side=ActivationSide(I);
    const V2 Hoop=Rim(Side), Offset=At-Hoop;
    const double R=Offset.Size(), Y=FMath::Abs(Offset.Y);
    if (Rule.Zone==Zone::Paint && !InPaint(At,Side)) return Block::OutsidePaint;
    if (Rule.Zone!=Zone::Anywhere && At.X*Hoop.X<=0) return Block::Backcourt;
    if (Rule.Zone==Zone::InsideArc && BeyondThree(R,Y)) return Block::OutsideArc;
    if (Rule.Zone==Zone::StrictInsideArc && !StrictlyInsideArc(At,Side)) return Block::OutsideArc;
    if (Rule.Zone==Zone::OutsideArc)
    {
        const double Radius=ThreeLine(), Corner=CornerThreeM;
        if (!BeyondThree(R,Y) && !(Rule.ArcMarginM>0 &&
            (R>=Radius-Rule.ArcMarginM || (Corner>0 && Y>=Corner-Rule.ArcMarginM))))
            return Block::InsideArc;
        if (Rule.MaxBeyondM>0)
        {
            // Nearest point on the circle, the straight corner or their join.
            double Gap=R-Radius;
            if (Corner>0 && Corner<Radius && Y*Radius>Corner*R)
            {
                const double Join=FMath::Sqrt(Radius*Radius-Corner*Corner);
                const double Dx=FMath::Max(0.,FMath::Abs(Offset.X)-Join);
                Gap=FMath::Sqrt(Dx*Dx+(Y-Corner)*(Y-Corner));
            }
            if (Gap>Rule.MaxBeyondM) return Block::PastBand;
        }
    }
    if (R<Rule.MinM) return Block::TooClose;
    if (Rule.MaxM>0 && R>Rule.MaxM) return Block::TooFar;
    return Block::None;
}

FMatch::EActivationBlock FMatch::UltimateRoleBlock(int I) const
{
    if (!HasUltimate(I)) return EActivationBlock::Invalid;
    using Act = FUltimateActivation;
    const auto& Rule=Data[I].UltimateActivation;
    const bool Attack=TeamOf(I)==Team;
    if (!Attack && Rule.Possession==Act::EPossession::Offense) return EActivationBlock::OnDefense;
    if (Attack && Rule.Possession==Act::EPossession::Defense) return EActivationBlock::OnOffense;
    // During a pass Owner still identifies the passer.
    const bool Handling=Owner==I && Phase==EPlay::Carry;
    if (Rule.Role==Act::ERole::Ballhandler && !Handling) return EActivationBlock::NeedsBall;
    if (Rule.Role==Act::ERole::OffBall && Handling) return EActivationBlock::HasBall;
    return EActivationBlock::None;
}

FMatch::EActivationBlock FMatch::UltimateStartBlock(int I) const
{
    const auto Role=UltimateRoleBlock(I);
    return Role==EActivationBlock::None ? UltimateLocationBlock(I,A[I].P) : Role;
}

namespace {
struct FStartMessage { const TCHAR* Reason; const TCHAR* Hint; };
FStartMessage StartMessage(FMatch::EActivationBlock Block)
{
    using B = FMatch::EActivationBlock;
    switch (Block)
    {
    case B::OnDefense:    return {TEXT("on defense"),     TEXT("WAIT FOR OFFENSE")};
    case B::OnOffense:    return {TEXT("on offense"),     TEXT("WAIT FOR DEFENSE")};
    case B::NeedsBall:    return {TEXT("needs ball"),     TEXT("GET THE BALL")};
    case B::HasBall:      return {TEXT("has ball"),       TEXT("GIVE UP THE BALL")};
    case B::Backcourt:    return {TEXT("backcourt"),      TEXT("CROSS HALF COURT")};
    case B::OutsidePaint: return {TEXT("outside paint"),  TEXT("GET INTO THE PAINT")};
    case B::OutsideArc:   return {TEXT("beyond the arc"), TEXT("MOVE INSIDE THE ARC")};
    case B::InsideArc:    return {TEXT("too close"),      TEXT("STEP JUST OUTSIDE THE ARC")};
    case B::PastBand:     return {TEXT("too far"),        TEXT("MOVE CLOSER TO THE ARC")};
    case B::TooClose:     return {TEXT("too close"),      TEXT("MOVE AWAY FROM THE RIM")};
    case B::TooFar:       return {TEXT("too far"),        TEXT("MOVE CLOSER TO THE RIM")};
    case B::Invalid:      return {TEXT("invalid card"),   TEXT("UNAVAILABLE")};
    case B::None:         return {nullptr,nullptr};
    }
    return {nullptr,nullptr};
}
}
static bool MovingStartBlocked(const FMatch& M,int I)
{
    const float Min=M.SeatRules[I].MinLaunchSpeed;
    const auto& P=M.A[I];
    return Min>0 && (P.Post.Active || P.Velocity.Size()<Min);
}

bool FMatch::CanUltimate(int I, V2 Move) const
{
    if (!HasUltimate(I)) return false;
    if (!ensureMsgf(I>=0 && I<PlayerCount() && Owner>=0 && Owner<PlayerCount(),
        TEXT("Invalid Ultimate participants actor=%d owner=%d"),I,Owner)) return false;
    if (OffCourt(I) || StopLeft>0 || WaitingForInbound(I) || (PosterLocked && Phase==EPlay::Dunk) || PendingBlock.Counter) return false;
    auto &D = Data[I];
    auto &P = A[I];
    const FString& K=D.UltimatePrimary;
    if(!LivePlay() || !P.Free() || !CanAfford(I) || (!EarnedSpecials() && TeamOf(I)==Human && I!=Selected &&
        D.Trigger!="Auto")) return false;
    if (UltimateStartBlock(I)!=EActivationBlock::None || MovingStartBlocked(*this,I)) return false;
    if (K==FMatchPlugin::Custom)
    {
        const auto& R=SeatRules[I];
        if (R.NeedsPost && (!P.Post.Backing() || !IsPlayer(P.Post.Contact))) return false;
        return !Ultimate && !SeatEvents[I].FakeSpan && !SeatEvents[I].PairedBump &&
            FMath::Min(Clock,Time)>R.MinSetupS;
    }
    V2 Hoop=Rim(Team);
    double R=V2::Distance(P.P,Hoop);
    if(TeamOf(I)==Team)
    {
        if(!D.UltimatePoints || Owner!=I || Phase!=EPlay::Carry || Grace>0 || Victims) return false;
        // A legal start still needs a viable move. Setup tracks need an
        // opponent and enough floor for the fade even on a human press.
        if (!ShotSetup[I] && PressAnywhere(I))
        {
            if (K=="DoubleSpinFade" && D.UltimateActivation.ManualZone==FUltimateActivation::EZone::Inherit)
                return UltimateTracks::FadeFits(*this,I,P.P,Hoop);
            return !PassUltimate(K) || UltimatePartner(I,Move)>=0;
        }
        if (K=="ProtectedDunk" || K=="ShootingStar" || K=="Tornado" || K=="ApexThree") return true;
        if (K=="PartnerMonsterDunk" || K=="BlindGlassLob") return UltimatePartner(I,Move)>=0;
        if(K=="UpAndUnder" || K=="BreakawaySwing" || K=="PivotSpinDunk")
        {
            if (K=="UpAndUnder" && !LightsOut::DoubleTakeFits(R)) return false;
            int Pressure=0;
            for (int J:Opponents(I))
                if (V2::Distance(P.P,A[J].P)<=D.UltimateRangeM) ++Pressure;
            return Pressure>=(K=="PivotSpinDunk"?2:1);
        }
        if(K=="VerticalMonsterDunk") return P.Caught<=D.UltimateCatchS;
        if(K=="DoubleSpinFade" || K=="ShammgodDunk")
            return UltimateTracks::Defender(*this,I,P.P)>=0 &&
                (K=="DoubleSpinFade" ? UltimateTracks::FadeFits(*this,I,P.P,Hoop) : LightsOut::ShammgodFits(R));
        return K=="SplitLaser" && (AfterLiveStop(D.UltimateWindowS) || PickSixFallback(I)) && UltimatePartner(I,Move)>=0;
    }
    bool Tell=Phase==EPlay::Tell;
    if(D.UltimatePoints || Ultimate) return false;
    if (Tell && !AnswersTell(I)) return false;
    const auto& H=A[Owner];
    FStopTrack Plan;
    if(K=="CageStrip") return (Tell || (Phase==EPlay::Carry && !H.Hold && !H.Lay)) && P.Pinch>=D.UltimateArmS && TrioUltimates::Bind(*this,I,Move)>=0 && PlanStop(I,Plan);
    if(K=="LaneCutOutlet")
    {
        V2 End=Tell?TrioUltimates::ResolveRelay(*this,Owner):Goal;
        return (Tell || Phase==EPlay::Pass) && UltimatePartner(I,Move)>=0 && Facing(P,Tell?Origin:Ball) &&
            LaneCutCovers(I,Origin,Tell?Origin:Ball,End) && PlanStop(I,Plan);
    }
    if(!Tell && !(Phase==EPlay::Carry && (H.Committed || H.Hold>=T.ReadTime-.0001f || H.Lay)) && !Rising()) return false;
    if (CounterReachBlocker(*this,I) || !PlanStop(I,Plan)) return false;
    V2 From=Phase==EPlay::Carry?H.P:Origin;
    double Gap=V2::Distance(From,P.P), Range=V2::Distance(From,Hoop);
    bool Close=Phase==EPlay::Dunk || (Phase==EPlay::Shot && Scoop) || (Phase==EPlay::Carry && (H.Lay || H.Finish==EFinish::Auto || H.Finish==EFinish::Power || H.Finish==EFinish::Lay));
    if(K=="RimCatch")
    {
        // A dunk releases at the rim. Its origin is the start of the gather.
        if (Tell)
        {
            const auto& Attack=Data[Owner].UltimatePrimary;
            return UltimateDunks(Attack);
        }
        if (Phase==EPlay::Dunk) return true;
        // Match the court's paint boundary. A layup flag cannot turn a distant
        // release into a paint attempt. Use the same arc as the scoring rules.
        return (Range<3.5 || Range<=D.UltimateRadiusM) && !BeyondThree(Range,From.Y);
    }
    if(K=="FacingSnatch") return true;
    if(K=="GateSwat") return Range<=D.UltimateThreatM || (Tell && Data[Owner].UltimatePrimary=="UpAndUnder");
    if(K=="BlackoutPin") return Range>=D.UltimateMinM && Facing(P,From) && Gap<=D.UltimateRangeM;
    return K=="ChasePin" && Gap<=D.UltimateRangeM && (Tell || Close || Phase==EPlay::Shot || ((From-P.P)|(Hoop-From))>0);
}
FString FMatch::UltimateBlocker(int I, V2 Move) const
{
    if (!HasUltimate(I)) return FString();
    if (I<0 || I>=PlayerCount() || Owner<0 || Owner>=PlayerCount()) return TEXT("dead ball");
    // CanUltimate alone decides. The rest only names the first unmet condition, with the HUD copy for the inbound exception.
    if (CanUltimate(I,Move)) return FString();
    const auto& D=Data[I];
    const auto& P=A[I];
    const FString& K=D.UltimatePrimary;
    if (!CanAfford(I)) return TEXT("not charged");
    if (WaitingForInbound(I)) return TEXT("after the inbound");
    if (!LivePlay()) return TEXT("dead ball");
    if (P.Down>0) return TEXT("down");
    if (!P.Free() || (PosterLocked && Phase==EPlay::Dunk) || PendingBlock.Counter) return TEXT("busy");
    if (!EarnedSpecials() && TeamOf(I)==Human && I!=Selected && D.Trigger!="Auto") return TEXT("not selected");
    if (const auto Why=StartMessage(UltimateStartBlock(I)); Why.Reason) return Why.Reason;
    if (MovingStartBlocked(*this,I)) return TEXT("on the move");
    if (K==FMatchPlugin::Custom) {
        if (SeatRules[I].NeedsPost && (!P.Post.Backing() || !IsPlayer(P.Post.Contact))) return TEXT("post up");
        return TEXT("wait");
    }
    const bool Attack=TeamOf(I)==Team;
    if (D.UltimatePoints && !Attack) return TEXT("on defense");
    if (!D.UltimatePoints && Attack) return TEXT("on offense");
    const V2 Hoop=Rim(Team);
    const double R=V2::Distance(P.P,Hoop);
    if (Attack)
    {
        if (Owner!=I) return TEXT("needs ball");
        if (Phase!=EPlay::Carry || Grace>0 || Victims) return TEXT("wait");
        if (!ShotSetup[I] && PressAnywhere(I) && PassUltimate(K)) return TEXT("no partner");
        if (K=="ShammgodDunk" && !LightsOut::ShammgodFits(R)) return TEXT("too close");
        if ((K=="VerticalMonsterDunk") && P.Caught>D.UltimateCatchS)
            return TEXT("off catch only");
        if (K=="UpAndUnder" && !LightsOut::DoubleTakeFits(R)) return TEXT("wrong spot");
        if (K=="UpAndUnder" || K=="BreakawaySwing" || K=="PivotSpinDunk") return TEXT("needs pressure");
        if (K=="SplitLaser" && !AfterLiveStop(D.UltimateWindowS) && !PickSixFallback(I))
            return MadePossession && UltimateWaitAt[I]>=0 ? TEXT("wait for stop") : TEXT("after a live stop");
        if (K=="PartnerMonsterDunk" || K=="BlindGlassLob" || K=="SplitLaser") return TEXT("no partner");
        if ((K=="DoubleSpinFade" || K=="ShammgodDunk") && UltimateTracks::Defender(*this,I,P.P)<0) return TEXT("needs defender");
        if (K=="DoubleSpinFade") return TEXT("no fade room");
        return TEXT("not yet");
    }
    if (Ultimate) return TEXT("wait");
    const bool Tell=Phase==EPlay::Tell;
    if (Tell && !AnswersTell(I)) return TEXT("can't answer");
    const auto& H=A[Owner];
    if (K=="CageStrip")
        return P.Pinch<D.UltimateArmS ? TEXT("face handler") :
            !(Tell || (Phase==EPlay::Carry && !H.Hold && !H.Lay)) ? TEXT("too late") : TEXT("no target");
    if (K=="LaneCutOutlet") return Tell || Phase==EPlay::Pass ? TEXT("no lane") : TEXT("wait for pass");
    if (!Tell && !(Phase==EPlay::Carry && (H.Committed || H.Hold>=T.ReadTime-.0001f || H.Lay)) && !Rising())
        return TEXT("wait for move");
    if (const TCHAR* Why=CounterReachBlocker(*this,I)) return Why;
    const V2 From=Phase==EPlay::Carry ? H.P : Origin;
    const double Gap=V2::Distance(From,P.P);
    if (K=="BlackoutPin" && !Facing(P,From)) return TEXT("face the ball");
    if (((K=="BlackoutPin" || K=="ChasePin") && Gap>D.UltimateRangeM))
        return TEXT("too far");
    if (K=="ChasePin" && Phase==EPlay::Carry) return TEXT("trail or wait");
    return TEXT("not yet");
}
void FMatch::Knock(int Mask,float Seconds)
{
    if(!Mask) return;
    if(Grace>0 || Victims){++Guarded;return;}
    Victims=Mask;
    if (!ManualDefense && Selected>=0 && (Mask&(1<<Selected)))
        for (int J:Teammates(Selected))
            if (!(Mask&(1<<J)) && !A[J].Down) { Selected=J; break; }
    for(int J=0;J<PlayerCount();++J) if(Mask&(1<<J))
    {
        auto& Q=A[J];
        Q.Cancel(); Q.Air=0; Q.NormalJump=false; Q.Velocity={}; Q.Fallen=Q.Down=Seconds; ++Falls;
    }
}
bool FMatch::Commit(int I, V2 Move)
{
    if (!HasUltimate(I)) return false;
    if (!CanFireUltimate(I, Move))
        return false;
    auto &P = A[I];
    auto &D = Data[I];
    if (D.UltimatePrimary==FMatchPlugin::Custom)
    {
        bool Fired=false;
        Plugins.Seat(I,[&](FMatchPlugin& Plugin) { Fired=Fired || Plugin.Ultimate(*this,I); });
        if (!Fired) return false;
        SpendSpecial(I);
        ++BoxScore[I].Ultimates;
        OnUltimateActivated.Broadcast(I);
        return true;
    }
    // The incoming relay belongs to the offense until the intercept is locked.
    // Binding our outlet replaces that target, including across a legendary hold.
    if (TeamOf(I)!=Team && !PlanStop(I,StopTrack)) return false;
    RelayReceiver=TrioUltimates::Bind(*this,I,Move);
    if (Harness && TeamOf(I)!=Team)
        COURT_REPORT(TEXT("COUNTER REACH seed=%d live=%.3f actor=%d kit=%s owner=%d gap=%.3f facing=%d ball=%.3f"),
            Audit.Seed,Live,I,*D.UltimatePrimary,Owner,V2::Distance(P.P,A[Owner].P),int(Facing(P,A[Owner].P)),V2::Distance(P.P,Ball));
    TracePlay(TEXT("press"),I);
    SpendSpecial(I);
    ++BoxScore[I].Ultimates;
    OnUltimateActivated.Broadcast(I);
    if(Harness) Audit.Fired(I,Live);
    const V2 Entry=P.Velocity;
    P.Cancel();
    P.Velocity = V2::ZeroVector;
    if (TeamOf(I) == Team)
    {
        // Commit requires grounded feet, including after securing a rebound.
        P.NormalJump=false;
        Caller=I;
        ManualUltimate=PressAnywhere(I);
        if (UltimateBindsMark(I))
        {
            P.TargetMark=RelayReceiver;
            RelayReceiver=INDEX_NONE;
        }
        FeedSpot=RelayReceiver>=0 ? A[RelayReceiver].P : P.P;
        Phase = EPlay::Tell;
        Attempt = Elapsed = 0;
        Duration = D.UltimateTellS;
        Origin = P.P;
        Goal = Rim(Team);
        P.LastCross = -100;
        if (D.UltimatePrimary=="DoubleSpinFade" || D.UltimatePrimary=="ShammgodDunk")
            P.TargetMark=UltimateTracks::Defender(*this,I,P.P);
        DunkRunAge=DunkRunDuration=0;
        DunkRunPickup=DunkRunCarry=false;
        DunkRunRamp=DunkRunAlong=0;
        DunkRunBend=V2::ZeroVector;
        const auto& Kind=D.UltimatePrimary;
        if (UltimateDunks(Kind) && Kind!="BlindGlassLob" && Kind!="SplitLaser" && !InsideUltimatePlant(I,P.P))
        {
            // A running pickup just outside the circle can finish the live
            // bounce. Requiring a fresh full dribble for the last few
            // centimetres would brake a sprint to walking pace.
            const double Run=V2::Distance(P.P,Goal)-(DunkGatherM+UltimatePlantExtra(I));
            const V2 Forward=(Goal-P.P).GetSafeNormal();
            const float Closing=float(Entry|Forward),SpeedIn=float(Entry.Size());
            const float Short=Kind=="PivotSpinDunk" || Kind=="UpAndUnder" ? 0.f :
                FMath::SmoothStep(.35f,2.4f,Closing)*FMath::SmoothStep(2.5f,5.5f,SpeedIn);
            const float Approach=float(Run/FMath::Max(1.,double(Speed(I,true))));
            const float Pace=FMath::Lerp(Closing,SpeedIn,.6f);
            const float Minimum=FMath::Lerp(.34f,FMath::Min(.34f,float(Run/FMath::Max(1.f,Pace))),Short);
            DunkRunDuration=FMath::Max(Minimum,Approach);
            DunkRunPickup=DunkRunDuration<.30f;
            if (DunkRunPickup)
            {
                // Carry the transverse component into the turn. Ease that
                // step to zero by the plant on the same gather circle.
                const double Turn=Short*(1-FMath::SmoothStep(.18f,.30f,DunkRunDuration));
                DunkRunBend=(Entry-Forward*Closing)*(.5*DunkRunDuration*Turn);
                // Continue the ascent, or take the ball at its current
                // height if there is no room for another bounce.
                const float Phase=DribbleBeat.Phase;
                const bool Bounce=Phase>.64f && 1.5f-Phase<=3.f*DunkRunDuration;
                const float Start=Bounce ? Phase : FMath::Min(Phase,1.f-Phase);
                DribbleBeat={Start,P.Left,P.Left,FMath::Min(3.f,((Bounce?1.5f:.5f)-Start)/DunkRunDuration)};
            }
            else
            {
                DunkRunCarry=I==Owner && Dribbling && CarryTurn.Active();
                if (!DunkRunCarry) DribbleBeat={.5f,P.Left,P.Left};
                else if (CarryTurn.Started()) DribbleBeat.To=CarryTurn.Left;
                if (Kind!="UpAndUnder" && Kind!="PivotSpinDunk")
                {
                    const float Cruise=float(Run/DunkRunDuration);
                    DunkRunAlong=FMath::Clamp(Closing,0.f,Cruise);
                    const float Gap=Cruise-DunkRunAlong;
                    if (Gap>.25f)
                    {
                        // A catch and a running plant can share the same ceiling
                        // from different speeds. Reserve the distance lost in the ramp
                        // instead of making up for it with a late speed spike.
                        DunkRunRamp=FMath::Min(.28f,Gap/22.f);
                        DunkRunDuration+=.5f*DunkRunRamp*Gap/Cruise;
                        DunkRunBend=Entry-Forward*Closing;
                    }
                }
            }
            HandleBeat={};
        }
        if (!DunkRunCarry) CarryTurn={};
        if (Kind=="UpAndUnder" && !RunningToDunk()) LightsOut::Launch(*this);
        if (D.UltimatePrimary=="DoubleSpinFade") AdvanceFinish(0);
        // A manual pickup carries the last stride. Authored root tracks
        // and the approach dribble already move the carrier themselves.
        if ((HumanControlled(I) || Kind=="ProtectedDunk") && !RunningToDunk() && P.FinishClip.IsNone() &&
            Kind!="PivotSpinDunk" && Kind!="DoubleSpinFade")
            P.Velocity=Entry;
        if (!RunningToDunk())
        {
            if (!ProtectedTell() && UltimateDunks(Kind) && !PassUltimate(Kind) &&
                Kind!="PivotSpinDunk" && Kind!="UpAndUnder") P.Velocity=Entry;
            SetRunningTell();
        }
        TracePlay(TEXT("tell"),I);
        Event(TEXT("ULTIMATE"), I);
    }
    // The tell is armed, but stays at frame zero until the splash ends.
    if (CanLegendaryFreeze(I))
    {
        ClearLegendary();
        LegendaryActor=I;
        LegendaryLeft=LegendaryDurationS;
        OnLegendaryUltimate.Broadcast(I);
    }
    else if (TeamOf(I)!=Team) BeginPlannedStop(I);
    return true;
}

// Determine a reachable intercept before spending the charge. Nothing
// about the outcome is re-rolled once this route has been committed.
bool FMatch::PlanStop(int I, FStopTrack& S) const
{
    const auto& K=Data[I].UltimatePrimary;
    const auto& P=A[I];
    S={};
    S.Start=P.P;
    S.Shot=Phase==EPlay::Shot;
    S.Kind=K=="LaneCutOutlet" ? FStopTrack::Dive :
        K=="CageStrip" || (K=="FacingSnatch" && !S.Shot) ? FStopTrack::Rip :
        K=="RimCatch" || K=="FacingSnatch" ? FStopTrack::Catch : FStopTrack::Block;
    const bool Dive=S.Kind==FStopTrack::Dive, Rip=S.Kind==FStopTrack::Rip;
    const float MaxTravel=Dive ? 2.35f : Rip ? 1.55f : K=="ChasePin" ? 3.25f : K=="BlackoutPin" ? 2.7f : 2.05f;
    S.Contact=Ball;
    S.Height=Rip ? FMath::Clamp(Z,.89f,1.48f) : 2.75f;
    if (Dive)
    {
        const V2 End=Phase==EPlay::Tell ? TrioUltimates::ResolveRelay(*this,Owner) : Goal;
        const double Length=V2::Distance(End,Ball);
        if (Length<.45 || V2::Distance(P.P,Ball)>4.5) return false;
        const float Remaining=Phase==EPlay::Pass ? Duration-Elapsed : float(Length/13.);
        // The defender must arrive before the receiver on the remaining pass.
        bool Found=false;
        for (int N=1;N<=18;++N)
        {
            const float Tgt=N/60.f;
            if (Tgt>Remaining*.95f || Length*Tgt/Remaining>4.25) break;
            const V2 Point=FMath::Lerp(Ball,End,Tgt/Remaining);
            if (V2::Distance(P.P,Point)>.58+8.5*FMath::Max(0.f,Tgt-.045f)) continue;
            const float U=Phase==EPlay::Pass ? (Elapsed+Tgt)/Duration : Tgt/Remaining;
            float H=T.PassHeight;
            if (Phase==EPlay::Pass)
            {
                if (LayLob && LayFeed.RimFeed()) H=LayFeed.Projectile(U).Z;
                else if (LobFlight && !Underthrown) H+=1.7f*FMath::Sin(PI*U);
                else if (BounceFlight) H=.12f+(T.PassHeight-.12f)*FMath::Abs(U-.6f)/(U<.6f?.6f:.4f);
                H+=ReleaseLane.Arc(U)+(ReleaseLane.Lift+(JumpFlight?JumpReleaseLift:0.f))*FMath::Max(0.f,1-U/(BounceFlight?.6f:1.f));
            }
            if (H<.62f || H>2.15f) continue;
            S.Contact=Point;
            S.Height=H;
            Found=true;
            break;
        }
        if (!Found) return false;
    }
    else if (S.Shot)
    {
        if (Data[I].UltimateBlock.Late)
        {
            FBlockContact Hit;
            if (!PlanShotBlock(I,false,true,Hit)) return false;
            S.Contact=V2(Hit.Point);
            S.Height=Hit.Point.Z;
        }
        else
        {
            const auto Point=ShotPoint(FMath::Min(1.f,(Elapsed+.07f)/Duration));
            S.Contact=V2(Point);
            S.Height=Point.Z;
        }
        if (V2::Distance(Ball,S.Contact)>3.1 || S.Height>3.75f) return false;
    }
    else if (!Rip)
    {
        S.Contact=Phase==EPlay::Dunk ? Ball : A[Owner].P+A[Owner].Face*.32;
        S.Height=FMath::Clamp(Z,3.16f,3.35f);
    }
    const V2 To=S.Contact-P.P;
    const V2 Direction=To.Size()>.01 ? To.GetSafeNormal() : P.Face;
    const double Reach=Dive ? .90 : Rip ? .65 : .48;
    if (To.Size()>MaxTravel+(Dive?.58:Rip?.49:.45)) return false;
    // Step through even when the pass is already within arm's reach.
    const double Extension=FMath::Min(To.Size()*(Dive?.53:Rip?.82:.85),Reach);
    S.Feet=Bound(S.Contact-Direction*Extension);
    const double Travel=V2::Distance(P.P,S.Feet);
    if (Travel>MaxTravel || V2::Distance(S.Feet,S.Contact)>Reach+.12) return false;
    S.Side=(P.Face.X*Direction.Y-P.Face.Y*Direction.X)<0 ? -1 : 1;
    S.Hit=FMath::Max(Dive?.24f:Rip?.25f:.32f,float(.095+Travel/(Dive?8.8:8.5)));
    S.Release=S.Hit+.21f;
    S.Receive=S.Release+.32f;
    S.Duration=Dive ? S.Receive+.19f : S.Hit+(Rip?.39f:.48f);
    return true;
}

void FMatch::ResolveStop(int I)
{
    if (PlanStop(I,StopTrack)) BeginPlannedStop(I);
}

void FMatch::BeginPlannedStop(int I)
{
    auto& S=StopTrack;
    Stopper=I; Stopped=Owner; StopBall=Ball; StopZ=Z;
    S.Receiver=S.Kind==FStopTrack::Dive ? PassChoice(I,{},RelayReceiver) : I;
    if (!IsPlayer(S.Receiver) || TeamOf(S.Receiver)!=TeamOf(I)) S.Receiver=I;
    if (S.Receiver!=I)
    {
        S.Receive=S.Release+FMath::Clamp(float(V2::Distance(S.Feet,A[S.Receiver].P)/17.),.22f,.62f);
        S.Duration=S.Receive+.19f;
    }
    StopLeft=S.Duration;
    PendingBlock={};
    Freeze=0;
    A[I].Air=0;
    if (V2::Distance(S.Contact,S.Feet)>.01) A[I].Face=(S.Contact-S.Feet).GetSafeNormal();
}

void FMatch::AdvanceStop(float Dt)
{
    auto& S=StopTrack;
    auto& P=A[Stopper];
    if (S.Pause>0)
    {
        S.Pause=FMath::Max(0.f,S.Pause-Dt);
        return;
    }
    S.Age=FMath::Min(S.Duration,S.Age+Dt);
    const bool Relay=S.Receiver!=Stopper;
    if (!S.Secured)
    {
        S.Age=FMath::Min(S.Age,S.Hit);
        const float U=S.Age/S.Hit;
        const float Drive=FMath::SmoothStep(0.f,1.f,U);
        P.P=FMath::Lerp(S.Start,S.Feet,Drive);
        const float Flight=S.Shot || S.Kind==FStopTrack::Dive ? U : Drive;
        Ball=FMath::Lerp(StopBall,S.Contact,Flight);
        Z=FMath::Lerp(StopZ,S.Height,Flight);
        if (S.Age>=S.Hit)
        {
            SecureStop();
            S.Secured=true;
            S.Pause=.05f;
            Ball=S.Contact;
            Z=S.Height;
        }
    }
    else
    {
        const V2 Pocket=P.P+P.Face*.32;
        const float Tuck=FMath::SmoothStep(S.Hit,S.Hit+(Relay?.18f:.32f),S.Age);
        Ball=FMath::Lerp(S.Contact,Pocket,Tuck);
        Z=FMath::Lerp(S.Height,Relay?1.52f:1.15f,Tuck);
        if (Relay && S.Age>=S.Release)
        {
            const float U=FMath::Clamp((S.Age-S.Release)/(S.Receive-S.Release),0.f,1.f);
            Ball=FMath::Lerp(Pocket,A[S.Receiver].P,U);
            Z=1.52f-.28f*U+.42f*FMath::Sin(PI*U);
            if (U>=1 && Owner!=S.Receiver)
            {
                Gain(S.Receiver);
                Z=1.24f;
            }
        }
    }
    StopLeft=S.Duration-S.Age;
    if (!StopLeft)
    {
        P.PoseTime=0;
        if (HornAttempt && Time<=0) Horn();
    }
}

void FMatch::SecureStop()
{
    const int I=Stopper;
    const auto& D=Data[I];
    // A paid stop emits the Ultimate banner instead of the normal defensive notice.
    // Credit the defender at resolution, before a possible outlet changes ownership.
    int& Credit=D.UltimateBlock.Late ? BoxScore[I].Blocks : BoxScore[I].Steals;
    const int PriorCredit=Credit++;
    // A paid interception or strip secures the ball here. A caught
    // block records a missed shot below instead.
    if (!D.UltimateBlock.Late && TeamOf(I)!=Team)
        ++A[Owner].Turnovers;
    // A caught block bypasses Loose and transfers possession directly.
    if (D.UltimateBlock.Late && (Phase==EPlay::Shot || Phase==EPlay::Dunk))
    {
        BoxScore[Owner].Shot(false,Points==3);
        ++BoxScore[I].Rebounds;
    }
    if (Harness)
        COURT_REPORT(TEXT("UI STOP actor=%d kind=%s before=%d after=%d"),
            I,D.UltimateBlock.Late ? TEXT("blocks") : TEXT("steals"),PriorCredit,Credit);
    OnUltimateResolved.Broadcast(I);

    if (!EarnedSpecials()) Award(I, Stop, T.StopAward);
    Ghost = Ball;
    After = 0.f;
    Break(Owner);
    if(D.UltimateGetUpS>0) Knock(1<<Owner,D.UltimateGetUpS);
    Gain(I);
    TracePlay(TEXT("stop"),I);
    Beat(I);
    if(D.UltimatePrimary=="CageStrip" && A[Stopped].Down) A[Stopped].Pose="React_Seated";
    Freeze=0;
}

V2 FMatch::UltimateCatchSpot(V2 At) const
{
    const V2 Hoop=Rim(Team);
    const double CatchRadius=FMath::Min(V2::Distance(At,Hoop),DunkGatherM);
    V2 LeadAt=(At-Hoop).GetSafeNormal()*CatchRadius;
    if (LeadAt.IsNearlyZero()) LeadAt=V2(-FMath::Sign(Hoop.X)*CatchRadius,0);
    if (CornerThreeM>0 && FMath::Abs(LeadAt.Y)>CornerThreeM-.5)
    {
        LeadAt.Y=FMath::Sign(LeadAt.Y)*(CornerThreeM-.5);
        LeadAt.X=-FMath::Sign(Hoop.X)*FMath::Sqrt(FMath::Max(0.,CatchRadius*CatchRadius-LeadAt.Y*LeadAt.Y));
    }
    return Hoop+LeadAt;
}

bool FMatch::UltimateNear(int I, double R) const
{
    const auto& D=Data[I];
    return R>=ActivationFor(I).MinM &&
        (D.UltimatePrimary!="ShammgodDunk" || LightsOut::ShammgodFits(R));
}

bool FMatch::UltimateDunks(const FString& Kind)
{
    return Kind=="ProtectedDunk" || Kind=="ShootingStar" || Kind=="Tornado" || Kind=="BlindGlassLob" || Kind=="SplitLaser" || Kind=="UpAndUnder" ||
        Kind=="BreakawaySwing" || Kind=="ShammgodDunk" || Kind=="PivotSpinDunk" || Kind=="PartnerMonsterDunk" || Kind=="VerticalMonsterDunk";
}
// Publish the actual gather clock on the first tell frame. Tracks, passes
// and stationary pickups retain their authored timing.
void FMatch::SetRunningTell()
{
    const auto& K=Data[Owner].UltimatePrimary;
    auto& P=A[Owner];
    if (!UltimateDunks(K) || K=="BlindGlassLob" || K=="SplitLaser" ||
        K=="PivotSpinDunk" || K=="UpAndUnder" || !P.FinishClip.IsNone()) return;
    const V2 Dir=(Goal-P.P).GetSafeNormal();
    const float Closing=float(P.Velocity|Dir);
    const float Run=FMath::SmoothStep(3.5f,6.f,Closing);
    float Plant=.24f;
    if (!ProtectedTell())
    {
        // A defender in the path turns the last stride into a brace.
        // The approach has already paid for this speed. Only blend a
        // direct pickup from a slow walk into a stationary load.
        P.Velocity=Dir*(DunkRunDuration>0 ? Closing : Closing*Run);
        for (int J:Opponents(Owner))
        {
            const V2 Gap=A[J].P-P.P;
            if ((Gap|Dir)>0 && Gap.Size()<1.5 && FMath::Abs(Gap^Dir)<.85)
            {
                P.Velocity={};
                Plant=.57f;
                break;
            }
        }
    }
    // Keep the upward fake and spin windup synchronized to their clips.
    if (K!="ShootingStar" && K!="Tornado")
        Duration=FMath::Lerp(Duration,FMath::Min(Duration,Plant),Run);
}

void FMatch::ReleaseUltimate()
{
    auto &D = Data[Owner];
    Scoop = Fading = false;
    Ultimate = Made = true;
    UltimateReached=0;
    Bank = false;
    auto& K=D.UltimatePrimary;
    bool Partner=K=="BlindGlassLob" || K=="SplitLaser";
    if(Partner)
    {
        // The receiver can cut during the tell. Begin flight at her current feet.
        int Receiver=PassChoice(Owner,{},RelayReceiver);
        // The slam takes off from the catch, so recheck the receiver at release: inside the arc
        // (3v3) and, for Air Mail, inside the catch circle. Else another runner, else loose.
        if (Receiver!=INDEX_NONE && (!InsideDunkPlant(A[Receiver].P) || (K=="SplitLaser" && D.UltimatePartnerRimM>0 &&
            V2::Distance(A[Receiver].P,Rim(Team))>D.UltimatePartnerRimM)))
            Receiver=UltimatePartner(Owner,{});
        if (Receiver==INDEX_NONE || !InsideDunkPlant(A[Receiver].P))
        {
            Ultimate=Made=false;
            Loose(Owner,false);
            return;
        }
        Passer=Owner;
        Owner=Receiver;
        FeedSpot=A[Owner].P;
        FollowReceiver(Owner);
    }
    Phase = UltimateDunks(K) ? EPlay::Dunk : EPlay::Shot;
    Duration = D.UltimateFlightS;
    if (K=="ProtectedDunk")
    {
        A[Owner].Finish=EFinish::Power;
        A[Owner].TargetMark=INDEX_NONE;
        Plugins.Seat(Owner,[&](FMatchPlugin& Plugin) { Plugin.DunkLaunch(*this,Owner); });
    }
    if (K=="ShootingStar" || K=="Tornado")
    {
        A[Owner].Finish=EFinish::Power;
        A[Owner].FinishClip=FName();
        // Shooting Star has already dribbled to its plant. Keep the airborne
        // time and a short gather without changing the player's tuning.
        if (K=="ShootingStar") Duration=D.UltimateTakeoffS+.82f;
    }
    if(K=="BreakawaySwing")
    {
        // Use the same authored gather, flight and recovery as the paid
        // power finish. No random draw and no forced defender reaction.
        A[Owner].Finish=EFinish::Power;
        A[Owner].FinishClip=NAME_None;
        Launch(Owner,PowerDunks::BreakawaySwing);
    }
    if(K=="ShammgodDunk")
    {
        A[Owner].Finish=EFinish::Power;
        LightsOut::Launch(*this);
    }
    if(K=="UpAndUnder")
    {
        A[Owner].Finish=EFinish::Power;
        // A person's press can start Double Take where no Lights Out bridge fits (LightsOut::Launch left no
        // clip): that plays the plain Ultimate dunk.
        Duration=A[Owner].FinishClip.IsNone() ? T.DunkTime : LightsOut::Contact(LastDunk[Owner],true)-D.UltimateTellS;
    }
    if(K=="PivotSpinDunk")
    {
        A[Owner].Finish=EFinish::Power;
        Duration=D.UltimateTiming.RimContact;
        Elapsed=0;
        AdvanceFinish(0);
    }
    if(K=="ApexThree" && V2::Distance(Origin,Goal)<D.UltimateArcM) Duration+=D.UltimateDriftS;
    ReboundSpot = Goal;
    Elapsed = 0;
    Points = D.UltimatePoints;
    TracePlay(TEXT("launch"),Caller);
    // Cinematic flights skip ObserveCourt. The receiver is bound now.
    if (Harness) Audit.ReportShot(*this);
    Beat(Caller);
    Freeze=0;
    Ghost = Origin;
    After = 0.f;
}

FString FMatch::UltHint(int I) const
{
    if (!HasUltimate(I)) return {};
    auto &P = A[I];
    auto &D = Data[I];
    if (Charge(I)<ChargeCost(I))
        return FString::Printf(TEXT("NEED %d METER"),ChargeCost(I)-Charge(I));
    if (!CanAfford(I)) return TEXT("RESERVED");
    if (WaitingForInbound(I)) return TEXT("AFTER THE INBOUND");
    if (!P.Free())
        return TEXT("FINISH CURRENT MOVE");
    if(D.UltimatePoints && (Victims || Grace>0)) return TEXT("WAIT FOR RECOVERY");
    if (const auto Why=StartMessage(UltimateStartBlock(I)); Why.Hint) return Why.Hint;
    if (MovingStartBlocked(*this,I)) return TEXT("GET MOVING");
    if (PressAnywhere(I) && Phase==EPlay::Carry && UltimateBlocker(I,V2::ZeroVector)==TEXT("no partner"))
        return TEXT("NO TEAMMATE IN THE FRONTCOURT");
    return D.UltimateTrigger.ToUpper();
}

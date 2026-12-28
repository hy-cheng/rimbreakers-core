#include "Match.h"
#include "LooseRace.h"
#include "SpinRig.h"
#include "CourtReport.h"
#include "OffenseView.h"
#include "FrameMods.h"
#include "DribbleRead.h"

// A smooth, monotone self-fumble curve (Fritsch-Carlson cubic) through the knots of HANDLE_RISK.json:
// each band's From/StartPct and its Through/EndPct, a knot shared where one band ends on the next one's
// From. Past either end it continues on the end slope, clamped to 0-100 (rating audit, 19 Dec).
float FMatch::HandleLossPct(int I) const
{
    TArray<FVector2f,TInlineAllocator<12>> Knot;
    for (const auto& Band : T.HandleBands)
    {
        if (Knot.IsEmpty() || Band.From>Knot.Last().X) Knot.Emplace(float(Band.From),Band.StartPct);
        if (Band.Through>Knot.Last().X) Knot.Emplace(float(Band.Through),Band.EndPct);
    }
    if (Knot.IsEmpty()) return 0.f;
    const float Rating=float(Data[I].Handle);
    const int Count=Knot.Num();
    if (Count==1) return FMath::Clamp(Knot[0].Y,0.f,100.f);
    TArray<float,TInlineAllocator<12>> Secant, Tan;
    for (int Seg=0;Seg+1<Count;++Seg) Secant.Add((Knot[Seg+1].Y-Knot[Seg].Y)/(Knot[Seg+1].X-Knot[Seg].X));
    Tan.Add(Secant[0]);
    for (int Seg=1;Seg+1<Count;++Seg) Tan.Add(Secant[Seg-1]*Secant[Seg]<=0 ? 0.f : .5f*(Secant[Seg-1]+Secant[Seg]));
    Tan.Add(Secant.Last());
    for (int Seg=0;Seg+1<Count;++Seg)
    {
        if (FMath::IsNearlyZero(Secant[Seg])) { Tan[Seg]=Tan[Seg+1]=0; continue; }
        const float Alpha=Tan[Seg]/Secant[Seg], Beta=Tan[Seg+1]/Secant[Seg], SumSq=Alpha*Alpha+Beta*Beta;
        if (SumSq>9.f)
        {
            const float Tau=3.f/FMath::Sqrt(SumSq);
            Tan[Seg]=Tau*Alpha*Secant[Seg];
            Tan[Seg+1]=Tau*Beta*Secant[Seg];
        }
    }
    float Out;
    if (Rating<=Knot[0].X) Out=Knot[0].Y+Tan[0]*(Rating-Knot[0].X);
    else if (Rating>=Knot.Last().X) Out=Knot.Last().Y+Tan.Last()*(Rating-Knot.Last().X);
    else
    {
        int Seg=0;
        while (Rating>Knot[Seg+1].X) ++Seg;
        const float Width=Knot[Seg+1].X-Knot[Seg].X, U=(Rating-Knot[Seg].X)/Width, U2=U*U, U3=U2*U;
        Out=(2*U3-3*U2+1)*Knot[Seg].Y+(U3-2*U2+U)*Width*Tan[Seg]+(-2*U3+3*U2)*Knot[Seg+1].Y+(U3-U2)*Width*Tan[Seg+1];
    }
    return FMath::Clamp(Out,0.f,100.f);
}

// A handle move's chain point: from ChainCancelStartS a follow-up (a Curtain Call chain or the
// second half of a double crossover) may replace it.
bool FMatch::AtChainCancel(int I) const
{
    const auto& P=A[I];
    const float Age=P.CrossAge ? P.CrossAge : P.Lay;
    return Age>0 && Age>=MoveTiming(P.MoveClip).ChainCancelStartS-UE_KINDA_SMALL_NUMBER;
}

// A buffered B (Link.Plain) still lets Ji-yeon's window open: AdvanceChain makes it her Curtain Call.
bool FMatch::CanChain(int I) const
{
    const auto& P=A[I];
    if (Phase!=EPlay::Carry || Owner!=I || !Passives || Data[I].SkillKit()!="Skill_False_Exit" ||
        P.Down || P.Stun || P.Lock || (P.Link.Queued && !P.Link.Plain) || P.Link.Consumed ||
        !P.Link.Clip.IsNone() || (!P.CrossAge && !P.Lay)) return false;
    const auto& Profile=MoveTiming(P.MoveClip);
    const float Age=P.CrossAge ? P.CrossAge : P.Lay;
    return Profile.ChainCancelEndS>0 && AtChainCancel(I) && Age<=Profile.ChainCancelEndS+UE_KINDA_SMALL_NUMBER;
}

void FMatch::BeginHandle(int I,bool Chained)
{
    auto& P=A[I];
    BeginRead(I);
    if (P.Lay) StartDefenseMove(I,false);
    P.CurtainChain=Chained;
    if (Chained) P.Exposed=0;
    if (Harness && MoveTiming(P.MoveClip).FumbleS>0)
        COURT_REPORT(TEXT("HANDLE START actor=%d handle=%d clip=%s chain=%d"),I,Data[I].Handle,*P.MoveClip.ToString(),Chained);
}

// Ji-yeon's Curtain Call chain: the move is protected from its queue to its chain point.
static void BeginCurtain(FMatch& M,int I)
{
    auto& P=M.A[I];
    if (!P.CurtainChain)
    {
        ++P.CurtainChains;
        if (M.Harness) COURT_REPORT(TEXT("CURTAIN CHAIN actor=%d live=%.3f"),I,M.Live);
    }
    P.CurtainChain=true;
    P.Exposed=0;
}

// Where a queued chain leaves its source: the cancel window's last frame, or for a buffered B on a
// move without one, its resolve.
static float ChainPoint(const FMatch& M,int I)
{
    const auto& Timing=M.MoveTiming(M.A[I].MoveClip);
    return Timing.ChainCancelEndS>0 || !M.A[I].Link.Plain ? Timing.ChainCancelEndS : Timing.BreakResolveS;
}

bool FMatch::TryChain(int I,const FCommands& C,SigMoves::ETake Take)
{
    auto& P=A[I];
    if (!CanChain(I)) return false;
    const bool Euro=C.Shoot && !SeatRules[I].ForceFade && !SeatRules[I].ShotMode && !P.Lay && V2::Distance(P.P,Rim(Team))<=T.BigRadius &&
        OffenseView::LayClip(*this,I)=="OB_Euro_Step";
    if (C.Pass || C.Ultimate || (C.Shoot && !Euro))
    {
        if (P.CurtainChain) P.Cancel(); // Let Act dispatch the new action normally.
        return false;
    }
    if (!Euro && !C.Spin && C.Flick.Size()<T.InputMin) return false;
    BeginCurtain(*this,I);
    P.Link.Queued=true;
    P.Link.Euro=Euro;
    P.Link.Flick=C.Flick;
    P.Link.Spin=C.Spin;
    P.Link.Take=Take;
    P.Link.Turbo=C.Pick && C.Turbo;
    P.Link.SigHeld=C.Pick && C.SigHeld;
    return true;
}

// 3v3 (Critic b0018): a human B pressed in the late part of a dribble move (from ChainBufferFrom of
// its chain point) is buffered, not dropped, and chains at the chain point through the same authored
// links. It is an ordinary move: no Curtain Call protection, and StartCross still rolls the repeat
// penalty and the clean chain. An AI seat, another format or an earlier press keeps the old rules.
bool FMatch::BufferChain(int I,const FCommands& C,SigMoves::ETake Take)
{
    auto& P=A[I];
    if (Phase!=EPlay::Carry || Owner!=I || !HumanControlled(I) || !C.Pick || !P.CrossAge || P.Lay ||
        C.Pass || C.Shoot || C.Jump || C.Ultimate || P.Down || P.Stun || P.Lock ||
        P.Link.Queued || !P.Link.Clip.IsNone() || (P.StepBackCard && Take==SigMoves::ETake::Back) ||
        (!C.Spin && C.Flick.Size()<T.InputMin)) return false;
    P.Link.Plain=true;
    const float At=ChainPoint(*this,I);
    if (At<=0 || P.CrossAge+UE_KINDA_SMALL_NUMBER<DribbleRead::Rules().ChainBufferFrom*At)
    {
        P.Link.Plain=false;
        return false;
    }
    if (Harness) COURT_REPORT(TEXT("CHAIN BUFFER actor=%d live=%.3f age=%.3f at=%.3f"),I,Live,P.CrossAge,At);
    P.Link.Queued=true;
    P.Link.Euro=false;
    P.Link.Flick=C.Flick;
    P.Link.Spin=C.Spin;
    P.Link.Take=Take;
    P.Link.Turbo=C.Turbo;
    P.Link.SigHeld=C.SigHeld;
    return true;
}

void FMatch::BranchTravel(int I,const FHandleBranch& Branch,float From,float To)
{
    auto& P=A[I];
    const V2 Shift=(Branch.Sample(P.ForwardRig,To)-Branch.Sample(P.ForwardRig,From))*SpinRig::Scale(*this,I,Branch);
    const V2 Delta=P.Face*Shift.Y+V2(-P.Face.Y,P.Face.X)*Shift.X;
    if (To>From) Sweep(I,Delta,To-From);
}

// Inverse of AdvanceLay. Branch markers are authored ages, while the
// simulation tick and layup meter both advance in elapsed seconds.
static float ChainLayElapsed(const FHooper& P,const FMoveTiming& Timing,float Age)
{
    if (P.LeadS>0)
    {
        const float End=P.LeadEnd(Timing);
        const float Early=(End-P.LeadS)*P.GroundRate;
        if (Age<Early) return End*Age/Early;
    }
    if (Age<=Timing.LaneOpenS) return P.LeadS+Age/P.GroundRate;
    const float Lift=P.LeadS+Timing.LaneOpenS/P.GroundRate;
    const float Span=P.LaySpan>0 ? P.LaySpan : Timing.LayTime;
    return FMath::Lerp(Lift,Span,(Age-Timing.LaneOpenS)/(Timing.LayTime-Timing.LaneOpenS));
}

void FMatch::AdvanceChain(int I,float Dt)
{
    auto& P=A[I];
    auto& Link=P.Link;
    if (Link.Queued)
    {
        // A buffered B reaching Ji-yeon's open window becomes her Curtain Call chain.
        if (Link.Plain && CanChain(I))
        {
            Link.Plain=false;
            BeginCurtain(*this,I);
        }
        // Finish the source up to its planted frame, suppressing its break result.
        const auto& Timing=MoveTiming(P.MoveClip);
        const float Remaining=P.Lay ? ChainLayElapsed(P,Timing,Timing.ChainCancelEndS)-P.LayElapsed :
            ChainPoint(*this,I)-P.CrossAge;
        const float Part=FMath::Clamp(Remaining,0.f,Dt);
        if (Part>UE_SMALL_NUMBER)
        {
            if (P.Lay) HandleShot(I,{},Part);
            else CrossMove(I,Part);
        }
        if (!Link.Queued || Remaining>Dt+UE_KINDA_SMALL_NUMBER) return;
        Dt-=Part;
        auto Base=[](FName Clip)
        {
            FString Name=Clip.ToString();
            Name.RemoveFromEnd(TEXT("_Repeat"));
            return FName(*Name);
        };
        const FName Source=Base(P.MoveClip);
        const bool Euro=Link.Euro;
        const V2 Flick=Link.Flick;
        const int8 Spin=Link.Spin;
        const auto Take=Link.Take;
        const bool TurboHeld=Link.Turbo, SigHeld=Link.SigHeld, Plain=Link.Plain;
        Link={};
        if (P.Lay) P.Left=false; // Euro regathers in the right hand.
        P.CrossAge=P.Lay=P.Extra=0;
        P.Committed=false;
        if (Euro)
        {
            P.Finish=EFinish::Lay;
            P.PressD=V2::Distance(P.P,Rim(Team));
            StartLay(I,"OB_Euro_Step",true);
        }
        else
        {
            P.SigMove={};
            P.SigId=NAME_None;
            if (SigHeld) ActivateSig(I,SigSlots(I).B,
                TurboHeld && CanBlowBy(I) ? DefenseRules.BlowByCost : 0.f);
            StartCross(I,Flick,!Plain,false,Spin,TurboHeld,Take);
        }
        if (P.MoveClip.IsNone()) return; // Unavailable spin cancelled the chain.
        const FName Destination=Base(P.MoveClip);
        for (const auto& Pair : T.HandleBranches)
            if (Pair.Value.Source==Source && Pair.Value.Destination==Destination)
            {
                Link.Clip=Pair.Key;
                if (Harness) COURT_REPORT(TEXT("PLANTED actor=%d link=%s live=%.3f"),I,*Link.Clip.ToString(),Live);
                break;
            }
    }
    if (!Link.Clip.IsNone())
    {
        const auto* Found=T.HandleBranches.Find(Link.Clip);
        if (!ensureMsgf(Found,TEXT("Missing chain transition %s actor=%d"),*Link.Clip.ToString(),I))
        {
            // The destination move is already initialized. Resume it without the transition.
            Link={};
            return;
        }
        const auto& Branch=*Found;
        const float Next=FMath::Min(Branch.DurationS,Link.Age+Dt);
        BranchTravel(I,Branch,Link.Age,Next);
        if (Link.Clip.IsNone()) return; // Collision interrupted the branch.
        Dt-=Next-Link.Age;
        Link.Age=Next;
        if (Next+UE_KINDA_SMALL_NUMBER<Branch.DurationS) return;
        Link={};
        if (P.Lay)
        {
            P.Lay=Branch.ResumeS;
            P.LayElapsed=ChainLayElapsed(P,MoveTiming(P.MoveClip),Branch.ResumeS);
        }
        else P.CrossAge=Branch.ResumeS;
        Link.Consumed=Branch.ResumeS>=MoveTiming(P.MoveClip).ChainCancelStartS-UE_KINDA_SMALL_NUMBER;
    }
    // Spend only the fractional remainder on the destination clock.
    if (Dt>UE_KINDA_SMALL_NUMBER)
    {
        if (P.Lay) HandleShot(I,{},Dt);
        else CrossMove(I,Dt);
    }
}

float DribbleRead::CrossLossPct(const FMatch& M,int I)
{
    const auto& P=M.A[I];
    const auto& R=Rules();
    // Effective Handle already includes the frame adjustment. Apply the
    // same curve to every size, with no second penalty for a big.
    const float Span=FMath::Max(1.f,R.EliteHandle-R.FullFumbleHandle);
    const float Risk=FMath::Clamp((R.EliteHandle-M.Data[I].Handle)/Span,0.f,1.f);
    if (Risk<=0) return 0;
    const float Base=M.HandleLossPct(I)*Risk;
    const float Pressure=M.FumbleMultiplier(I);
    if (Pressure>1.f)
        return FMath::Min(Base*Pressure*R.FumbleWeight,100.f*FrameMods(P.ForwardRig).FumbleCap);
    // A paid blow-by beats the containment penalty, not the need for handles.
    if (P.Repeat || P.CurtainChain || P.GuardState.Pressured || P.GuardState.Burst || M.IsPlayer(P.TargetMark))
        return Base;
    return Base*FMath::Clamp(R.FreeFumbleWeight,0.f,1.f);
}

bool FMatch::RollHandle(int I,float Before,float NextAge)
{
    auto& P=A[I];
    const auto& Profile=MoveTiming(P.MoveClip);
    if (Profile.FumbleS<=0 || Before+UE_KINDA_SMALL_NUMBER>=Profile.FumbleS ||
        NextAge+UE_KINDA_SMALL_NUMBER<Profile.FumbleS) return false;
    // Keep the Euro gather on its own curve and cap. Each move still takes one draw.
    const float Scale=FumbleMultiplier(I);
    const float Pct=P.CrossAge ? DribbleRead::CrossLossPct(*this,I) :
        Scale>1.f ? FMath::Min(HandleLossPct(I)*Scale,100.f*FrameMods(P.ForwardRig).FumbleCap) : HandleLossPct(I);
    // A tired mark already bought the fake. Otherwise the riskier
    // crossover adds ten percentage points to the same seeded loss roll.
    const bool Risk=P.CrossAge && SeatEvents[I].GearHandle && SeatRules[I].HandleMode==4;
    const float LossPct=Risk ? (P.TargetMark>=0 && Turbo(P.TargetMark)<=SeatRules[I].HandlePower*TurboCapacity(P.TargetMark)
        ? 0.f : Pct+10.f) : Pct;
    const bool Loss=HandleRolls.FRand()*100.f<LossPct &&
        !(SeatRules[I].ForceSpin && P.CrossAge && !Profile.SpinExitM.IsNearlyZero());
    if (Harness)
        COURT_REPORT(TEXT("HANDLE RISK actor=%d handle=%d clip=%s loss=%d"),I,Data[I].Handle,*P.MoveClip.ToString(),Loss);
    if (!Loss) return false;

    const FName Clip=P.MoveClip;
    const V2 Forward=P.Face.GetSafeNormal();
    const V2 Side(-Forward.Y,Forward.X);
    const double Ratio=Profile.SpinExitM.IsNearlyZero() ? 1. : SpinRig::Scale(Data[I].Id);
    const FVector Spawn=(P.ForwardRig ? Profile.ForwardSpawn : Profile.FumbleSpawn)*Ratio;
    // Skeletal branches have a release socket. Headless moves already
    // carry a live ball and must not snap it down to a nominal contact.
    if (T.FumbleClips.Contains(Profile.FumbleClip))
    {
        Ball=P.P+Side*Spawn.X+Forward*Spawn.Y;
        Z=FMath::Max(double(Profile.BallRadiusM),Spawn.Z);
    }
    const V2 Velocity=Forward*Profile.ExitMps.Y+Side*Profile.ExitMps.X;
    P.Cancel();
    ++P.SelfLosses;
    P.LastCross=-100;
    Loose(I,false);
    LooseMove=Clip;
    LooseRace::Launch(*this,FVector(Velocity,Profile.ExitMps.Z));
    P.Lock=Profile.FumbleDurationS;
    P.Pose=Profile.FumbleClip;
    P.PoseTime=P.Lock;
    P.LastFumble={P.SelfLosses,I,Clip,FVector(Origin,Z),Spill.Velocity,Goal,Ball};
    if (Harness)
        COURT_REPORT(TEXT("HANDLE LOSS actor=%d move=%s from=%s toward=%s"),I,*Clip.ToString(),
            *P.LastFumble.Release.ToString(),*Goal.ToString());
    Event(TEXT("FUMBLE"),I);
    return true;
}

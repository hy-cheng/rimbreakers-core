#include "Match.h"
#include "CourtReport.h"
#include "TripleThreatMotion.h"
#include "DribbleRead.h"

float FMatch::BreakChance(int I,int J,bool Repeat,float Quality) const
{
    if (J<0) return 0;
    const auto& R=ThreatRules;
    const bool Fake=Quality>=0;
    const auto& Q=A[J];
    // Discipline is staying square with feet set, plus above-average Guard.
    const float Discipline=R.DisciplineSlope*FMath::Max(0.f,Data[J].Steal-R.DisciplineGuard)
        +(Q.Stance>=T.PlantTime ? R.StancePenalty : 0.f);
    const float Fatigue=R.SpentBonus*(1.f-FMath::Clamp(Q.Fuel/TurboCapacity(J),0.f,1.f));
    const float Skill=A[I].MidDrive==EMidDrive::Euro && A[I].Lay ?
        .5f*(Data[I].Handle+Data[I].Finish) : float(Data[I].Handle);
    const float Base=T.BreakBasePct+T.HandleMinusGuardScale*(Skill-Data[J].Steal);
    if (Fake) return FMath::Clamp(Base+Fatigue-Discipline,0.f,T.BreakMaxPct)*Quality*(Repeat ? R.RepeatScale : 1.f);
    return FMath::Clamp(Base
        -(Repeat ? T.RepeatPenaltyPoints : 0.f),Repeat ? T.RepeatMinPct : T.BreakMinPct,
        Repeat ? T.RepeatMaxPct : T.BreakMaxPct);
}

static V2 FakeSide(const FMatch& M,int I,V2 Exit,bool Euro)
{
    const auto& H=M.A[I];
    const V2 In=(M.Rim(M.TeamOf(I))-H.P).GetSafeNormal();
    const V2 Right(-In.Y,In.X);
    const auto& D=M.MoveTiming(H.MoveClip);
    // Euro sells the first lane. Crossovers sell opposite the lateral exit.
    // For a straight drive use the carry side before the transfer.
    const double Side=Euro ? D.Travel(D.FumbleS).Y : -(In^Exit);
    if (Euro || FMath::Abs(Side)>M.T.DefenderReads.LateralDotMin)
        return Side<0 ? -Right : Right;
    return H.Left!=D.bSwitchesHand ? -Right : Right;
}

static bool Sold(const FHooper& Q)
{
    return Q.Reach || Q.Swipe || Q.Air || Q.Rush || Q.Slide || Q.Step;
}

void FMatch::BeginRead(int I)
{
    auto& H=A[I];
    H.Read={};
    if (H.Lay)
    {
        H.TargetMark=-1;
        if (H.MidDrive==EMidDrive::Running || H.MidDrive==EMidDrive::Contact ||
            !MoveTiming(H.MoveClip).ReleaseS) return;
        double Best=T.TargetRangeM;
        for (int J : RivalOrder(I))
        {
            const double Gap=V2::Distance(H.P,A[J].P);
            if (Gap<=Best && !A[J].Down && Facing(A[J],H.P) && ((A[J].P-H.P)|H.Lean)>0)
            {
                H.TargetMark=J;
                Best=Gap;
            }
        }
        Odds=BreakChance(I,H.TargetMark,false);
    }
    H.Read.Fake=FakeSide(*this,I,H.Stride,H.Lay>0);
    if (H.MidDrive==EMidDrive::Euro && H.LayLeft) H.Read.Fake=-H.Read.Fake;
    if (H.TargetMark>=0) H.Read.Committed=Sold(A[H.TargetMark]);
}

static FName ReactionClip(const FDefenderReads& R,bool Severe,bool Euro,V2 Face,V2 Fake)
{
    const auto& Pair=Severe ? R.TotallyBit : Euro ? R.Euro : R.Beaten;
    const int Side=(Face^Fake)>0 ? 1 : 0;
    const auto* Track=Pair.IsValidIndex(Side) ? R.Profiles.Find(Pair[Side]) : nullptr;
    if (!ensureMsgf(Track && !Track->Root.IsEmpty() && Track->RecoverEnd>0,
        TEXT("Missing defender reaction severe=%d euro=%d side=%d"),int(Severe),int(Euro),Side))
        return NAME_None;
    return Pair[Side];
}

void FMatch::TrackRead(int I,float Before,float NextAge)
{
    auto& H=A[I];
    if (H.TargetMark<0 || H.Read.Resolved) return;
    const auto& Q=A[H.TargetMark];
    const auto& D=MoveTiming(H.MoveClip);
    const auto& R=T.DefenderReads;
    const bool Euro=H.Lay>0;
    const auto* Usual=R.Profiles.Find(ReactionClip(R,false,Euro,Q.Face,H.Read.Fake));
    const auto* Severe=R.Profiles.Find(ReactionClip(R,true,Euro,Q.Face,H.Read.Fake));
    if (!Usual || !Severe)
    {
        H.Read.Resolved=true;
        return;
    }
    // Handler clocks stretch. Reaction poses play at their authored speed.
    const float Normal=D.BiteStart(Usual->WrongPlantS), Hard=D.BiteStart(Severe->WrongPlantS);
    const float First=FMath::Min(Normal,Hard);
    if (!Euro && !H.GuardState.Burst)
    {
        // A dribble move's read is the defender's own commands in the read window (DribbleRead.h):
        // a stick toward the fake bites, with turbo or a lunge it bites terribly. No roll.
        // Turbo+B blow-by keeps its own table below.
        const float Open=D.SellS, Close=Open+DribbleRead::WindowS(*this,I,H.TargetMark);
        if (NextAge>=Open && Before<=Close)
        {
            // A reach on the fake side (stick toward it) or a jump or lunge sells the fake terribly.
            // Any other reach is a steal try: it strips in the exposure window or misses (REACH
            // MISSED), the handler's advantage.
            const bool Toward=(Q.ReadMove|H.Read.Fake)>=DribbleRead::Rules().CommitStick;
            const bool Lunge=Q.Swipe || Q.Air || Q.Rush || Q.Slide || Q.Step || (Q.Reach && Toward);
            if (Toward || Lunge)
            {
                H.Read.Committed=true;
                H.Read.Severe|=Lunge || Q.ReadTurbo;
            }
        }
        // An authored signature dribble (Tala's Shammgod portion) sells its read with the
        // ankle-breaker, as in the Ultimate.
        if (const auto* Sig=H.SigMove==SigMoves::EMove::Handle ? SigMoves::FindMove(H.SigId) : nullptr;
            H.Read.Committed && Sig && Sig->AnkleBreaker && H.MoveClip==Sig->Clip)
            H.Read.Severe=true;
        const float At=H.Read.Committed ? (H.Read.Severe ? Hard : Normal) : Close;
        if (Before+UE_SMALL_NUMBER<At) return;
        if (ResolveRead(I))
            A[H.TargetMark].Bite.PlantAt=FMath::Max(0.f,D.BiteAtS-Before);
        return;
    }
    if (Before<=D.FumbleS)
        H.Read.Committed|=Sold(Q) || (NextAge>=First && (Q.Velocity|H.Read.Fake)>R.FakeSideSpeedMps);
    // The defender integrates the same tick after the handler. Start on the
    // first boundary after the sell, never a whole step before it.
    if (Before+UE_SMALL_NUMBER<First) return;
    if (!H.Read.Rated)
    {
        H.Read.Rated=true;
        H.Read.Severe=!H.Read.Committed && Data[I].Handle-Data[H.TargetMark].Steal>=R.HandleMargin &&
            BiteRolls.FRand()*100<R.AnkleBreakerPct;
        // An authored signature dribble (Tala's Shammgod portion) sells its read with the
        // ankle-breaker, as in the Ultimate. Winning the read is still the shared roll.
        if (const auto* Sig=H.SigMove==SigMoves::EMove::Handle ? SigMoves::FindMove(H.SigId) : nullptr;
            Sig && Sig->AnkleBreaker && H.MoveClip==Sig->Clip)
            H.Read.Severe=true;
    }
    if (Before+UE_SMALL_NUMBER>=(H.Read.Committed || H.Read.Severe ? Hard : Normal) && ResolveRead(I))
        A[H.TargetMark].Bite.PlantAt=FMath::Max(0.f,D.BiteAtS-Before);
}

float FMatch::BiteRecovery(const FHooper& P) const
{
    const auto* D=T.DefenderReads.Profiles.Find(P.Bite.Clip);
    return D ? FMath::Max(0.f,(D->RecoverStart-P.Bite.Elapsed)/P.Bite.Rate) : 0.f;
}

void FMatch::SetBite(int J,V2 Fake,bool Severe,bool Euro)
{
    auto& Q=A[J];
    const auto& R=T.DefenderReads;
    const V2 Face=Q.Face.IsNearlyZero() ? (A[Owner].P-Q.P).GetSafeNormal() : Q.Face.GetSafeNormal();
    const FName Clip=ReactionClip(R,Severe,Euro,Face,Fake);
    if (Clip.IsNone()) return;
    Q.Cancel();
    Q.Bite={Clip,Face,0,float(Speed(J))};
    Q.Velocity={};
    Q.Plant=Q.Palm=Q.Stance=Q.Whiff=Q.PoseTime=0;
    Q.Brace=Q.Sprinting=false;
    Q.Broken=true;
    Q.Lock=BiteRecovery(Q);
}

void FMatch::PreviewBite(int I,int J,V2 Flick)
{
    const auto& H=A[I];
    const V2 Fake=FakeSide(*this,I,Flick.GetSafeNormal(),H.Lay>0);
    const bool Commit=H.Read.Committed || Sold(A[J]) || (A[J].Velocity|Fake)>T.DefenderReads.FakeSideSpeedMps;
    SetBite(J,Fake,Commit,H.Lay>0);
}

bool FMatch::ResolveRead(int I,bool CatchFake)
{
    auto& H=A[I];
    if (H.Read.Resolved) return false;
    H.Read.Resolved=true;
    const int J=H.TargetMark;
    if (Harness && !CatchFake) COURT_REPORT(TEXT("DRIBBLE READ actor=%d mark=%d gap=%.3f odds=%.2f committed=%d"),
        I,J,J>=0 ? V2::Distance(H.P,A[J].P) : -1.,Odds,int(H.Read.Committed));
    if (J<0 || H.Read.Fake.IsNearlyZero()) return false;
    const auto& Q=A[J];
    if (Q.Down || Q.Roof || Q.Stun || Q.Wind || Q.Arm || !Q.Bite.Clip.IsNone() ||
        (!Q.Free() && !H.Read.Committed) || V2::Distance(H.P,Q.P)>(CatchFake ? T.Pass.OpenM : T.TargetRangeM)) return false;
    const bool Euro=H.Lay>0;
    const bool Skill=!CatchFake && !Euro && !H.GuardState.Burst;
    if (Skill)
    {
        // Skill-based dribble read: won only if the defender committed to the fake.
        if (!H.Read.Committed) return false;
    }
    else
    {
        const float Roll=Basics ? 0 : (CatchFake ? ThreatRolls : Euro || H.Link.Queued ? BiteRolls : Rand).FRand()*100;
        const float Chance=!CatchFake && IsLockedDown(J) && !Q.GuardState.Closing ?
            FMath::Min(Odds,100.f*DriveChance(I,J)) : Odds;
        if (Roll>=Chance) return false;
    }
    // A skill read's severity is the hard commit alone.
    const bool Severe=Skill ? H.Read.Severe : H.Read.Committed || H.Read.Severe;
    SetBite(J,H.Read.Fake,Severe,Euro);
    if (Q.Bite.Clip.IsNone()) return false;
    H.Read.Won=true;
    if (!CatchFake && !Euro) DribbleRead::Report(*this,I,Severe ? TEXT("terribly") : TEXT("bites"));
    DribbleRead::Earn(*this,J,Severe,CatchFake ? 2 : 1);
    if (Severe) UI_AnkleBreaker.Broadcast(I,J);
    if (Harness && !CatchFake) COURT_REPORT(TEXT("BITE actor=%d defender=%d live=%.3f clip=%s lock=%.3f committed=%d"),
        I,J,Live,*Q.Bite.Clip.ToString(),Q.Lock,int(H.Read.Committed));
    Event(Severe ? TEXT("ANKLE BREAK") : TEXT("BEATEN"),I,true);
    return true;
}

// One displacement integrator for live play and copied prediction poses.
// Root keys are cumulative metres from the initial defensive stance.
V2 FMatch::BiteDelta(FHooper& P,float Dt,V2 Input) const
{
    auto& B=P.Bite;
    const auto* Track=T.DefenderReads.Profiles.Find(B.Clip);
    if (!ensureMsgf(Track && !Track->Root.IsEmpty() && Track->RecoverEnd>0,
        TEXT("Lost defender reaction %s"),*B.Clip.ToString()))
    {
        B={};
        P.Lock=0;
        P.Broken=false;
        return V2::ZeroVector;
    }
    const auto& D=*Track;
    const float Start=B.Age;
    B.Elapsed=FMath::Min(D.RecoverEnd,B.Elapsed+Dt*B.Rate);
    B.Age=B.Elapsed;
    // A late read can leave only a fraction of a tick before the
    // transfer. Give the wrong-foot plant at least half its authored
    // time. Keep the full displacement, lock and recovery deadlines.
    if (B.PlantAt>0 && B.PlantAt<D.RecoverStart && B.Elapsed<D.RecoverStart)
    {
        const float Plant=FMath::Max(B.PlantAt,.5f*D.WrongPlantS);
        B.Age=B.Elapsed<=Plant ? D.WrongPlantS*B.Elapsed/Plant :
            FMath::Lerp(D.WrongPlantS,D.RecoverStart,(B.Elapsed-Plant)/(D.RecoverStart-Plant));
    }
    const FVector Shift=B.CatchSide ?
        TripleThreatMotion::Reaction(B,D,B.Age)-TripleThreatMotion::Reaction(B,D,Start) :
        D.Sample(B.Age)-D.Sample(Start);
    const V2 Right(-B.Facing.Y,B.Facing.X);
    const float Control=FMath::SmoothStep(D.RecoverStart,D.RecoverEnd,B.Age);
    P.Lock=BiteRecovery(P);
    P.Broken=P.Lock>0;
    P.Velocity=Input.GetClampedToMaxSize(1)*B.Speed*Control;
    const V2 Delta=Right*Shift.X+B.Facing*Shift.Y+P.Velocity*FMath::Min(Dt,FMath::Max(0.f,(B.Age-D.RecoverStart)/B.Rate));
    if (B.Age+UE_SMALL_NUMBER>=D.RecoverEnd) B={};
    return Delta;
}

bool FMatch::ProjectBite(FHooper& P,float Dt,const V2* Target) const
{
    if (P.Bite.Clip.IsNone() || P.Air) return false;
    P.P=Bound(P.P+BiteDelta(P,Dt,Target ? (*Target-P.P).GetSafeNormal() : V2::ZeroVector));
    return true;
}

bool FMatch::AdvanceBite(int I,float Dt,const FCommands& C)
{
    auto& P=A[I];
    if (P.Bite.Clip.IsNone() || P.Air) return false;
    if (!P.Lock && (C.Jump || C.Reach || C.Special || C.Palm))
    {
        P.Bite={};
        return false;
    }
    const V2 Delta=BiteDelta(P,Dt,C.Move);
    MoveBy(I,Delta,Delta.Size());
    return true;
}

// Observe the completed step. Responses never call SetBite, spend fuel, move
// a body or participate in the contact solver. The side is latched on a miss.
void FMatch::UpdateDefenderResponses()
{
    const auto& Profiles=T.DefenderReads.Visual;
    if (Profiles.IsEmpty() || !IsPlayer(Owner)) return;
    const auto& H=A[Owner];
    const bool Gather=Phase==EPlay::Carry && H.Lay>0;
    const bool Lay=Phase==EPlay::Shot && Scoop;
    const bool Dunk=Phase==EPlay::Dunk;
    const bool Swatted=Swat.Active(*this) && !Swat.Counter && (Scoop || DunkActor==Owner);
    // Same four-second live-change window used to measure transition breaks.
    const bool Early=Transition>=0 && Live>=Transition && Live-Transition<=4.f;
    for (int I:Players())
    {
        auto& P=A[I];
        auto& V=P.Response;
        const auto Previous=V;
        V={};
        if (P.Down || P.Stun || P.Landing || !P.FinishClip.IsNone() || !P.Bite.Clip.IsNone()) continue;
        if (P.Whiff>0 && !P.Air)
        {
            const bool Left=(P.Face^(Ball-P.P))<0;
            const auto& Take=Profiles.FindChecked(Left ? "SwipeMiss_L" : "SwipeMiss_R");
            V.Clip=!Previous.Chase && !Previous.Clip.IsNone() ? Previous.Clip : Take.Clip;
            V.Age=Take.Cues.FindChecked("recover_end")*FMath::Clamp(1.f-P.Whiff/T.Miss,0.f,1.f);
        }
        else if (TeamOf(I)!=Team && !Ultimate && (Gather || Lay || Dunk || Swatted))
        {
            const bool Continuing=Previous.Chase && Previous.Trip==Id;
            const bool Hit=Swatted && Swat.Player==I;
            const bool Planned=Lay && PendingBlock.Player==I && !PendingBlock.Counter;
            const bool Trailing=((H.P-P.P)|(Rim(Team)-(Dunk ? Origin : H.P)))>0;
            const bool Contest=(Gather && BestContest(Owner,H.P,false)==I) ||
                (Lay && Contested && Economy.Challenger==I) ||
                (Dunk && P.Air && Facing(P,H.P) && V2::Distance(P.P,H.P)<=T.ContestRadius);
            if (!Continuing && (!Early || !Trailing || !(Hit || Planned || Contest))) continue;
            const auto& Take=Profiles.FindChecked("ChaseContest");
            const float Contact=Take.Cues.FindChecked("contact");
            float Relative=Elapsed;
            if (Gather) Relative=H.Lay-MoveTiming(H.MoveClip).LayTime;
            else if (Planned) Relative-=PendingBlock.ContactS;
            else if (Dunk) Relative-=DunkTrack() ? DunkTrack()->Impact : Duration;
            if (Relative < -Contact || Relative>Take.Cues.FindChecked("retract")-Contact) continue;
            V={Take.Clip,Contact+Relative,Id,true};
        }
        if (Harness && Audit.Tracking && !V.Clip.IsNone() && V.Clip!=Previous.Clip)
            COURT_REPORT(TEXT("DEF RESPONSE id=%d actor=%d live=%.3f clip=%s age=%.3f"),
                Id,I,Live,*V.Clip.ToString(),V.Age);
    }
}

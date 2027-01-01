#include "Match.h"
#include "PassBoundary.h"
#include "PassReceive.h"
#include "PostEntry.h"
#include "OffenseView.h"
#include "DribbleRead.h"
#include "AITravel.h"
#include "ShotOpenness.h"
#include "RimProtection.h"
#include "CourtReport.h"
#include "StealSkills.h"
#include <algorithm>

void FMatch::Matchups(int Receiver)
{
    // Lexicographic order preserves the first assignment on equal distances.
    auto gap=[&](int I,int J){ return V2::Distance(A[I].P,A[J].P); };
    const auto Home=TeamPlayers(0);
    auto Away=TeamPlayers(1);
    // Spend up to one matchup read of travel to pair interior players
    // at a dead ball. Live changes of possession use proximity first.
    const bool Reset=!Basics && Phase==EPlay::Inbound;
    int Stopper=-1;
    if (!Basics && !Reset)
        for (int D:Opponents(Receiver))
            if (!A[D].Down && !A[D].Stun && !A[D].Broken &&
                (Stopper<0 || gap(D,Receiver)<gap(Stopper,Receiver))) Stopper=D;
    double Best=TNumericLimits<double>::Max();
    do
    {
        if (Stopper>=0 && Away[FMath::Min(Receiver,Stopper)]!=FMath::Max(Receiver,Stopper)) continue;
        double Cost=0;
        for (int I:Home)
        {
            const int J=Away[I-First(TeamOf(I))];
            Cost+=gap(I,J);
            if (Reset)
                Cost-=T.Defense.MatchWeightS*FMath::Min(Speed(I),Speed(J))*
                    RimProtection::InteriorMatch(Data[I],Data[J]);
        }
        if (Cost>=Best) continue;
        Best=Cost;
        for (int I:Home)
        {
            const int J=Away[I-First(TeamOf(I))];
            A[I].Mark=J;
            A[J].Mark=I;
        }
    } while (std::next_permutation(Away.GetData(),Away.GetData()+Away.Num()));
    if (!ManualDefense && Human >= 0 && Human != TeamOf(Receiver))
    {
        Selected=First(Human);
        for (int J:TeamPlayers(Human))
            if (!A[J].Down && (A[Selected].Down || gap(J,Receiver)<gap(Selected,Receiver))) Selected=J;
    }
}
bool FMatch::Open(int I) const
{
    V2 From = A[I].P, To = Rim(Team);
    for (int j : RivalOrder(I))
    {
        if (A[j].LaidOutByScreen()) continue;
        if (V2::Distance(From, A[j].P) <= T.OpenGap || V2::Distance(To, A[j].P) <= T.OpenGap ||
            FMath::PointDistToSegment(FVector(A[j].P, 0), FVector(From, 0), FVector(To, 0)) <= T.Lane)
            return false;
    }
    return true;
}

EFinish FMatch::Choose(int I, const FCommands &C) const
{
    if (SeatRules[I].ForceFade && !Ultimate) return EFinish::Fade;
    if (SeatRules[I].ShotMode==5 && !Ultimate) return EFinish::Jumper;
    if (SeatRules[I].ShotMode && !Ultimate)
        return SeatRules[I].ShotMode==4 ? EFinish::Auto : EFinish::Lay;
    auto &P = A[I];
    V2 To = Rim(Team) - P.P, Dir = To.GetSafeNormal(), U = C.Move.GetSafeNormal();
    double D = To.Size(), Dot = U | Dir;
    bool Drive = Driving(I,C);
    bool Power = CanPowerDunk(I,C);
    // Turbo drive rule (design/live/CONTROLS.md): a rim attack in the paint or a breakaway is
    // a dunk or a layup, never a pull-up, fade or step-back. Humans and the AI share this.
    const bool Attack = AttackingRim(I,C);
    const bool Paint=PaintDunk(I,C);
    int J = NearestOpponent(I);
    V2 Away = P.P - A[J].P;
    // The split buffers its retreat before the ordinary shot-stick reader runs.
    const bool SplitRetreat=P.ScoreStyle==EScoreStyle::BetweenRetreat && Dot<=T.StepAwayDot;
    // A modified retreat skips the ordinary stick reader. Expose the same
    // retreat to the live pickup probe that the gather will see.
    const bool ModifiedRetreat=C.ScoreMove && Dot<=T.StepAwayDot;
    bool Lean = (!HumanControlled(I) || SplitRetreat || ModifiedRetreat) && !Attack && C.Move.Size() >= T.StepStickMinimum &&
                (Dot <= T.StepAwayDot || (!Drive && !Power && Away.Size() <= 2.25 && (U | Away.GetSafeNormal()) >= .7));
    bool Inside = Drive || D <= T.Under || Attack;
    const bool Big=Data[I].Finish>=80 || Data[I].Power>=75;
    const float FreeM=DunkLimits.Enabled ? (Big ? DunkLimits.FreeBigM : DunkLimits.FreeSmallM)
                                        : (Big ? T.BigRadius : T.SmallRadius);
    if (!MayDunk(I) && (Attack || (Inside && !Lean && D<=FreeM) ||
        (C.Turbo && Dot>=.6 && D<=DunkLimits.RimAttackM))) return EFinish::Lay;
    const bool FreeTake=Inside && !Lean && D<=FreeM && InsideDunkPlant(P.P) && Open(I);
    if (D<=SeatRadius(I) && (Paint || FreeTake || Power))
    {
        // A clean catch under the rim needs no run-up. CommitGather charges
        // the normal power cost once, after the defense gets its wall read.
        const bool Clear=FreeTake || Open(I);
        if (Clear && Big && D<=FreeM)
            return P.Fuel>=T.DunkCost ? EFinish::Power : EFinish::Auto;
        if (!Breakaway(I))
        {
            const double Closing=P.Velocity|Dir;
            // Outside standing reach, holding Turbo alone isn't a run-up.
            if (Closing<T.DriveSpeed && (!Power || D>FreeM)) return EFinish::Lay;
            // A defender in the takeoff lane can force a finesse finish.
            // Check the actual matchup, not the nearest trailing defender.
            for (int K:Opponents(I))
            {
                const auto& Help=A[K];
                if (Help.Down || Help.Stun || Help.Broken) continue;
                const V2 Gap=Help.P-P.P;
                const double Along=Gap|Dir;
                const float Width=Facing(Help,P.P) ? T.Lane : T.Body;
                if (Along<0 || Along>D+T.Body*.5 || FMath::Abs(Gap^Dir)>Width) continue;
                const float Edge=Data[I].Power-.5f*(Data[K].Block+Data[K].Power);
                if (Closing<T.DriveSpeed || (Edge<0 && Closing<2*T.DriveSpeed)) return EFinish::Lay;
            }
        }
    }
    if (Paint) return Power ? EFinish::Power : EFinish::Auto;
    if (FreeTake) return EFinish::Auto;
    if (Power)
        return EFinish::Power;
    if (Attack)
        return EFinish::Lay;
    if (Lean && Dot<=T.StepAwayDot && !P.DeadDribble && !P.Sealed && !C.Stance && !P.Brace)
        return P.StepBonusS>0 ? EFinish::Jumper : EFinish::StepBack;
    if (Lean)
        return EFinish::Fade;
    return Inside && D <= T.BigRadius ? EFinish::Lay : EFinish::Jumper;
}
static EFinish DirectionalFinish(const FCommands& C,bool Planted)
{
    const double Along=C.ShotAxis|C.ShotTravel;
    const bool Back=Along<0 && -Along>=FMath::Abs(C.ShotAxis^C.ShotTravel);
    return C.ShotStep && Back && !Planted ? EFinish::StepBack : EFinish::Fade;
}

FString FMatch::Preview(int I, const FCommands &C) const
{
    const TCHAR *Names[] = {TEXT("JUMPER"),    TEXT("FADEAWAY"),   TEXT("LAYUP"),
                            TEXT("AUTO DUNK"), TEXT("POWER DUNK"), TEXT("PUTBACK"), TEXT("STEP-BACK")};
    const auto& P=A[I];
    if (P.FadePickup.Waiting) return TEXT("FADEAWAY");
    if (P.Hold || P.Lay || (P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook))
        return Names[int(P.Finish)];

    auto Kind=Choose(I,C);
    // Preview the same stick gesture without consuming the live flick.
    if (P.ScoreStyle==EScoreStyle::Ordinary && (!C.ScoreMove || Height(I)>UE_KINDA_SMALL_NUMBER) &&
        HumanControlled(I) && !Ultimate &&
        !SeatRules[I].ShotMode && !SeatRules[I].ForceFade && !AttackingRim(I,C))
    {
        auto Stick=P.ShotStick;
        auto Press=C;
        Press.Shoot=true;
        Stick.Read(P,Press,1.f/60);
        if (!Press.ShotTravel.IsNearlyZero()) Kind=DirectionalFinish(Press,CatchPumpPlanted);
    }
    // Only a fresh press can select a variant. Cross-shot replay strips the modifiers.
    if (C.Shoot && !P.CardHopActive && I==Owner && Phase==EPlay::Carry && LivePlay() &&
        !(P.CrossShot.Released && !P.CrossShot.Side))
    {
        if (RunningHookPress(I,C))
        {
            const double Range=V2::Distance(P.P,Rim(Team));
            if (Range<=PostRules.RangeM && Range<=PostRules.HookM && RunningHookStride(I,C,P.Velocity))
                return Names[int(EFinish::Lay)];
        }
        if (C.ScoreMove && MidRangeDrive(I,C)==EMidDrive::None &&
            ScoreRequest(I,C,Kind)==EScoreStyle::OneLegFade)
            Kind=EFinish::Fade;
    }
    FString Out = Names[int(Kind)];
    if (Kind != EFinish::Auto && Kind != EFinish::Power &&
        V2::Distance(A[I].P, Rim(Team)) <= T.DunkRadius)
        Out += A[I].Fuel < T.DunkCost ? TEXT("  / NEED 20") : TEXT("  / TURBO + DRIVE");
    return Out;
}
void FMatch::PumpFake(int I,bool FromCatch)
{
    auto& P=A[I];
    // A manual shot press exits the catch read before the tap is released.
    // Restore the held stance only if no bounce or handle has started.
    if (!FromCatch && HumanControlled(I) && CatchDribbleAvailable && !P.DeadDribble && !Basics)
    {
        FromCatch=true;
        ThreatState={};
        ThreatState.Move=TripleThreat::EMove::Pump;
        ThreatState.Side=P.Left ? -1 : 1;
        ThreatState.Mark=NearestOpponent(I);
    }
    const float Recovery=Data[I].MoveReturnS>0 ? Data[I].MoveReturnS : T.FakeTime;
    // The catch still has a live dribble. Its own read clock replaces
    // the tap lock and its distinct pose avoids a second legacy AI roll.
    P.Lock=FromCatch ? 0.f : FMath::Max(0.f,Recovery-P.Hold);
    P.DeadDribble=!FromCatch;
    CatchPumpPlanted=FromCatch;
    if (!FromCatch && V2::Distance(P.P,Rim(Team))<=PostRules.RangeM)
        P.Post.Style=FPostState::EStyle::Pump;
    P.MoveClip=NAME_None;
    P.CatchJumper=false;
    P.Pose=FromCatch ? "OB_Pump_Fake" : "PumpFake";
    P.PoseTime=FromCatch ? ThreatRules.PumpS+ThreatRules.ReadS : P.Lock;
    P.FadePickup={};
    P.Hold=P.PostTurnS=0;
    P.ScoreStyle=EScoreStyle::Ordinary;
    Event(TEXT("PUMP FAKE"),I);
}

// One wall read before takeoff. A second defender does not buy another roll.
static float PaintWallChance(const FMatch& M,int I)
{
    const auto& H=M.A[I];
    const V2 To=M.Rim(M.TeamOf(I))-H.P;
    const double Range=To.Size();
    if (Range>M.T.DunkRadius || Range<UE_SMALL_NUMBER) return 0;
    const V2 In=To/Range;
    const float Momentum=FMath::Clamp(float((H.RunIn|In)/M.Speed(I,true)),0.f,1.f);
    float Best=0;
    for (int J:M.Opponents(I))
    {
        const auto& D=M.A[J];
        if (!D.Free() || D.Stun || D.Broken) continue;
        const V2 Gap=D.P-H.P;
        const double Along=Gap|In;
        const float Offset=FMath::Abs(float(Gap^In));
        if (Along<=0 || Along>Range) continue;
        const bool Set=D.Plant>=M.T.PlantTime && D.Velocity.Size()<=M.T.PlantSpeed && (D.Face|-In)>=.8;
        // A rotating helper with a hand up must actually meet the takeoff lane.
        const float Extra=RimProtection::Challenge(M,J).ReachM;
        const bool Meeting=M.TeamSize==3 && !M.Ultimate && D.Palm>0 && Gap.Size()<=M.T.Gap+Extra;
        const float Width=M.T.Body+(Meeting ? Extra : 0.f);
        if ((!Set && !Meeting) || Offset>=Width) continue;
        float Pressure=ShotOpenness::Contest(M,I,J,H.P,EFinish::Lay);
        if (Meeting) Pressure*=ShotOpenness::Earned(M,J).Scale;
        if (Pressure<=0 || (!Meeting && Pressure<.65f)) continue;
        const int Edge=M.Data[J].Block+M.Data[J].Power-M.Data[I].Finish-M.Data[I].Power;
        const float Fuel=(D.Fuel-H.Fuel)/M.T.MaxTurbo;
        const float Square=1.f-FMath::Square(Offset/Width);
        // At even ratings and fuel a square wall turns about 45% of
        // standing attempts into lays. Keep a chance to beat any wall.
        const float Chance=FMath::Clamp(.45f+.004f*Edge+.18f*Fuel-.22f*Momentum,.08f,.80f);
        Best=FMath::Max(Best,Chance*Square*FMath::Min(1.f,Pressure));
    }
    return Best;
}

void FMatch::CommitGather(int I)
{
    auto& P=A[I];
    if (!P.Committed && (P.Finish==EFinish::Power || P.Finish==EFinish::Auto))
    {
        // Commit once before paying for a dunk or activating a signature.
        // Choose and FinishNow are previews and must never advance a stream.
        const float Chance=PaintWallChance(*this,I);
        if (Chance>0 && LayRolls.FRand()<Chance) P.Finish=EFinish::Lay;
    }
    P.Committed = true;
    if (P.SigBuffered)
    {
        const auto Slot=SigSlots(I).X;
        const bool Dunk=P.Finish==EFinish::Power || P.Finish==EFinish::Auto;
        if (Slot==(Dunk ? SigMoves::EMove::Dunk : SigMoves::EMove::Shot))
            ActivateSig(I,Slot,P.Finish==EFinish::Power ? T.DunkCost : 0.f);
        P.SigBuffered=false;
    }
    P.Exposed = 0;
    P.LastCross = -100;
    if (P.Finish == EFinish::Power && (!DunkLimits.Enabled || P.PressD<=SeatRadius(I)))
        Spend(I, T.DunkCost);
}
// Latch at the press, after secure possession. A catch plant can settle during
// the grounded gather before takeoff. A running receiver still needs to stop.
void FMatch::PrepareJumper(int I)
{
    auto& P=A[I];
    // Jumping ends the paid slide before release. Remember only defenders
    // who had already arrived when this shooter started the gather.
    P.PullUpLocks=0;
    if (I==Owner)
        for (int J=0; J<PlayerCount(); ++J)
            if (TeamOf(J)!=Team && IsLockedDown(J) && !A[J].GuardState.Closing)
                P.PullUpLocks|=1<<J;
    P.CatchJumper=P.Finish==EFinish::Jumper && IsTeammate(I,Passer) && P.Caught<.24f;
    const bool CatchPlant=P.CatchJumper && !P.Air && P.Velocity.Size()<=T.PlantSpeed;
    P.Planted=Passives && Data[I].SkillKit()=="Skill_Left_Margin" && (P.Stationary>=.5f || CatchPlant);
}

// Pure preview shared by the rim press and the actual gather.
EScoreStyle FMatch::ScoreRequest(int I,const FCommands& C,EFinish Kind) const
{
    const auto& P=A[I];
    constexpr auto No=EScoreStyle::Ordinary;
    if (!C.ScoreMove || !C.Shoot || C.ScoreConflict() || C.Post || C.Pick || P.Brace ||
        !C.Flick.IsNearlyZero() || C.SigHeld || C.ContextFamily!=SigMoves::EFamily::None ||
        I!=Owner || !HumanControlled(I) || Phase!=EPlay::Carry || !LivePlay() || Ultimate || Oop ||
        StopLeft>0 || HoldFrame>0 || Freeze>0 || LegendaryFrozen() || P.Landing || !P.Free() || P.Stun || P.Sealed || P.Post.Active ||
        P.DeadDribble || P.Committed || P.RimPress || P.BoardCarry || P.SigMove!=SigMoves::EMove::Empty ||
        P.Link.Queued || !P.Link.Clip.IsNone() || CatchPumpPlanted) return No;
    // Layup follow-through can still carry lift after the action lock clears.
    if (!P.FinishClip.IsNone() || Height(I)>UE_KINDA_SMALL_NUMBER) return No;
    const V2 To=Rim(Team)-P.P;
    const double D=To.Size(),Speed=P.Velocity.Size();
    const V2 In=To.GetSafeNormal();
    if ((Kind==EFinish::StepBack || Kind==EFinish::Fade) && D>T.Close && Speed>=T.DriveSpeed &&
        P.StepBonusS<=0 && C.Move.Size()>=T.StepStickMinimum && (C.Move.GetSafeNormal()|In)<=T.StepAwayDot)
        return EScoreStyle::OneLegFade;
    if (Split.I<0 && !P.RetreatHeld && P.RetreatWaitS<0 && Kind==EFinish::Lay && D>=1.8 && D<=T.BigRadius && Driving(I,C) &&
        (P.Velocity|In)>=FMath::Max(3.,.75*Speed) && Open(I))
        return EScoreStyle::SpinLayup;
    return No;
}

void FMatch::HandleShot(int I, FCommands C, float Dt, bool AtCatch)
{
    auto &P = A[I];
    if (P.Lay) return AdvanceLay(I,C.Release,Dt);
    // Button-up samples the meter already shown. The release tick can
    // advance the gather, but must not give the shooter another green.
    const float DisplayedHold=C.Release && HumanGreens(I) && P.ShotCue()==EShotCue::Jumper ? P.Hold : 0.f;
    const int Mode=Ultimate ? 0 : SeatRules[I].ShotMode;
    bool spinLay=false;
    // The stick can cross the dead zone just after the shoot button. Read
    // the retreat until the gather commits, without restarting its clock.
    const auto PullingAway = [&] {
        return HumanControlled(I) && !Ultimate &&
            C.Move.Size()>=.45f && (C.Move.GetSafeNormal() | (Rim(Team)-P.P).GetSafeNormal())<=T.StepAwayDot;
    };
    // A pump after picking up the dribble locks the pivot. A catch fake
    // also plants the feet, but leaves a first dribble available.
    const auto RetreatFinish = [&] {
        return P.DeadDribble || CatchPumpPlanted || P.Sealed || C.Stance || P.Brace || P.StepBonusS>0
            ? EFinish::Fade : EFinish::StepBack;
    };
    if (!P.Hold)
    {
        // A restricted press outside its legal range leaves the dribble live.
        // Use real lay profiles, the normal post hook and legal dunk plants.
        if (Mode==5 && !P.DirectionLocked) return;
        if (Mode && Mode!=5)
        {
            if (!InShotModeRange(I)) return;
            P.DirectionLocked=false;
            P.Post={};
            if (Mode==2)
            {
                P.PressD=V2::Distance(P.P,Rim(Team));
                P.Lean=(P.P-Rim(Team)).GetSafeNormal();
                P.MoveClip=NAME_None;
                P.Planted=false;
                Attempt=0;
                P.Finish=EFinish::Lay;
                P.Post.Active=P.Post.Hook=P.Committed=true;
                P.LayButton=C.Release && !C.ShootHeld && HumanControlled(I) ? 0.f : -1.f;
                ++SeatEvents[I].Shot;
                return;
            }
        }
        // Price the edge at the press. The long approach supplies this tick's
        // movement itself, so probing forward here would consume a second stride.
        const bool Returned=P.FadePickup.GripZ>0;
        const auto Route=Mode || Returned || P.DeadDribble ? EMidDrive::None : MidRangeDrive(I,C);
        if (!Mode && !AtCatch && !P.DeadDribble && Route==EMidDrive::None && Sweep(I, C.Move * Speed(I,C.Turbo && P.Fuel>0) * Dt, Dt,
                  true))
        {
            P.FadePickup={};
            return;
        }
        // A lateral step has already spent its bounce, even near the rim.
        P.Finish = Returned ? EFinish::Fade : P.DirectionLocked ? EFinish::Jumper : Choose(I, C);
        if (SeatRules[I].ForceFade && !Ultimate)
        {
            P.Finish=EFinish::Fade;
            P.DirectionLocked=true;
            C.ShotTravel=(P.P-Rim(Team)).GetSafeNormal();
            if (C.ShotTravel.IsNearlyZero()) C.ShotTravel=-Rim(Team).GetSafeNormal();
        }
        else if (!Returned && !Mode && HumanControlled(I) && !Ultimate && !C.ShotTravel.IsNearlyZero() && !AttackingRim(I,C))
        {
            P.Finish=DirectionalFinish(C,CatchPumpPlanted);
            P.DirectionLocked=true;
        }
        else if (!Mode && !P.DirectionLocked && (P.Finish==EFinish::StepBack || P.Finish==EFinish::Jumper) && PullingAway())
            P.Finish=RetreatFinish();
        P.MidDrive=P.Finish==EFinish::Lay ? Route : EMidDrive::None;
        if (Returned) P.ScoreStyle=EScoreStyle::OneLegFade;
        else if (C.ScoreMove && !AtCatch && Route==EMidDrive::None)
        {
            const auto Style=ScoreRequest(I,C,P.Finish);
            spinLay=Style==EScoreStyle::SpinLayup;
            if (Style==EScoreStyle::OneLegFade)
            {
                P.Finish=EFinish::Fade;
                P.ScoreStyle=Style;
            }
        }
        P.RunIn=P.Velocity;
        P.SigBuffered=!Mode && C.SigHeld;
        PrepareJumper(I);
        P.PressD = V2::Distance(P.P, Rim(Team));
        P.Lean = P.DirectionLocked ? C.ShotTravel : C.Move.GetSafeNormal();
        P.JumperButtonS = 0;
        // Only the grounded read can overlap the live return. Never skip the
        // retreat sweep or commit before the ball is back in the hand.
        auto& Pickup=P.FadePickup;
        if (Returned)
        {
            // Spend additional ground time rather than forcing an impulse
            // through a shortened plant. The input clock stays independent.
            const V2 Exit=P.Lean*(T.FadeTravel/(T.Perfect-T.ReadTime));
            const float Required=float((Exit-P.RunIn).Size()/Pickup.MaxBrake);
            Pickup.ExtraS=FMath::Max(0.f,Required-(Pickup.SupportS-Pickup.ReadS));
        }
        const float Read=Pickup.ReadS;
        P.Hold = Read+UE_SMALL_NUMBER;
        if (P.Finish==EFinish::StepBack)
        {
            BeginStepBack(I,P.Lean,false);
            if (P.DirectionLocked) P.Lean=C.ShotAxis;
        }
        Attempt = 0;
    }
    else
    {
        if (!Mode && !P.DirectionLocked && !P.Committed && P.Hold<T.ReadTime && P.Finish==EFinish::Jumper && C.ShootHeld && PullingAway())
        {
            P.Finish=RetreatFinish();
            P.Lean=C.Move.GetSafeNormal();
            if (P.Finish==EFinish::StepBack) BeginStepBack(I,C.Move,false);
            P.CatchJumper=false;
        }
        auto& Pickup=P.FadePickup;
        if (Pickup.GripZ>0)
        {
            Pickup.HeldS+=Dt;
            const float Ground=Pickup.SupportS-Pickup.ReadS+Pickup.ExtraS;
            P.Hold=Pickup.ReadS+Pickup.HeldS-Pickup.ExtraS*FMath::Min(1.f,Pickup.HeldS/Ground);
        }
        else P.Hold += Dt;
    }
    if (P.RimFinish())
    {
        // The picker has already committed the finish. X never charges a rim shot.
        const V2 To=Rim(Team)-P.P;
        if ((P.RunIn|To)<=0) P.RunIn={};
        // Long tracks already contain their full ground stride. A second gather
        // would carry the runner out of the selected track's legal start range.
        const bool LongTrack=DunkLimits.Enabled && P.Finish==EFinish::Power && P.PressD>SeatRadius(I);
        // An extended plant spends its extra distance at takeoff. A normal
        // run-in would walk the sprinter back inside the stock radius.
        const bool Extended=SeatRules[I].PlantExtraM>0 && P.PressD>DunkPlantM+VerticalPlant(I);
        if (!Extended && !LongTrack && P.Finish!=EFinish::Lay && P.Hold<T.ReadTime && To.Size()>.65+P.RunIn.Size()*Dt)
        {
            if (AtCatch) return; // The receiver already moved this tick.
            const V2 Before=P.P;
            Sweep(I,P.RunIn*Dt,Dt);
            P.Velocity=(P.P-Before)/Dt;
            return;
        }
        P.Velocity=P.RunIn;
        // Skip the wall-read conversion to a layup. Contests and blocks
        // still apply to the launched dunk.
        if (Mode==4)
        {
            if (!InsideSeatPlant(I,P.P)) { P.Cancel(); return; }
            P.Committed=true;
            P.Exposed=0;
            P.LastCross=-100;
            if (LaunchGather(I))
            {
                ++SeatEvents[I].Shot;
                P.Fuel=FMath::Min(P.TurboLimit,P.Fuel+SeatRules[I].ShotPower);
            }
            else P.Cancel();
            return;
        }
        if (!P.Committed) CommitGather(I);
        if (LaunchGather(I)) return;
        if (P.Finish==EFinish::Lay)
        {
            P.MoveClip=NAME_None;
            if (Mode) ++SeatEvents[I].Shot;
            auto Clip=Mode==1 ? FName("OB_Floater") : Mode==3 ? FName("OB_Reverse") :
                P.MidDrive==EMidDrive::None ? OffenseView::Pick(*this,I,"Layup_L",NAME_None) :
                DriveProfile(P.MidDrive);
            if (!Mode && spinLay && (Clip=="OB_Finger_Roll" || Clip=="OB_Floater" || Clip=="OB_Reverse"))
            {
                Clip="OB_Reverse";
                P.ScoreStyle=EScoreStyle::SpinLayup;
            }
            StartLay(I,Clip,false);
            // The regular shot picker has already decided this is a legal lay.
            if (C.ContextFamily==SigMoves::EFamily::UpAndUnder || (C.Post && P.DeadDribble))
                P.Post.Style=FPostState::EStyle::Under;
            if (!AtCatch && !P.RunIn.IsNearlyZero()) AdvanceLay(I,C.Release,Dt);
            return;
        }
    }
    if (P.FadePickup.GripZ>0)
    {
        auto& Pickup=P.FadePickup;
        const float Button=Pickup.HeldS+Pickup.WaitS;
        if (!Pickup.EdgeS && (C.Release || Button+.0001f>=ShotLimit(I)))
            Pickup.EdgeS=FMath::Min(Button,ShotLimit(I));
        if (Pickup.EdgeS)
        {
            C.Release=Pickup.EdgeS+.0001f<T.ReadTime;
            if (C.Release)
            {
                P.Velocity={};
                PumpFake(I,false);
                return;
            }
            P.JumperButtonS=Pickup.EdgeS;
        }
    }
    const auto buttonTime=[&]{ return FMath::Min(DisplayedHold>0 ? DisplayedHold : P.Hold,ShotLimit(I)); };
    // Stop on the pump edge, before spending any more of the final stride.
    if (P.DirectionLocked && C.Release)
    {
        float& Edge=P.Finish==EFinish::StepBack ? P.StepButtonS : P.JumperButtonS;
        if (!Edge) Edge=buttonTime();
    }
    const bool Pump=!P.DirectionLocked && C.Release && P.RimPress>=0 && P.Hold+.0001f<T.ReadTime;
    // Decelerate through one step. Use actual displacement so a collision
    // cannot restore the incoming speed on the next gather frame.
    constexpr float PlantS=.15f;
    const bool ReturnFade=P.FadePickup.GripZ>0 && P.ScoreStyle==EScoreStyle::OneLegFade;
    if (ReturnFade && Dt>0)
    {
        // Use the grounded part of FadeLift to redirect the actual swept
        // velocity. Once airborne only contact can change that tangent.
        auto& Pickup=P.FadePickup;
        const float Support=Pickup.SupportS;
        const float Ground=Support-Pickup.ReadS+Pickup.ExtraS;
        const float Left=FMath::Max(0.f,Ground-Pickup.HeldS);
        const float Step=FMath::Min(Dt,Left);
        const V2 Start=P.P, Prior=P.Velocity;
        if (Step>0)
        {
            const V2 Out=P.Lean*(T.FadeTravel/(T.Perfect-T.ReadTime));
            const V2 Gap=Out-Prior;
            // Price support once from entry. A late collision cannot create
            // unlimited catch-up acceleration on the last grounded sample.
            const double Rate=(Out-P.RunIn).Size()/Ground;
            const double Brake=FMath::Min(Pickup.MaxBrake,FMath::Max(PlantBrake(I,Prior.Size()),Rate));
            P.Velocity+=Gap.GetClampedToMaxSize(Brake*Step);
        }
        Pickup.Load=FMath::SmoothStep(0.f,T.ReadTime,Pickup.WaitS+P.Hold-Pickup.ReadS)*
            (1.f-FMath::SmoothStep(T.ReadTime,Support,P.Hold));
        const V2 Delta=P.Velocity*Dt+(Prior-P.Velocity)*(.5*Step);
        Sweep(I,Delta,Dt);
        if (P.Stun || P.Down || Owner!=I || Phase!=EPlay::Carry) return;
        if (!(P.P-Start).Equals(Delta,UE_KINDA_SMALL_NUMBER)) P.Velocity=(P.P-Start)/Dt;
    }
    else if (!Pump && Dt>0 && P.Finish==EFinish::Jumper && P.Hold<PlantS && !AtCatch && !P.CatchJumper &&
        !P.DeadDribble && !P.PostTurnS && !C.Post && !P.SigBuffered && !P.Velocity.IsNearlyZero() && P.RunIn.Size()>1.5 &&
        (P.RunIn|(Rim(Team)-P.P).GetSafeNormal())>.65*P.RunIn.Size())
    {
        const float Left=PlantS-P.Hold;
        const float Step=FMath::Min(Dt,Left);
        const V2 Before=P.P;
        Sweep(I,P.Velocity*(Step*(1.-.5*Step/Left)),Step);
        P.Velocity=(P.P-Before)*((Left-Step)/(Step*(Left-.5*Step)));
    }
    else if (!P.PostTurnS || !P.Committed) P.Velocity={};
    if (P.Hold + .0001f < T.ReadTime)
    {
        if (Pump) PumpFake(I,false);
        return;
    }
    if (!P.Committed) CommitGather(I);
    if (P.Finish==EFinish::StepBack)
    {
        if (!P.StepButtonS && (C.Release || P.Hold+.0001f>=ShotLimit(I)))
            P.StepButtonS=buttonTime();
        AdvanceStepBack(I,Dt,false);
        return;
    }
    // A tap already took the pump-fake path above. Once a normal jumper
    // commits, keep gathering to this shooter's release key. A change of
    // controller or another press must not erase or re-grade the first edge.
    if (P.Finish==EFinish::Jumper && P.RimPress>=0 &&
        !Ultimate)
    {
        if (!P.JumperButtonS && C.Release && HumanControlled(I))
            P.JumperButtonS=buttonTime();
        if (P.JumperButtonS)
        {
            // Preserve a legal buzzer beater with a shorter, rushed motion.
            if (P.Hold+.0001f < ShotTarget(I) && FMath::Min(Clock,Time)>Dt+.0001f) return;
            Shoot();
            return;
        }
    }
    if (P.Finish == EFinish::Fade && !ReturnFade)
    {
        const float Age=P.Hold-P.PostTurnS;
        // Keep the legacy sweep for ordinary fades and clock-shortened turns.
        const float Target=P.PostTurnS>0 ? ShotTarget(I) : 0.f;
        const double Support=P.FadePickup.SupportS;
        if (P.PostTurnS>0 && P.Committed && Dt>0 && Age>0 &&
            Target>P.PostTurnS+Support && P.Hold+FMath::Min(Clock,Time)+.0001f>=Target)
        {
            const V2 Start=P.P;
            V2 Delta=P.Velocity*Dt;
            if (Age-Dt<Support-UE_SMALL_NUMBER)
            {
                // Preserve the nominal distance at toe-off. A cubic push starts
                // from rest and reaches the remaining distance / time at lift.
                const double Plant=T.FadeTravel*(Support-T.ReadTime)/T.FadeTime;
                const double ExitSpeed=(T.FadeTravel+P.FadePickup.ExtraTravelM-Plant)/(Target-P.PostTurnS-Support);
                auto Distance=[&](double age) {
                    const double Span=(Support+T.ReadTime)*.5;
                    const double u=FMath::Clamp((age-Support+Span)/Span,0.,1.);
                    return Plant*u*u*(3-2*u)+ExitSpeed*Span*u*u*(u-1)+ExitSpeed*FMath::Max(0.,age-Support);
                };
                Delta=P.Lean*(Distance(Age)-Distance(Age-Dt));
                P.Velocity=P.Lean*ExitSpeed;
            }
            // Carry the swept tangent through flight. Contact consumes travel.
            Sweep(I,Delta,Dt);
            if (P.Stun || P.Down || Owner!=I || Phase!=EPlay::Carry) return;
            if (Age<Support-UE_KINDA_SMALL_NUMBER || !(P.P-Start).Equals(Delta,UE_KINDA_SMALL_NUMBER))
                P.Velocity=(P.P-Start)/Dt;
        }
        else
        {
            float Now = FMath::Clamp(Age - T.ReadTime, 0.f, T.FadeTime);
            float Prev = FMath::Clamp(Age - Dt - T.ReadTime, 0.f, T.FadeTime);
            // Directional fades load into the push. Preserve the same total
            // travel and clock, and report the velocity after contact.
            auto Travel=[&](float Time) {
                const float U=Time/T.FadeTime;
                return (T.FadeTravel+P.FadePickup.ExtraTravelM)*(P.DirectionLocked ? FMath::SmoothStep(0.f,1.f,U) : U);
            };
            const V2 Before=P.P;
            Sweep(I, P.Lean * (Travel(Now)-Travel(Prev)), Dt);
            if (Dt>0 && !P.Stun && !P.Down && Owner==I && P.Hold)
                P.Velocity=(P.P-Before)/Dt;
        }
        if (P.Stun)
            return;
    }
    // Grade the first edge. A committed one-leg fade needs its actual lift
    // even at the horn. Only a post turn can use the existing rushed finish.
    const bool OneLeg=P.ScoreStyle==EScoreStyle::OneLegFade;
    if ((OneLeg || P.DirectionLocked || P.PostTurnS>0) && (C.Release || P.JumperButtonS))
    {
        if (!P.JumperButtonS) P.JumperButtonS=buttonTime();
        if (P.Hold+.0001f<ShotTarget(I) && (OneLeg || FMath::Min(Clock,Time)>Dt+.0001f)) return;
        Shoot();
        return;
    }
    // A finish the rim-attack press launched on arrival releases at once.
    if (!C.Release && P.RimPress>=0 && P.Hold < ShotLimit(I) - .0001f)
        return;
    Shoot();
}
bool FMatch::LaunchGather(int I)
{
    auto& P=A[I];
    if ((P.Finish==EFinish::Auto || P.Finish==EFinish::Power) && !MayDunk(I))
        P.Finish=EFinish::Lay;
    if ((P.Finish==EFinish::Auto || P.Finish==EFinish::Power) && !InsideSeatPlant(I,P.P))
    {
        P.Finish=EFinish::Jumper;
        return false;
    }
    // Help can arrive during the gather. Charge a long attempt only
    // when it can still launch. A closed lane releases a normal shot.
    int Planned=INDEX_NONE;
    if (DunkLimits.Enabled && P.Finish==EFinish::Power && P.PressD>SeatRadius(I))
    {
        // A paid Signature dunk plays its own long track over an open lane, at any rating.
        const int Own=P.SigMove==SigMoves::EMove::Dunk ? SigLongDunk(I) : -1;
        if (P.Fuel>=T.DunkCost && Own>=0) Planned=Own;
        else if (LongDunkLane(I) && P.Fuel>=T.DunkCost) Planned=PickLongDunk(I,DunkRolls);
        // A closed long lane in the paint still finishes at the rim, never a pull-up.
        if (Planned<0)
            P.Finish=P.PressD<=DunkLimits.RimAttackM ? EFinish::Lay : EFinish::Jumper;
        else Spend(I,T.DunkCost);
    }
    if (P.Finish == EFinish::Auto || P.Finish == EFinish::Power)
    {
        const auto Sig=P.SigMove;
        const FName SigId=P.SigId;
        P.Cancel();
        P.SigMove=Sig;
        P.SigId=SigId;
        Launch(I,Planned);
        if (Phase==EPlay::Dunk && Planned>=0) SetDunkEntry();
        return Phase==EPlay::Dunk;
    }
    return false;
}
void FMatch::StartLay(int I,FName Clip,bool Chained)
{
    auto& P=A[I];
    P.Hold=0;
    P.Post.Style=FPostState::EStyle::Base;
    P.LobLay=false;
    // A queued link can lose its approach between input and gather.
    if (Clip=="OB_Euro_Step" || P.MidDrive==EMidDrive::Euro)
    {
        if (!DownhillEuro(I))
        {
            if (P.MidDrive==EMidDrive::Euro) P.MidDrive=EMidDrive::Contact;
            Clip="OB_Finger_Roll";
        }
        else P.RunIn=P.Velocity;
    }
    P.Lay=UE_SMALL_NUMBER;
    P.MoveClip=Clip;
    P.Committed=true;
    P.Lean=(Rim(Team)-P.P).GetSafeNormal();
    const V2 Attack=P.Lean*(Team ? -1. : 1.);
    const double Angle=FMath::RadiansToDegrees(FMath::Atan2(Attack.Y,Attack.X));
    P.LayLeft=Angle>.01;
    // A21's contested layup take, latched once per lay from the shared openness read. It persists
    // through the release tail and resets on the next StartLay or a dead ball (FMatch::Change).
    P.LayContest=ContestedLayup::ETake::Base;
    {
        const auto Open=ShotOpenness::Read(*this,I,P.P,EFinish::Lay);
        if (Open.Defender>=0)
        {
            const auto& Q=A[Open.Defender];
            // Ball hand side across the lean (Right=(Y,-X) as in UltimateFinish), positive toward it.
            const V2 BallSide=P.LayLeft ? V2(-P.Lean.Y,P.Lean.X) : V2(P.Lean.Y,-P.Lean.X);
            const double SideM=(Q.P-P.P)|BallSide;
            const double HeightM=Data[Open.Defender].InchesOver(Data[I])*CourtHeight::InchM+
                Height(Open.Defender)-Height(I);
            P.LayContest=ContestedLayup::Pick(Open.Top,SideM,HeightM);
            // A21 / QA Batcher marker: the latched read, matched to RimStride's LAY_CONTEST.
            static const bool LayAudit=FParse::Param(FCommandLine::Get(),TEXT("ArmAudit"));
            if (LayAudit)
                CourtReport::Write(FString::Printf(TEXT("LAY_LATCH actor=%d live=%.3f c=%.2f defender=%d side=%.2f height=%.2f take=%d"),
                    I,Live,Open.Top,Open.Defender,SideM,HeightM,int(P.LayContest)));
        }
    }
    const double Range=(Rim(Team)-P.P).Size();
    P.LayTake=P.MidDrive==EMidDrive::None ? OffenseView::LayTake(Clip,Angle,Range,P.RunIn.Size(),FinishHistory,LayVisualRolls) : Clip;
    if ((Harness && FParse::Param(FCommandLine::Get(),TEXT("ArmAudit"))) || OffenseView::LayFilmProof())
        COURT_REPORT(TEXT("LAY_PICK seed=%d live=%.3f actor=%d profile=%s previous=%s take=%s angle=%.2f range=%.3f speed=%.3f left=%d contest=%d"),
            int32(Audit.Seed),Live,I,*Clip.ToString(),*LastLayTake.ToString(),*P.LayTake.ToString(),
            Angle,Range,P.RunIn.Size(),int(P.LayLeft),int(P.LayContest));
    LastLayTake=P.LayTake;
    FinishHistory.Record(OffenseView::DriveHost(P));
    P.Left=P.LayLeft;
    P.TravelM=FMath::Clamp(float(Range)-.6f,0.f,Clip=="OB_Euro_Step" ? DunkLimits.EuroTravelM : T.LayTravel);
    P.LeadM=LeadDistance(P.MidDrive,float(Range));
    P.LeadTurbo=false;
    P.LeadLaunchAge=P.LeadM>0 ? ForecastLaunchAge(I) : -1.f;
    P.LeadS=LeadSeconds(I,P.MidDrive,float(Range),&P.LeadTurbo);
    if (P.LeadTurbo && P.LeadLaunchAge==0) P.LaunchAt=Live;
    const auto& Profile=MoveTiming(Clip);
    P.LayButton=-1;
    const float Spread=LayTiming.Spread(ZoneRating(I,0,0,true));
    P.LayElapsed=0;
    // The direct spin has its own planted pickup and pivot before release.
    // Compressing it like a stock reverse lifts the hand before the live
    // return and removes the braking interval used by SpinSupport.
    const bool SpinPlant=P.ScoreStyle==EScoreStyle::SpinLayup && P.LeadS<=0;
    constexpr float SpinReleaseS=.62f;
    P.LaySpan=LayTiming.Span(Profile.LayTime)+P.LeadS;
    if (SpinPlant) P.LaySpan=FMath::Max(P.LaySpan,SpinReleaseS);
    if (P.MidDrive==EMidDrive::None && Clip!="OB_Euro_Step")
        P.TravelM=HoopsAI::LayTravel(*this,I,P.RunIn,Range,P.LaySpan);
    P.GroundRate=FMath::Max(Profile.LayTime/(P.LaySpan-P.LeadS),float(P.RunIn.Size())*Profile.LayTime/FMath::Max(.01f,P.TravelM));
    // A very late catch or a crowded drive can leave less space than
    // the normal gather. Spend that space on a loaded plant rather than
    // compressing both steps into a single frame. The meter is unchanged.
    if (P.LeadS<=0 && !HumanControlled(I) && !Basics && Profile.Root.IsEmpty() &&
        P.RunIn.Size()>T.DriveSpeed && P.TravelM>.001f && Profile.LaneOpenS>0)
    {
        const float Plant=FMath::Min(T.PlantTime,float(1.75*P.TravelM/P.RunIn.Size()));
        if (Plant>0) P.GroundRate=FMath::Min(P.GroundRate,FMath::Max(Profile.LayTime/(P.LaySpan-P.LeadS),Profile.LaneOpenS/Plant));
    }
    if (P.LeadS>0)
    {
        // Reserve exactly LeadM / speed for the approach, including the
        // opening support. The meter follows this approach and the actual lift.
        const float Early=Profile.SellS>0 ? Profile.SellS*.5f : Profile.LaneOpenS*.25f;
        const bool Ramp=!HumanControlled(I) && !Basics;
        const float Entry=Ramp ? float(PushSpeed(I,FMath::Max(0.,P.RunIn|P.Lean),
            Speed(I,P.LeadTurbo),P.LeadS,P.LeadTurbo)) : FMath::Max(float(P.RunIn.Size()),P.LeadM/P.LeadS);
        P.GroundRate=FMath::Max((Profile.LayTime-Early)*Entry/P.TravelM,
            Profile.LayTime/(P.LaySpan-P.LeadS));
        P.LeadS=FMath::Max(UE_SMALL_NUMBER,(Ramp ? P.LeadS : P.LeadM/Entry)-Early/P.GroundRate);

        // Choose the free shoulder before the cut. This is a requested
        // path, still swept against every defender on every grounded tick.
        P.CutAtM=P.CutSideM=0;
        const V2 Right(-P.Lean.Y,P.Lean.X);
        for (int J:Opponents(I))
        {
            const V2 Gap=A[J].P-P.P;
            const double Along=Gap|P.Lean, Side=Gap|Right;
            if (A[J].Down || Along<=0 || Along>=P.LeadM+P.TravelM ||
                FMath::Abs(Side)>=T.Gap || (P.CutAtM>0 && Along>=P.CutAtM)) continue;
            P.CutAtM=float(Along);
            P.CutSideM=(Side>0 || (Side==0 && P.LayLeft) ? -1.f : 1.f)*
                (T.Gap-float(FMath::Abs(Side))+.1f*P.TravelM);
        }
    }
    if (Clip=="OB_Euro_Step" && P.TravelM>0)
    {
        // The release is the apex. Reserve the same free-flight time as
        // the descent, spending excess time on the two grounded supports.
        // Preserve the paid approach end and the inverse chain clock.
        const float End=P.LeadS>0 ? P.LeadEnd(Profile) : 0.f;
        const float Early=(End-P.LeadS)*P.GroundRate;
        const float Ground=P.LaySpan-End-FHooper::LayLandingS(P.LaySpan);
        if (Ground>0)
        {
            float Rate=(Profile.LaneOpenS-Early)/Ground;
            if (End>0) Rate=FMath::Max(Rate,Early/(End-UE_SMALL_NUMBER));
            P.GroundRate=FMath::Min(P.GroundRate,Rate);
            if (End>0) P.LeadS=FMath::Max(UE_SMALL_NUMBER,End-Early/P.GroundRate);
        }
    }
    else if (!SpinPlant)
    {
        // A quicker plant brings the release forward. Keep airborne frames at
        // native speed and include only the actual run-in on the meter.
        const float Lift=P.LeadS+Profile.LaneOpenS/P.GroundRate;
        P.LaySpan=FMath::Min(P.LaySpan,Lift+(Profile.LayTime-Profile.LaneOpenS));
    }
    P.LayAim=FMath::Clamp(P.LaySpan*LayTiming.Peak+LayRolls.FRandRange(-Spread,Spread),0.f,P.LaySpan);
    if (P.LeadS>0 && (Harness || OffenseView::LayFilmProof()))
        COURT_REPORT(TEXT("MID_DRIVE seed=%d live=%.3f actor=%d route=%d range=%.3f clip=%s lead=%.3f travel=%.3f span=%.3f"),
                int(Audit.Seed),Live,I,int(P.MidDrive),Range,*Clip.ToString(),P.LeadS,P.TravelM,P.LaySpan);
    BeginHandle(I,Chained);
    Event(TEXT("LAYUP"),I);
}

bool FMatch::Wide(int I,float Ahead) const
{
    const auto& P=A[I];
    const auto& Profile=MoveTiming(P.MoveClip);
    const float Age=P.CrossAge+Ahead;
    return !P.CurtainChain && P.CrossAge && P.Repeat && !P.Read.Finish && Age>=Profile.RepeatExposureSStart-UE_KINDA_SMALL_NUMBER &&
        Age<=FMath::Lerp(Profile.RepeatExposureSStart,Profile.RepeatExposureSEnd,PokeMultiplier(I)*DribbleRead::ExposureScale(*this,I))+UE_KINDA_SMALL_NUMBER;
}

bool FMatch::Window(int I,float Ahead) const
{
    const auto& P=A[I];
    if (I!=Owner || P.CurtainChain) return false;
    if (Phase==EPlay::Tell)
    {
        if (ProtectedTell()) return false;
        return Elapsed+Ahead>=Data[I].UltimatePokeStartS-UE_KINDA_SMALL_NUMBER &&
               Elapsed+Ahead<=Data[I].UltimatePokeEndS+UE_KINDA_SMALL_NUMBER;
    }
    const auto& Profile=MoveTiming(P.MoveClip);
    const float Age=P.CrossAge+Ahead;
    // A receiver can be stripped during the gather. Once the ball is
    // secured at the hip, a poke cannot arrive in time. The forecast and
    // actual contact must use the same end of that window.
    const bool CatchOpen=P.Exposed>Ahead &&
        (!ThreatState.Holding() || P.Caught+Ahead<ThreatRules.SettleS);
    return Phase==EPlay::Carry && !P.Committed &&
        (CatchOpen || Wide(I,Ahead) || DribbleRead::PlainOpen(*this,I,Ahead) ||
         (P.CrossAge && !P.Repeat && !P.Read.Finish && Age>=Profile.FirstExposureSStart-UE_KINDA_SMALL_NUMBER &&
          Age<=FMath::Lerp(Profile.FirstExposureSStart,Profile.FirstExposureSEnd,PokeMultiplier(I)*DribbleRead::ExposureScale(*this,I))+UE_KINDA_SMALL_NUMBER));
}

bool FMatch::CanPoke(int I,V2 At,float Ahead,bool Rush) const
{
    const auto& P=A[I];
    const auto& H=A[Owner];
    if (TeamOf(I)==Team || H.CurtainChain || H.Air || H.Committed || H.Shield ||
        (Rush ? Phase!=EPlay::Carry : !Window(Owner,Ahead))) return false;
    // A frontal reach can play either hand. A flank reach must be
    // on the exposed side. Keep authored tells and gathers intact.
    if (Phase==EPlay::Carry && (Dribbling || H.CrossAge) &&
        CarryBounce::Shielded(H.Left,H.Face^(P.P-At).GetSafeNormal())) return false;
    const bool Big=Wide(Owner,Ahead);
    // The exposed tell pocket is predictable. For a moving dribble,
    // let the defender try and judge the actual ball at contact.
    if (Ahead<=0 || Phase==EPlay::Tell)
    {
        const V2 Pocket=Ahead>0 ? Bound(At+H.Face*.8) : Ball;
        if (!StealSkills::InReach(*this,I,Pocket,Big)) return false;
    }
    const float Reach=Rush ? StealSkills::Rules().ArrivalM : Phase==EPlay::Tell ? StealSkills::Rules().TellM :
        Big ? T.RepeatPokeRangeM : T.StealRange;
    return V2::Distance(P.P,At)<=Reach*(1.f+SeatRules[I].StealPower) &&
        (P.Face | (At-P.P).GetSafeNormal()) >=
        (Big ? FMath::Cos(FMath::DegreesToRadians(T.RepeatPokeHalfAngleDeg)) : T.Cone);
}

void FMatch::CrossMove(int I, float Dt)
{
    auto &P = A[I];
    const V2 Start=P.P;
    if (P.Extra)
    {
        const float Part=FMath::Min(P.Extra,Dt);
        Sweep(I, P.Stride * (T.BonusStepM * Part / T.BonusStepS), Dt);
        if (P.DrivingCross && !P.Stun && Part>UE_SMALL_NUMBER) P.Velocity=(P.P-Start)/Part;
        P.Extra = FMath::Max(0.f, P.Extra - Dt);
        if (!P.Extra) P.DrivingCross=false;
        return;
    }
    const auto& Profile=MoveTiming(P.MoveClip);
    V2 stride=HandleDelta(P,P.CrossAge,P.CrossAge+Dt);
    if(Split.I==I && Split.Stage==1)
    {
        // Weight transfer remains over the supporting leg until the returning ball is reachable.
        const V2 side=V2(-P.Face.Y,P.Face.X)*(Split.Left?-1.:1.);
        const double H=CourtHeight::Metres(Data[I].CourtInches());
        const V2 offset=Ball-P.P;
        // Keep tangential footwork. Only resist increasing extension at the edge of support.
        const V2 arm=offset-P.Face*(.135*H)-side*(.14*H);
        const V2 outward=arm.GetSafeNormal();
        const V2 impulse=FreeBeat.V*(!FreeBeat.Rising && FreeBeat.T>FreeBeat.Floor?.9:1.);
        const double separating=(impulse*Dt-stride)|outward;
        if(separating>0)
            stride+=outward*(separating*FMath::SmoothStep(.185*H,.255*H,arm.Size()));
    }
    Sweep(I,stride,Dt);
    if (P.Stun)
        return;
    if (!P.Read.Finish && RollHandle(I,P.CrossAge,P.CrossAge+Dt)) return;
    TrackRead(I,P.CrossAge,P.CrossAge+Dt);
    // Use actual travel after contact, including a complete stop against
    // a defender. The free motor reads this velocity on the very next tick.
    if (P.DrivingCross && Dt>0) P.Velocity=(P.P-Start)/Dt;
    P.CrossAge += Dt;
    if (P.Link.Queued) return;
    if (P.CrossAge>Profile.ChainCancelEndS+UE_KINDA_SMALL_NUMBER) P.CurtainChain=false;
    // An unreturned stick crossover exits its double-crossover take at the mid apex.
    const bool Single=P.StickCross==1 && !P.DoubleSide && SigMoves::StickTake(P.MoveClip);
    if (P.CrossAge + .0001f < (Single ? Profile.ChainCancelEndS : Profile.BreakResolveS))
        return;
    if (P.Post.Style==FPostState::EStyle::Baseline || P.Post.Style==FPostState::EStyle::Middle)
        P.Post.Style=FPostState::EStyle::Base;
    P.CrossExitAt = Live;
    P.CrossAge = 0;
    P.Link={};
    P.CurtainChain=false;
    P.MoveClip=NAME_None;
    if (P.Read.Won) P.Extra=T.BonusStepS;
    else P.DrivingCross=false;
}
V2 FMatch::Lead(const FHooper &Q) const
{
    if (Q.Route==ERoute::PostSeal && Q.RouteTime>0 && Q.Velocity.Size()<.6)
        return PassBoundary::Target(*this,Q.P);
    return PassBoundary::Target(*this,Q.P + (Q.Velocity * T.SharedReference.PassLeadS).GetClampedToMaxSize(T.SharedReference.PassLeadCapM));
}
const TArray<float>& FMatch::PickWindows(bool Lob,bool Bounce,bool Jump) const
{
    auto& S = T.SharedReference;
    return Bounce ? S.PassBounce : Lob ? (Jump ? S.PassJumpLob : S.PassLob) : S.PassChest;
}
void FMatch::BeginPass(int I, bool Lob, V2 Aim, int Requested, bool PlainLob, bool Jump, bool Overhead)
{
    LayLob=MissedLob=Underthrown=false;
    JumpFlight=Jump;
    PassReceiver=JumpFlight ? Requested : Lob && !PlainLob ?
        (IsTeammate(I,Requested) && CanReceive(Requested) ? Requested : AlleyOopTarget(I,Aim)) : PassChoice(I,Aim,Requested);
    if (PassReceiver<0) { A[I].Throw={}; return; }
    if (Lob && !PlainLob)
    {
        if (StartAlleyOop(I,Aim,PassReceiver)) return;
        Lob=false; // Keep the selected outlet and use the exact A-pass path below.
    }
    auto &P = A[I];
    auto &Q = A[PassReceiver];
    // The passer may have turned since the read. Cancel the entry if
    // the defender has come around the seal before release.
    if (!Jump && !Lob && !Ultimate && HoopsAI::WaitForSeal(*this,I,PassReceiver))
    {
        P.Throw={};
        PassReceiver=INDEX_NONE;
        return;
    }
    if (Q.Route==ERoute::PostSeal && Q.RouteTime>0)
        Q.RouteTime=FMath::Max(Q.RouteTime,1.2f);
    P.LastCross = -100;
    P.Exposed = 0;
    Goal = Lead(Q);
    // A runner cannot stop on the usual short lead when the throw takes
    // longer than her braking step. Lead only the unavoidable travel and
    // leave the normal release, pressure scatter and lane checks intact.
    if (HumanControlled(I) && !Lob && !Ultimate && !Jump)
    {
        const double Speed=Q.Velocity.Size();
        const double Flight=V2::Distance(P.P,Goal)/DeliverySpeed(I,Goal,false,false);
        const double LeadM=HoopsAI::AdvanceM(*this,PassReceiver,Speed,0.,Flight,false)-.5*T.Pass.CatchReachM;
        if (LeadM>V2::Distance(Q.P,Goal))
            Goal=PassBoundary::Target(*this,Q.P+Q.Velocity.GetSafeNormal()*LeadM);
    }
    ReleaseLane=ReadRelease(I,Goal,Overhead,Jump && HighOutlet); // Capture lockdown while still carrying.
    ReleaseLane.ToSeal=Q.Route==ERoute::PostSeal && Q.RouteTime>0;
    if (Jump && HighOutlet) ReleaseLane.Lift=FPassRelease::OverheadLift;
    Origin=Ball=ReleaseLane.Hand;
    Phase=EPlay::Pass;
    Elapsed = 0;
    Last = I;
    Passer = -1;
    LobFlight=Lob;
    ScreenFlight=ScreenPassBonus(*this,PassReceiver,Lob);
    PassRate=DeliverySpeed(I,Goal,Lob,ScreenFlight);
    BounceFlight=!Overhead && !Lob && IsBouncePass(I,Goal);
    if (Jump && P.Throw.GearPass)
    {
        PassRate*=1.f+FMath::Max(0.f,SeatRules[I].PassPower);
        ++SeatEvents[I].Pass;
    }
    if (ProtectedPass(I))
    {
        PassRate*=1.f+SeatRules[I].ScreenPassBonus;
        ReleaseLane.ErrorChance=0;
    }
    if (ReleaseLane.ErrorChance>0 && PassRolls.FRand()<ReleaseLane.ErrorChance)
    {
        // Keep the same two placement draws and the same AI pressure price.
        const float Severity=PassRolls.FRand();
        const V2 Scatter=(Goal-Origin).GetSafeNormal().GetRotated(PassRolls.FRandRange(-180.f,180.f));
        // A lob gives the receiver time to run down small errors. A
        // rushed jump throw can sail beyond that adjustment, especially
        // across court. Use the existing miss draw, never a second roll.
        double Spread=1.;
        if (Jump && HighOutlet && ReleaseLane.ErrorChance>.15f)
        {
            const double Weak=FMath::Clamp((90.-Data[I].Ratings().Accuracy)/55.,0.,1.);
            const double Span=FMath::Clamp(V2::Distance(Goal,Origin)/6.,.5,1.5);
            Spread+=(.55+1.35*Weak)*Span;
        }
        const V2 Aim=PassBoundary::PressureTarget(*this,Goal,Scatter*Spread,Severity);
        ReleaseLane.Error=Aim-Goal;
        Goal=Aim;
    }
    Z=T.PassHeight+ReleaseLane.Lift+(JumpFlight ? JumpReleaseLift : 0.f);
    if (Data[I].SkillKit()=="Skill_Cut_Thread") P.Buff=0;
    Duration = FMath::Max(T.SharedReference.PassMinFlightS, float(V2::Distance(Origin, Goal)) / PassRate);
    Oop = false;
    P.Pose = Lob || Overhead ? "Pass_Lob" : BounceFlight ? "Pass_Bounce" : "Pass_Chest";
    P.PoseTime = T.Recovery;
    Q.Route = ERoute::Space;
    Q.RouteTime = 0;
    Event(Lob ? TEXT("LOB") : BounceFlight ? TEXT("BOUNCE") : TEXT("CHEST"), I);
    PassBoundary::Throw(*this,I,PassReceiver,Origin,Goal,Lob ? TEXT("lob") : BounceFlight ? TEXT("bounce") : TEXT("chest"));
    // The first sweep may intercept before the next observation.
    ReportFramePass(I,TEXT("throw"));
    if (Harness) Audit.ReportPass(*this);
}
// Sample only the seat that owns this catch. A solo seat follows possession
// on the next hardware poll, which can be several simulation slices away.
bool FMatch::StartCatchFinish(int I,const FCommands* Direct,float Dt)
{
    if (I!=PassReceiver || !IsTeammate(I,Passer) || !A[I].Free()) return false;
    int Driver=I;
    if (LocalTeams || Basics)
    {
        if (Cpu[I])
        {
            if (!LocalTeams) return false;
            Driver=-1;
            for (int J:TeamPlayers(Team))
                if (!Cpu[J])
                {
                    if (Driver>=0) return false; // Co-op never takes an unowned third player.
                    Driver=J;
                }
            if (Driver<0) return false;
        }
        Direct=&Script[Driver];
    }
    else if (I!=Selected || Team!=Human) return false;
    if (!Direct || !Direct->ShootHeld || Direct->Release) return false;

    FCommands Shot;
    Shot.Shoot=true;
    Shot.Move=Direct->Move;
    Shot.Turbo=Direct->Turbo;
    Shot.SigHeld=Direct->SigHeld;
    if (Driver!=I)
    {
        Cpu[Driver]=true;
        Cpu[I]=false;
        Script[I]=Shot;
        Script[I].Shoot=false;
        Script[I].ShootHeld=true;
        Script[Driver]={};
    }
    ThreatState={};
    A[I].RimPress=0;
    HandleShot(I,Shot,Dt,true);
    return true;
}

void FMatch::PassFlight(float U, float Dt, const FCommands* Direct)
{
    const bool Lob=LobFlight, Bounce=BounceFlight;
    const bool Protected=ProtectedPass(Owner);
    float Start = FMath::Max(0.f, (Elapsed - Dt) / Duration);
    if (LayLob && LayFeed.RimFeed())
    {
        auto& Runner=A[PassReceiver];
        const V2 Next=LayFeed.Root(LayFeed.RunStart,Runner.P,U,LayFeed.PlantS);
        const V2 Delta=Next-Runner.P;
        MoveBy(PassReceiver,Delta,Delta.Size());
        Runner.Face=(LayFeed.Hoop-Runner.P).GetSafeNormal();
    }
    Ball = FMath::Lerp(Origin, Goal, U);
    auto BallHeight=[&](float Fraction)
    {
        if (LayLob && LayFeed.RimFeed()) return float(LayFeed.Projectile(Fraction).Z);
        const float BaseZ=Lob && !Underthrown ? T.PassHeight + 1.7f*FMath::Sin(PI*Fraction) :
            Bounce ? .12f+(T.PassHeight-.12f)*FMath::Abs(Fraction-.6f)/(Fraction<.6f ? .6f : .4f) : T.PassHeight;
        return BaseZ+ReleaseLane.Arc(Fraction)+(ReleaseLane.Lift+(JumpFlight ? JumpReleaseLift : 0.f))*FMath::Max(0.f,1-Fraction/(Bounce ? .6f : 1.f));
    };
    Z=BallHeight(U);
    const double LengthM=V2::Distance(Origin,Goal);
    // Sweep both the runner and the ball through this tick. Use the same
    // flight fraction for both teams so an earlier tip always wins.
    auto FirstContact=[&](const FHooper& Q,double Reach,double Low,double High,V2& To)
    {
        const double L=FMath::Max(double(Start),Low), H=FMath::Min(double(U),High);
        if (H<L) return 2.;
        const V2 V=(Q.P-Q.Prev)*(Duration/Dt), D=Goal-Origin-V, Offset=Origin-Q.Prev+V*Start;
        const double Den=FMath::Max(1.e-9,D.SizeSquared()), Mid=-(Offset|D)/Den;
        const double Inside=Reach*Reach-(Offset+D*Mid).SizeSquared();
        if (Inside<0) return 2.;
        const double At=FMath::Max(L,Mid-sqrt(Inside/Den));
        To=Offset+D*At;
        if (At>H || To.Size()>Reach+.0001) return 2.;
        if (!ReleaseLane.Error.IsNearlyZero() && Bound(Origin+(Goal-Origin)*At)!=Origin+(Goal-Origin)*At)
            return 2.;
        return At;
    };
    double CatchAt=2.;
    if (U>Start && PassReceive::Manual(*this))
    {
        V2 To;
        CatchAt=FirstContact(A[PassReceiver],PassReceive::Reach(*this),PassReceive::Opens(*this),1.,To);
        if (CatchAt<=1. && BallHeight(float(CatchAt))>2.2f) CatchAt=2.;
        // At the very end a runner can stretch one more ball radius for
        // a clean throw. Never move that last chance ahead of a defender.
        if (CatchAt>1. && U>=.9999f && ReleaseLane.Error.IsNearlyZero() &&
            V2::Distance(A[PassReceiver].P,Ball)<=PassReceive::Reach(*this)+PassReceive::BallRadiusM)
            CatchAt=U;
    }
    V2 ContactNormal{};
    double Best = 2, Gap = 100;
    int Win = -1;
    bool Tip = false;
    for (int J : TeamPlayers(1-Team))
    {
        if (Protected || SeatRules[Owner].UninterceptablePass) break;
        auto &Q = A[J];
        const auto [Eligible,Jump,Swipe,ActiveHand]=ReadPassHand(Q);
        if (!Eligible) continue;
        float Earliest=ReleaseLane.Earliest(J,StealRating(J),ActiveHand,Duration);
        Earliest=ReleaseLane.StandingWindow(Data[Owner].CourtInches(),Data[J].CourtInches(),Jump,Earliest);
        if (JumpFlight && HighOutlet) Earliest=ReleaseLane.OutletWindow(Jump,Earliest);
        const double Reach=ReleaseLane.Radius(J,PickReach(Owner,J,Swipe),ActiveHand,Jump || Swipe || Q.Reach>0);
        // Start the existing interception take before the catch when the lane
        // is reachable. No teleport or extra reach: steering still owns feet.
        if (!ReleaseLane.Close(J) && Q.Free() && LengthM>0)
        {
            const V2 Dir=(Goal-Origin)/LengthM;
            const double Along=(Q.P-Ball)|Dir;
            const double ETA=Along*Duration/LengthM;
            if (ETA>0 && ETA<.16 && Along<V2::Distance(Ball,Goal) &&
                FMath::Abs((Q.P-Ball)^Dir)<=Reach && Facing(Q,Ball))
            {
                Q.Pose="Pass_Intercept";
                Q.PoseTime=T.Recovery+float(ETA);
            }
        }
        auto SweepWindow = [&](double Low, double High) {
            Low=FMath::Max(Low,double(Earliest));
            V2 To;
            const double At=FirstContact(Q,Reach,Low,High,To);
            if (At>1. || At>CatchAt || (Q.Face | To.GetSafeNormal()) < T.Cone)
                return;
            // A slide only contests the early part of its travel. Keep close tips
            // live and leave the lane open to other defenders on a failed draw.
            const bool IsTip=Swipe || (ReleaseLane.TipOnly(J,At*LengthM));
            if (At < Best || (At == Best && To.Size() < Gap))
            {
                Best = At;
                Gap = To.Size();
                Win = J;
                ContactNormal=To.GetSafeNormal();
                Tip=IsTip;
            }
        };
        // A short RT+A throw never clears chest height. Use the same
        // live reach, steal rating, facing and contact windows as a flat pass.
        const auto& Windows = PickWindows(Lob && !Underthrown,Bounce,Jump);
        for (int K=0; K<Windows.Num(); K+=2)
            SweepWindow(Windows[K],Windows[K+1]);
    }
    if (Win >= 0)
    {
        ReportFramePass(Owner,Tip ? TEXT("tip") : TEXT("pick"),Win);
        PickU = Best;
        Ball = FMath::Lerp(Origin, Goal, Best);
        Z=BallHeight(float(Best));
        Break(Owner);
        A[Win].Pose = Tip ? "Swipe" : "Pass_Intercept";
        A[Win].PoseTime = T.Recovery;
        A[Win].Swipe = 0;
        if (Tip)
        {
            A[Win].PassHandS=FPassRelease::TipPoseS;
            SpillPass(Win,ContactNormal,true);
        }
        else
        {
            ++A[Owner].Turnovers;
            Award(Win, Stop, T.StopAward);
            Gain(Win);
            if(Passives && Data[Win].SkillKit()=="Skill_Cut_Thread") A[Win].Buff=2;
        }
        // SWIPE is a credited steal. A tip is still a live, unclaimed ball.
        Event(Tip ? TEXT("PASS TIP") : TEXT("INTERCEPT"), Win, true);
        return;
    }
    const bool Errant=!ReleaseLane.Error.IsNearlyZero();
    const bool Met=CatchAt<=1.;
    if (!Met && Errant && Ball!=Bound(Ball))
    {
        ReportFramePass(Owner,TEXT("out"));
        ++A[Owner].Turnovers;
        Break(Owner);
        Event(TEXT("OUT OF BOUNDS"),Owner);
        Restart(1-Team,true);
        return;
    }
    if (Met || U >= .9999f)
    {
        const int J=Protected || Met || JumpFlight ? PassReceiver : PassChoice(Owner,{},PassReceiver);
        if (!Protected && !Met && (MissedLob || !CanReceive(J) || PlacementError(Owner,V2::Distance(A[J].P,Goal),Lob) > T.Pass.CatchReachM))
        {
            ReportFramePass(Owner,TEXT("miss"));
            if ((MissedLob || Errant) && CanReceive(J)) { A[J].Pose="Pass_Intercept"; A[J].PoseTime=T.Recovery; }
            SpillPass(Owner,{},false);
            Event(TEXT("MISSED CATCH"), Owner);
            return;
        }
        CompleteScreenPass(Owner);
        ReportFramePass(Owner,TEXT("catch"));
        const bool FinishLob=LayLob && J==PassReceiver && InCatchRange(A[J].P) && A[J].Free();
        LayLob=false;
        Gain(J);
        if (Met)
        {
            // On the first owned sample, give the two-hand take a pocket
            // in front of the chest even if there was no approach frame.
            Ball=A[J].P+A[J].Face*PassReceive::PocketM;
            Z=T.PassHeight;
        }
        if (FinishLob)
        {
            ThreatState={};
            auto& Cutter=A[J];
            Cutter.PressD=V2::Distance(Cutter.P,Rim(Team));
            Cutter.Finish=EFinish::Lay;
            // Join the raised hand in flight instead of replaying a ground gather.
            Cutter.RunIn={};
            const FName Take=Cutter.P.Y>Rim(Team).Y ? "Layup_R" : "Layup_L";
            StartLay(J,Take,false);
            Cutter.LobLay=true;
            Cutter.LayTake=Take;
            const auto& Timing=MoveTiming(Take);
            Cutter.Lay=FMath::Lerp(Timing.LaneOpenS,Timing.LayTime,.55f);
            Cutter.LayElapsed=FMath::Lerp(Timing.LaneOpenS/Cutter.GroundRate,Cutter.LaySpan,.55f);
            Cutter.Left=Cutter.LayLeft=Take=="Layup_L";
            Cutter.LayButton=Cutter.LayAim;
            Ball=V2(LayFeed.Catch);
            Z=LayFeed.Catch.Z;
            return;
        }
        if (StartCatchFinish(J,Direct,Dt)) return;
        if (Errant && !Met)
        {
            A[J].Pose="Pass_Intercept";
            A[J].PoseTime=T.Recovery;
            A[J].Lock=FMath::Max(A[J].Lock,T.Recovery*.5f);
        }
    }
}

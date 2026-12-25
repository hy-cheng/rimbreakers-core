#include "DunkFlight.h"
#include "FirstStep.h"
#include "TrioPlay.h"
#include "AICourt.h"
#include "AITravel.h"
#include "AIShotTiming.h"
#include "FrameMods.h"
#include "CourtReport.h"
#include "DriveSpace.h"
#include "RimProtection.h"

// A locked finish still draws a vertical challenge. Choose one reachable
// teammate from the announced rim and our own rotation, never the hidden roll.
int FMatch::UltimateChallenger() const
{
    const auto& M=*this;
    const V2 Rim=M.Rim(M.Team);
    const float Left=M.Duration-M.Elapsed;
    if (Left<.1f || M.PosterLocked) return -1;
    int Best=-1;
    bool HaveSpecialist=false;
    double Cost=1.e6;
    for (int J : M.Opponents(M.Owner))
    {
        const auto& Q=M.A[J];
        const double Range=V2::Distance(Q.P,Rim);
        if (Q.Air && Range<=M.PosterReachM+1.) return -1;
        if (!Q.Free() || !Q.FinishClip.IsNone() || !HoopsAI::CanChallenge(M,J) ||
            (M.LocalTeams ? !M.Cpu[J] : M.Selected==J)) continue;
        const bool Anchor=RimProtection::Elite(M,J);
        // A weaker shot blocker already at the basket still contests when
        // no available rim protector can reach the play.
        const bool Specialist=Anchor || M.Data[J].Block>=60 || HoopsAI::Bravado(M,J);
        if (!Specialist && (HaveSpecialist || Range>M.PosterReachM+.85)) continue;
        const double Reach=M.PosterReachM+M.Speed(J)*FMath::Max(0.f,Left-.24f);
        if (Range>FMath::Min(Anchor ? 4.5 : 3.,Reach)) continue;
        const double Score=Range-.012*M.Data[J].Block-(Anchor ? .75 : 0.);
        if (Score<Cost || (Specialist && !HaveSpecialist))
        {
            Best=J;
            Cost=Score;
            HaveSpecialist=Specialist;
        }
    }
    return Best;
}

static bool ProtectDunk(const FMatch& M, int I, FCommands& C)
{
    const int Challenger=M.UltimateChallenger();
    const V2 Rim=M.Rim(M.Team);
    const double Gap=V2::Distance(Rim,M.A[I].P);
    if (Challenger!=I)
    {
        if (Challenger>=0 || M.PosterLocked || M.HumanControlled(I)) return false;
        // If the jump window has closed, a defender already home keeps
        // their hand up. Only chase with a second body if the rim is open.
        if (Gap<=M.PosterReachM+.85 && !M.A[I].Stun && !M.A[I].Broken)
        {
            C.Palm=true;
            return true;
        }
        if (HoopsAI::PaintRunner(M)!=I) return false;
    }
    if (Gap>M.PosterReachM+.85)
    {
        C.Move=(Rim-M.A[I].P).GetSafeNormal();
        C.Turbo=M.CanSprint(I);
        return true;
    }
    const V2 Approach=(Rim-M.A[M.Owner].P).GetSafeNormal();
    const V2 Plant=Rim-Approach*1.30;
    C.Move=((Plant-M.A[I].P)/M.T.Decision.ArrivalM).GetClampedToMaxSize(1);
    C.Palm=true;
    const auto Takeoff=DunkFlight::Path(M).Takeoff;
    if (M.Elapsed+.10f>=Takeoff)
    {
        C.Jump=true;
        C.Palm=false;
    }
    return true;
}

// Only genuine momentum can take a player outside. Normal routes, authored
// moves with the ball, and all possession rules keep the court rectangle.
void FMatch::FinishRun(int I,V2 Entry)
{
    if (HumanControlled(I) || Ultimate || Basics || Entry.IsNearlyZero()) return;
    const auto& P=A[I];
    if (Phase!=EPlay::Dunk)
    {
        const V2 In=(Rim(Team)-P.P).GetSafeNormal();
        // Carry a running layup even when it can stop inside the court.
        if ((Entry|In)<=T.DriveSpeed) return;
    }
    auto& R=Runout[I];
    R.Travel=Entry;
    R.Kind=FRunout::Finish;
}

bool FMatch::ContinueRun(int I,float Dt)
{
    auto& R=Runout[I];
    auto& P=A[I];
    if (R.Kind==FRunout::None)
    {
        // Even a short finish has a last stride. Preserve its in-court
        // velocity in flight, then brake on the loading step. It does
        // not grant the permission to cross a line that a full run earns.
        if (!P.Lock || P.LayReleaseLift<=0 || P.Velocity.IsNearlyZero() ||
            P.Air || P.Down || P.Stun || P.Broken || HumanControlled(I) || Basics ||
            (P.Pose!="Layup_L" && P.Pose!="Layup_R" && P.Pose!="Putback")) return false;
        if (P.PoseTime<=P.LayFollowSpan-FHooper::LayLandingS(P.LayFollowSpan))
            P.Velocity=Motor(I,P.Velocity,{},Dt,false);
        P.Velocity=HoopsAI::CourtVelocity(*this,I,P.Velocity.GetClampedToMaxSize(Speed(I,true)),Dt);
        P.Sprinting=false;
        MoveBy(I,P.Velocity*Dt,P.Velocity.Size()*Dt);
        return true;
    }
    if ((Owner==I && Phase==EPlay::Carry) || (!OffCourt(I) && R.Kind==FRunout::Finish &&
        (P.JumpPassAge>=0 || P.Throw.Left>0)) || (!OffCourt(I) &&
        (P.Down || P.Stun || P.Broken || HumanControlled(I))))
    {
        R={};
        return false;
    }
    if (P.Air || P.Down || (P.Landing && R.Kind!=FRunout::Finish) ||
        (Phase==EPlay::Dunk && I==DunkActor)) return false;
    if (R.Kind==FRunout::Closeout && !OffCourt(I) && Plans[I].ChaseShot &&
        (Phase==EPlay::Pass || Phase==EPlay::Carry || Phase==EPlay::Shot) && (R.Travel|(Plans[I].Target-P.P))>0 && P.Free())
        return false;
    P.Sprinting=false;
    if (R.Kind==FRunout::Return)
    {
        // The plant and the turn each take real time. Aim well inside so
        // the next live command takes over with the actual return stride.
        V2 Back=(HoopsAI::CourtTarget(*this,P.P)-P.P).GetSafeNormal();
        // Choose the open side of the inbounder on the turn itself, while
        // there is still room to build the necessary sideways velocity.
        if (Phase==EPlay::Inbound && ScoredReset && I==Actor && TeamOf(I)!=Team && !HumanControlled(I))
        {
            const V2 Way=HoopsAI::ReturnLane(*this,I,Formation[I]-P.P).GetSafeNormal();
            if ((Way|Back)>T.Cone) Back=Way;
        }
        Back=HoopsAI::ReentryLane(*this,I,Back);
        Turn(P,P.P+Back,Dt,I);
        const V2 Aim=(P.Face|Back)>T.Cone ? FootSpeed(P.Face,Back*Speed(I)) : V2::ZeroVector;
        R.Travel=Motor(I,R.Travel,Aim,Dt,false);
    }
    else
    {
        // The shot is already away. Keep horizontal travel through the
        // layup landing, then use exactly the player's normal brake.
        const bool Falling=P.Landing>0 && P.Landing>P.LandingSpan-FHooper::LayLandingS(P.LandingSpan);
        const bool Follow=P.LayReleaseLift>0 && (P.Pose=="Layup_L" || P.Pose=="Layup_R") &&
            P.PoseTime>P.LayFollowSpan-FHooper::LayLandingS(P.LayFollowSpan);
        const bool Flying=R.Kind==FRunout::Finish && (Falling || Follow);
        if (!Flying) R.Travel=Motor(I,R.Travel,{},Dt,false);
    }
    P.Velocity=R.Travel;
    MoveBy(I,R.Travel*Dt,R.Travel.Size()*Dt);
    if (R.Kind==FRunout::Return)
    {
        if (!OffCourt(I))
        {
            R.Kind=FRunout::None;
            R.Travel={};
        }
    }
    else if (R.Travel.IsNearlyZero())
    {
        if (OffCourt(I))
        {
            R.Kind=FRunout::Return;
            R.Inward=(Bound(P.P)-P.P).GetSafeNormal();
        }
        else R={};
    }
    return true;
}

void FMatch::MoveBy(int I, V2 Delta, double Cap)
{
    // Catch steps, contact slides and authored strides can bypass the motor.
    // Keep the same inset without snapping a pickup already closer to the line.
    if (ProtectCarrier(I))
    {
        const V2 At=A[I].P;
        const V2 Safe=HoopsAI::CourtTarget(*this,At+Delta);
        auto Slide=[](double From,double Limit,double& Step,double& Speed)
        {
            if (Step>0 && From+Step>Limit)
            {
                Step=FMath::Max(0.,Limit-From);
                Speed=FMath::Min(0.,Speed);
            }
            else if (Step<0 && From+Step<Limit)
            {
                Step=FMath::Min(0.,Limit-From);
                Speed=FMath::Max(0.,Speed);
            }
        };
        Slide(At.X,Safe.X,Delta.X,A[I].Velocity.X);
        Slide(At.Y,Safe.Y,Delta.Y,A[I].Velocity.Y);
    }
    const bool RunPast=Runout[I].Kind!=FRunout::None && !(Phase==EPlay::Carry && Owner==I);
    auto Limit=[&](V2 At)
    {
        const V2 Court=Bound(At);
        if (!RunPast) return Court;
        // Courtside space beyond the boundary. Never expand the playable
        // court or a ball trajectory to accommodate a runner.
        return Court+(At-Court).GetClampedToMaxSize(2.);
    };
    if (Audit.Tracking)
    {
        Audit.CheckPosition(*this, I);
        Audit.Expected[I] = Limit(Audit.Expected[I] + Delta.GetClampedToMaxSize(Cap));
    }
    const V2 Proposed = A[I].P + Delta;
    if ((Harness || Audit.CourtFilm) && LivePlay() && Proposed != Limit(Proposed))
        Audit.CourtSample(*this,I,Proposed,true);
    const V2 End=Limit(Proposed);
    if (RunPast && End!=Proposed)
    {
        const V2 Normal=(Proposed-End).GetSafeNormal();
        auto& Travel=Runout[I].Travel;
        Travel-=Normal*FMath::Max(0.,Travel|Normal);
        A[I].Velocity=Travel;
    }
    A[I].P=End;
    if (Audit.Tracking)
        Audit.CheckPosition(*this, I);
}

// Pick a legal takeoff vector once. A runner can keep travelling after
// release, so clearing the shooter at the apex alone is not sufficient.
static V2 ContestStride(const FMatch& M,int I,V2 Wanted)
{
    using namespace HoopsAI;
    const auto& H=M.A[M.Owner];
    const auto& P=M.A[I];
    const double Flight=M.T.Jump, Speed=M.T.JumpSpeed;
    if (Flight*Speed<=UE_SMALL_NUMBER) return {};
    const double Width=M.T.Gap*.8;
    const double Left=FMath::Max(0.f,H.LaySpan-H.LayElapsed);
    const bool Running=(H.Velocity|H.Lean)>M.T.DriveSpeed && !M.HumanControlled(M.Owner);
    const double Carry=FMath::Min(Flight,Left+(Running ? FHooper::LayLandingS(M.T.Jump) : 0.));
    const V2 Start=P.P-H.P;
    const V2 End=H.Velocity*Carry;
    const double Rise=Flight*.5;
    const V2 Meet=H.Velocity*FMath::Min(Rise,Carry)-Start;
    // Sweep relative motion to the landing. If already crowded, open
    // toward the free shoulder rather than crossing the runner's centre.
    auto Cost=[&](V2 Move)
    {
        const V2 Step=Move*Speed;
        const V2 At=Start+Step*Carry-End;
        const V2 Land=Start+Step*Flight-End;
        const double Clear=FMath::Min(LineGap({},Start,At),LineGap({},At,Land));
        const double Reach=Gap(Step*Rise,Meet);
        double Miss=FMath::Max(0.,FMath::Min(Width,Start.Size())-Clear)+
                    FMath::Max(0.,Width-Reach)+FMath::Max(0.,Width-Land.Size());
        for (int J:M.Teammates(I))
        {
            const V2 Other=M.A[J].P-P.P;
            Miss+=FMath::Max(0.,FMath::Min(Width,Other.Size())-LineGap(Other,{},Step*Flight));
        }
        return 8*Miss+FMath::Max(0.,Reach-M.T.HandRange)+.1*Gap(Wanted,Move);
    };
    V2 Best=Wanted;
    double Loss=Cost(Best);
    if (Loss<=UE_SMALL_NUMBER) return Best;
    auto Try=[&](V2 Move)
    {
        const double Score=Cost(Move);
        if (Score<Loss) { Best=Move; Loss=Score; }
    };
    Try({});
    const V2 Along=H.Velocity.IsNearlyZero() ? Unit(M.Rim(M.Team)-H.P) : Unit(H.Velocity);
    const V2 Side=Across(Along);
    for (double Sign:{-1.,1.})
    {
        const V2 Shoulder=Side*(Sign*M.T.Gap);
        Try(((Meet+Shoulder)/(Speed*Rise)).GetClampedToMaxSize(1));
        Try(Unit(Along+Side*Sign));
        Try(Side*Sign);
    }
    return Best;
}

FCommands FMatch::Steer(int I, float Dt)
{
    using namespace HoopsAI;
    auto &P = A[I];
    auto &Plan = Plans[I];
    FCommands C;
    if (I == Selected && !Basics)
        return C;
    if (OffCourt(I) || (I==Owner && Phase==EPlay::Carry && Plan.PlantJumper &&
        Plan.Id==Id && Plan.Owner==I && P.Free())) return C;
    if (I == Owner && !P.Hold)
        Audit.JumperAim = 0;
    Plan.Target = HoopsAI::CourtTarget(*this, Plan.Target);
    const bool Safety = Audit.Trio.Id == Id && Audit.Trio.Safety == I;
    const bool Returning=Audit.Trio.Id==Id && Audit.Trio.PaintRunner==I && TeamOf(I)!=Team &&
        P.Free() && !P.Landing && !P.Stun && !P.Broken && !P.Sealed && !PosterLocked &&
        !HumanControlled(I) && Gap(P.P,Rim(Team))>PosterReachM+.85;
    auto ChaseRim=[&]()
    {
        FCommands Run;
        Run.Move=Unit(Rim(Team)-P.P);
        Run.Turbo=CanSprint(I);
        return Run;
    };
    if (Ultimate && !Safety && (Phase == EPlay::Dunk || Phase == EPlay::Shot))
    {
        // Once the lock is visible there is no rebound or legal block. Use
        // only the announced play, our own pose and the next direction.
        if (I == Owner || I == Caller || !P.Free())
            return C;
        if (Elapsed < T.Decision.PerceptionS)
            return Phase==EPlay::Dunk && Returning ? ChaseRim() : C;
        const double Forward = Team ? 1. : -1.;
        const V2 ScoringRim = Rim(Team);
        const double Side = TeamSize == 3 ? I % TeamSize - 1. : I % 2 ? 1. : -1.;
        V2 Destination;
        if (TeamOf(I) == Team)
        {
            const auto &Kit = Data[I];
            const bool Anchor = CanAfford(I,true) &&
                (Kit.UltimatePrimary == "RimCatch" || Kit.UltimatePrimary == "GateSwat");
            Destination = Anchor ? Rim(1 - Team) - V2(Forward * T.Defense.HelpDepthM, 0)
                                 : V2(Forward * T.Defense.HelpInM, Side * T.Pass.OpenM);
        }
        else
        {
            if (TeamSize==3 && Phase==EPlay::Dunk && ProtectDunk(*this,I,C)) return C;
            // A locked jumper still gets a closeout. Do not chase the
            // released ball or manufacture a late block on the way down.
            if (TeamSize==3 && Phase==EPlay::Shot && Elapsed<.32f &&
                V2::Distance(P.P,A[Owner].P)<=T.HandRange)
            {
                C.Palm=true;
                return C;
            }
            // Leave the impact circle, then turn upcourt for the inbound.
            const double Depth = FMath::Max(double(T.Partner.SpaceM),
                                            Data[Caller].BreakRadiusM + T.Decision.ArrivalM);
            Destination = ScoringRim + V2(Forward * Depth, Side * T.Pass.OpenM);
        }
        C.Move = ((HoopsAI::CourtTarget(*this, Destination) - P.P) / T.Decision.ArrivalM).GetClampedToMaxSize(1);
        return C;
    }
    if (I==Owner && Phase==EPlay::Carry && P.ShotCue()==EShotCue::Layup)
    {
        C.Release=P.LayButton<0 && P.LayElapsed+Dt>=LayReleaseAim(*this,I);
        return C;
    }
    if (I == Owner && Phase == EPlay::Carry && P.Hold)
    {
        // Release a tap on the last safe frame even if a coarse tick
        // would otherwise skip across the commitment boundary.
        if (Plan.FollowFake)
            C.SpecialUp = C.Release = P.Hold + Dt + Dt >= T.ReadTime || P.Hold + Dt >= Plan.Hold - .0001f;
        else if (P.ShotCue() == EShotCue::Jumper)
            C.SpecialUp = C.Release = ReleaseJumper(*this, I, Dt);
        else
            C.SpecialUp = C.Release = P.Hold + Dt >= Plan.Hold - .0001f;
        return C;
    }
    if (I==Owner && Phase==EPlay::Carry && Live<TipEscapeUntil && Clock>1.5f &&
        (Time>1.5f) && P.Free() && !P.DeadDribble)
    {
        const V2 To=TipEscapeTarget-P.P;
        if (To.Size()>.2)
        {
            Plan.Edge={};
            C.Move=To.GetSafeNormal();
            return C;
        }
        TipEscapeUntil=Live;
    }
    if (Plan.PickSide && Phase != EPlay::Carry)
    {
        Plan = {};
        P.Route = ERoute::Space;
        P.RouteTime = 0;
    }
    // Keep running an established cut until the receiver perceives the pass.
    // This uses only her own stride and never reads the new ball destination.
    if (Phase == EPlay::Pass && Plan.Phase == EPlay::Carry && Plan.Id == Id && Plan.Owner == Owner &&
        IsTeammate(Owner, I) && Plan.Selected == Selected && P.Free())
    {
        C.Turbo = P.Sprinting && CanSprint(I);
        C.Move = P.Velocity.GetClampedToMaxSize(Speed(I,C.Turbo)) /
                 (Speed(I,C.Turbo));
        return C;
    }
    // Start a chase with enough fuel for a burst. Once moving, keep the
    // stride to the reserve instead of repeatedly tapping the first refill.
    auto CanChase = [&](bool Emergency) {
        if (!CanSprint(I)) return false;
        if (TeamSize!=3 || P.Hot || (Emergency && (Time<=T.Possession))) return true;
        const float Reserve = TurboCapacity(I) * (Emergency ? .08f : .20f);
        const float Burst = P.Sprinting ? Dt : (Emergency ? .25f : .55f);
        return P.Fuel >= Reserve + T.SprintCost * Burst;
    };
    // Keep the last known catch point across the pass, catch and release.
    // Only a new read may retarget a closeout or order a jump. In the
    // meantime, cost the same sprint instead of dropping the stick.
    if (Plan.ChaseShot && Plan.Id==Id && Plan.Selected==Selected &&
        P.Free() && TeamOf(I)!=Team &&
        ((Plan.Phase==EPlay::Pass && Phase==EPlay::Carry) ||
         (Plan.Phase==EPlay::Carry && Phase==EPlay::Shot)))
    {
        const V2 To=Plan.Target-P.P;
        C.Palm=true;
        if (To.Size()>T.Decision.ArrivalM && (P.Velocity|To)>0)
        {
            C.Move=Unit(To);
            C.Turbo=CanSprint(I);
        }
        return C;
    }
    if (Plan.Id != Id || Plan.Owner != Owner || Plan.Phase != Phase || Plan.Selected != Selected)
    {
        // Keep the known rotation through the gather and takeoff while
        // waiting for the first observed frame of the new phase.
        if (Returning && (Phase==EPlay::Dunk || Phase==EPlay::Pass)) return ChaseRim();
        // The change of ends is public immediately. Sprint toward our own
        // basket while waiting for the first delayed view of the handler.
        // No new mark, ball position or opponent input is used here.
        if (Id > 1 && Audit.Trio.Id != Id && TeamOf(I) != Team && Phase == EPlay::Carry &&
            Live - ControlAt <= T.Decision.PerceptionS + 1 / T.Decision.Hz && P.Free() &&
            Gap(P.P, Rim(Team)) > DunkLimits.RimAttackM)
        {
            C.Move = Unit(Rim(Team) - P.P);
            C.Turbo = CanChase(true);
            return C;
        }
        // A pass must not stop a retreat that began on the previous read.
        // Keep its known target until the receiver becomes visible.
        if (TeamOf(I) != Team && Plan.Id == Id && Plan.Selected == Selected && P.Free() &&
            Audit.Trio.Id == Id && Audit.Trio.Retreating && P.Route == ERoute::Recover &&
            ((Plan.Target - P.P) | Rim(Team)) > 0 && Gap(P.P, Plan.Target) > T.Defense.RecoveredM)
        {
            Plan.Edge = {};
            C.Move = Unit(Plan.Target - P.P);
            C.Turbo = CanChase(true);
            return C;
        }
        // Hold the existing plant through perception latency. Do not issue
        // a new counter until the new phase has been observed.
        if (Plan.Id == Id && Plan.Owner == Owner && Plan.Selected == Selected &&
            P.Free() && ((Plan.Stance && Data[I].UltimatePrimary == "GateSwat") ||
                (TeamSize==3 && Plan.Palm && Plan.Phase==EPlay::Carry && TeamOf(I)!=Team &&
                 (Phase==EPlay::Shot || Phase==EPlay::Dunk))))
        {
            C.Stance = true;
            C.Palm = Plan.Palm;
            return C;
        }
        // A release or a loose ball can precede the next perceived sample.
        // Hold only the last stick while its known target is still ahead.
        // Never read the new flight, start a sprint or replay an action here.
        const bool IntoFlight = Plan.Phase == EPlay::Carry && I != Owner &&
            (Phase == EPlay::Pass || Phase == EPlay::Shot || Phase == EPlay::Dunk);
        const bool IntoLoose = Phase == EPlay::Loose &&
            (Plan.Phase == EPlay::Shot || Plan.Phase == EPlay::Dunk || Plan.Phase == EPlay::Pass);
        if (TeamSize == 3 && (IntoFlight || IntoLoose) && !Basics && !Ultimate && !HumanControlled(I) &&
            Plan.Id == Id && Plan.Owner == Owner && Plan.Selected == Selected &&
            Elapsed < T.Decision.PerceptionS + 1.f / T.Decision.Hz &&
            P.Free() && !P.Landing && !P.Stun && !P.Broken && !P.Whiff && !P.Sealed && !P.Stance &&
            !P.Post.Active && !P.Committed && Runout[I].Kind == FRunout::None &&
            P.Route != ERoute::Set && P.Route != ERoute::Approach && P.Route != ERoute::PostSeal &&
            !Plan.Stance && !Plan.PressureAssist && !Plan.ChaseShot && !Plan.PlantJumper &&
            !P.ReadMove.IsNearlyZero() && (P.ReadMove | P.Velocity) > 0)
        {
            const V2 To = Plan.Target - P.P;
            const V2 Dir = Unit(P.ReadMove);
            const double Ahead = To | Dir;
            const double Stop = StopDistance(I, P.Velocity.Size()) * (Unit(P.Velocity) | Dir);
            if ((P.Velocity | To) > 0 && Ahead > Stop + UE_SMALL_NUMBER)
            {
                Plan.Edge = {};
                Plan.JumpAt = Plan.ReachAt = -1;
                // ReadMove was already scaled under the previous trigger.
                // Reapplying a start threshold here would scale a paid turn twice.
                const bool Held = P.ReadTurbo && CanSprint(I);
                const double Cap = Speed(I, Held);
                const double Limit = FMath::Min(Cap, FMath::Sqrt(2. * Braking(I) * Ahead));
                const double Taper = FMath::Clamp((Ahead - Stop) / T.Decision.ArrivalM, 0., 1.);
                const V2 Wanted = (P.ReadMove * Cap).GetClampedToMaxSize(Limit * Taper);
                C.Move = HoopsAI::CourtVelocity(*this, I, Wanted, Dt) / Cap;
                C.Turbo = Held && !C.Move.IsNearlyZero();
                return C;
            }
        }
        Plan = {};
        if (P.Route == ERoute::Set || P.Route == ERoute::Approach)
        {
            P.Route = ERoute::Space;
            P.RouteTime = 0;
        }
        return C;
    }
    if (TeamSize == 3) Plan.Edge.Special = false;
    // Buffer the return of the same stick take. Contact owns the cancel
    // marker and hand swap, and the return never spends a second move.
    if (I == Owner && P.CrossAge && P.StickCross == 1 && !P.DoubleSide &&
        P.MoveLedger.Last == SigMoves::FMoveLedger::Key(SigMoves::EFamily::Dribble, SigMoves::ETake::DoubleCross) &&
        Plan.Edge.Flick.IsNearlyZero())
    {
        C.Flick = -P.Stride;
        return C;
    }
    if (CanChain(I) && !Plan.Edge.Flick.IsNearlyZero())
    {
        C = Plan.Edge;
        Plan.Edge = {};
        return C;
    }
    // An acquired lock is held input. Preserve it through the gap between
    // tactical reads and a legal reach, until a switch or a physical break.
    const bool Holding = P.Mark == Owner && IsLockedDown(I);
    if (!P.Free() && !P.Broken && !P.Whiff)
    {
        if (Holding && P.Reach) C.Turbo = C.Stance = true;
        Plan.Edge = {};
        return C;
    }
    C = Plan.Edge;
    Plan.Edge = {};
    // After recovering our own tip, don't retry a covered outlet just
    // because the initial sidestep ended. Recheck until the lane clears.
    if (I==Owner && Phase==EPlay::Carry && TipEscapeUntil>=0 && C.Pass &&
        !C.Ultimate && Clock>1.5f && (Time>1.5f) &&
        IsTeammate(I,PassReceiver) && PassChoice(I,C.Move,C.PassTarget)==PassReceiver)
    {
        const V2 Lane=(A[PassReceiver].P-P.P).GetClampedToMaxSize(1.8);
        for (int J:Opponents(I))
        {
            if (A[J].Down || A[J].Stun || ((A[J].P-P.P)|Lane)<=0) continue;
            if (FMath::PointDistToSegment(FVector(A[J].P,0),FVector(P.P,0),FVector(P.P+Lane,0))>.65) continue;
            const V2 Side(-Lane.Y,Lane.X);
            const double Sign=((A[J].P-P.P)|Side)>0 ? -1. : 1.;
            C={};
            C.Move=(CourtTarget(*this,P.P+Side.GetSafeNormal()*Sign)-P.P).GetClampedToMaxSize(1);
            return C;
        }
    }
    // Screen navigation persists between decisions. Do not steer around an
    // unseen pick from the generic obstacle list. Sweep owns that contact.
    const auto &Help = Audit.Help;
    const bool Point = Phase == EPlay::Carry && P.Mark == Owner && TeamOf(I) != Team;
    const bool Navigate = Point && Help.Id == Id && Help.CanNavigate(I, P.Mark);
    // Keep the warning cue even when the point guard cannot see the pick.
    C.ScreenCalled = Point && Help.Id == Id && Help.Handler == Owner && Help.Point == I && Help.Called;
    C.GoUnder = Navigate && !Help.Up;
    if (C.Ultimate && !CanUltimate(I, C.Move))
        return {};
    if (C.Special && !Ready(I))
        return {};
    if (Holding && C.Reach) C.Turbo = C.Stance = true;
    if (I == Owner && Phase == EPlay::Carry && (C.Post || (Plan.HoldPost && P.Post.Active)))
    {
        C.Post = true;
        return C;
    }
    const bool LayFlight=TeamSize==3 && Phase==EPlay::Shot && Scoop &&
        TeamOf(I)!=Team && !Ultimate;
    // Board can request a jump before the carom. Box out when there
    // isn't room for two takeoffs, or the runner is crossing our path.
    if (LayFlight && C.Jump && !Rising() && !HookFlight && !Floater)
    {
        const auto& H=A[Owner];
        const double Space=Gap(P.P,H.P);
        const bool Crossing=P.Velocity.Size()>T.JumpSpeed && H.Velocity.Size()>T.JumpSpeed &&
            Gap(P.P,H.P+H.Velocity*(T.Jump*.25f))<T.Gap*.5;
        if (Space<T.Gap || Crossing)
        {
            C.Jump=false;
            C.Stance=true;
            return C;
        }
    }
    if (C.Special || C.Ultimate || C.Pass || C.Shoot || C.Jump || C.Reach || !C.Flick.IsNearlyZero())
        return C;
    if (Returning && Plan.Urgent && Plan.JumpAt<0)
    {
        // OopDefense assigns the catch or a lane point before Board can
        // assign Recover. Keep a reachable catch and any scheduled jump.
        // The last defender must still sprint when the lob is out of reach.
        if (Phase==EPlay::Dunk && Alley.Valid() && Alley.PosterMark!=I)
        {
            auto Run=ChaseRim();
            if (Plan.Target==V2(Alley.Catch)) Run.Move=Unit(Plan.Target-P.P);
            return Run;
        }
        if (P.Route==ERoute::Recover) return ChaseRim();
    }
    const bool LayGuard = TeamSize==3 && Phase==EPlay::Carry && TeamOf(I)!=Team &&
        !Ultimate && A[Owner].Lay && P.Free() && !P.Sealed;
    const bool RunningLay = LayGuard && A[Owner].LeadS>0;
    // A planned block can predate a long running gather. Don't spend it
    // when even the last active frame would expire before release.
    if (RunningLay && Plan.JumpAt>=0 && Live+Dt*.5f>=Plan.JumpAt && !Plan.Roof &&
        Gap(A[Owner].P,P.P)>T.HandRange && A[Owner].LaySpan-A[Owner].LayElapsed > T.Jump+Windup(P)+Dt)
        Plan.JumpAt=-1;
    // A delayed ordinary block read must still be legal at takeoff.
    // Rebound commands and late signature counters have their own rules.
    if (LayFlight && Plan.JumpAt>=0 && !Plan.Roof && Data[I].ReplacesMove!="Jump:RearClaw" &&
        (!Rising() || Elapsed>=BlockClose[I]))
        Plan.JumpAt=-1;
    if (Plan.JumpAt >= 0 && Live + Dt * .5f >= Plan.JumpAt && P.Free())
    {
        C.Special = TeamSize != 3 && Plan.Roof && Ready(I);
        C.Jump = !C.Special;
        C.Move = Plan.Arrival;
        // Retreat with a runner who has beaten the outside shoulder.
        // Keep lateral clearance, and never launch through a stationary shot.
        if (TeamSize==3 && !Plan.Roof && !Ultimate && TeamOf(I)!=Team &&
            (RunningLay || (Phase==EPlay::Dunk && !Alley.Valid() && !PosterLocked)))
        {
            const auto& H=A[Owner];
            const V2 In=Unit(Rim(Team)-H.P);
            const double Along=(P.P-H.P)|In;
            if (Along>-.4 && Along<1.35 && Gap(P.P,H.P)<T.HandRange)
            {
                const double Retreat=FMath::Clamp(((Rim(Team)-P.P)|In)/(T.Jump*T.JumpSpeed),.15,.6);
                C.Move=(C.Move+In*FMath::Max(0.,Retreat-(C.Move|In))).GetClampedToMaxSize(1);
            }
        }
        if (LayGuard && !Plan.Roof && !A[Owner].Hook && !A[Owner].FloatShot)
            C.Move=ContestStride(*this,I,C.Move);
        Plan.JumpAt = -1;
        return C;
    }
    if (Phase == EPlay::Pass && I == PassReceiver)
    {
        auto Catch = Receive(*this, I, P, Plan.Target, Duration - Elapsed, Dt);
        if (Catch.Turbo && !CanSprint(I))
        {
            Catch.Turbo = false;
            Catch.Move = Catch.Move.GetSafeNormal();
        }
        return Catch;
    }
    // Respect the scheduled jump above. Until takeoff the outside shoulder
    // is a crossing point, so a stance assist must not stop us short.
    if (Plan.ChaseShot && P.Free() && TeamOf(I)!=Team && Plan.Id==Id &&
        (Phase==EPlay::Pass || Phase==EPlay::Carry))
    {
        C.Move=Unit(Plan.Target-P.P);
        C.Turbo=CanSprint(I);
        C.Palm=true;
        return C;
    }
    const auto &Call = Audit.Trio;
    const bool MatchSprint = TeamOf(I) != Team && Phase == EPlay::Carry &&
        Call.Id == Id && Call.Handler == Owner && Call.MatchTurbo(Live) &&
        (P.Mark == Owner || (Call.Retreating && (I == Call.Protector || I == Call.Stopper)));
    // Feed the same analog request as a player. AssistLockdown owns
    // braking, pursuit, shuffle caps, fatigue and the switch back to stance.
    // A known point assignment can close in stance even before the next
    // facing read. Leave retreat lanes and help responsibilities alone.
    const bool OnBallClose = Point && !Call.Retreating && P.Route == ERoute::Closeout &&
        Gap(P.P, A[Owner].P) <= DefenseRules.EngageM;
    if ((Plan.PressureAssist || Holding || OnBallClose) && P.Free() && CanSprint(I) && !P.GuardState.Exhausted)
    {
        // Stable for this possession, including repeated planning reads. A hot
        // handler or a late clock can escalate the read without rerolling it.
        const auto& R = DefenseRules;
        const auto& Card = Data[Owner];
        // Use only the last perceived dribble, never the live bounce or poke window.
        const bool Exposed = Point && Plan.PressureAssist && Plan.SawPlainDribble &&
            !Plan.Urgent && !(Call.Id == Id && Call.Retreating) &&
            FrameMods(A[Owner].ForwardRig).PlainDribbleExposed;
        const float Chance = R.LockBaseChance + (Exposed ? R.LockExposedBonus : 0.f) +
            (FMath::Max(Card.Handle, Card.Range) >= R.LockThreatRating ? R.LockThreatBonus : 0.f) +
            (A[Owner].Hot ? R.LockHotBonus : 0.f) + (Clock <= R.LockLateS ? R.LockLateBonus : 0.f);
        FRandomStream Pick(HashCombineFast(Audit.Seed, Id));
        C.Stance = true;
        // AssistLockdown applies the final reserve to paid and passive pressure.
        const float Budget = R.DrainPerS * R.LockReserveS +
            (Gap(P.P, A[Owner].P) > R.EnterM ? R.CloseoutCost : 0.f);
        // Beyond the legal drop stick a paid lock would pull us right
        // back into the drive. Release it and slide to the planned depth
        // with normal stance controls, even if we were already attached.
        const float LockLimit = R.LockSpotM + R.DropM * R.LockFineTune * R.ReleaseDot;
        const bool GiveRoom = Point && !Navigate && !C.Reach && Plan.GuardDepthM > LockLimit &&
            !(Call.Id == Id && Call.Retreating);
        C.Turbo = !GiveRoom && (MatchSprint || Holding || (P.Fuel >= Budget && Pick.FRand() < Chance));
        C.Palm = Plan.Palm;
        if (C.Turbo)
            C.Move = Plan.PressureAssist ? Plan.PressureStick : V2::ZeroVector;
        else
        {
            const V2 Line=Plan.Target-P.P;
            const V2 Aim=Unit(Line);
            const double Drift=StopDistance(I,P.Velocity|Aim);
            C.Move=Aim*FMath::Clamp((Line.Size()-Drift)/R.AssistM,0.,1.);
        }
        return C;
    }
    C.Stance = Plan.Stance;
    C.Palm = Plan.Palm;
    V2 To = Plan.Target - P.P;
    // Keep the closest live hand on the finish. A help rotation or
    // off-ball denial target can otherwise pull it away after landing.
    if (RunningLay && C.Palm && Plan.JumpAt<0 && HeavyLegs(I)>0)
    {
        const V2 Runner=A[Owner].P;
        const double GapM=Gap(P.P,Runner);
        if (GapM<=T.HandRange && GapM>T.Gap && (To | (Runner-P.P))<=0)
        {
            bool Closest=true;
            for (int J : Teammates(I))
                if (!A[J].Down && !A[J].Stun && Gap(A[J].P,Runner)<GapM) Closest=false;
            if (Closest) To=Runner+(Rim(Team)-Runner).GetClampedToMaxSize(T.Gap)-P.P;
        }
    }
    double Range = To.Size();
    // Hold the hard pick through contact. G5 owns the one-time debit.
    if (P.Route == ERoute::Set && Phase == EPlay::Carry && TeamOf(I) == Team && I != Owner)
        C.Turbo = P.Fuel >= BowlRules.HardCost + Plan.RimFuel && Data[I].Power >= Data[I].Range;
    if (P.Route == ERoute::Set || P.Sealed || Range < UE_KINDA_SMALL_NUMBER)
        return C;
    bool Has = I == Owner && Phase == EPlay::Carry;
    auto &D = T.Decision;
    const bool Retreat = TeamOf(I) != Team && Audit.Trio.Id == Id && Audit.Trio.Retreating &&
        P.Route == ERoute::Recover && !C.Stance;
    double Reserve = TeamSize != 3 && P.Used!=Id ? SignatureTurboCost(I) : D.SprintReserve;
    if (!Plan.Urgent)
        Reserve = FMath::Max(Reserve, double(Plan.RimFuel));
    bool Fuel = (Retreat || MatchSprint) ? P.Fuel > 0 : P.Hot || P.Fuel >= (Plan.Urgent ? 0 : Reserve) + T.SprintCost * Dt;
    if (TeamOf(I)!=Team)
    {
        // An uncovered transition is already an emergency. Use any
        // remaining legal stride on the return. The motor still charges
        // the turn, respects exhaustion and enforces the sprint cooldown.
        const bool Scramble=Retreat && Plan.Urgent && ((To | (Rim(Team)-P.P))>0);
        Fuel &= Scramble ? CanSprint(I) :
            CanChase(Retreat || MatchSprint || Plan.Palm || P.Route==ERoute::Help ||
                     Phase==EPlay::Loose || Clock<=2.f);
    }
    // A protected stopper moving OUT to meet the advance is already goal-side.
    // Jog into the pickup rather than burning the press on a reverse sprint.
    // Keep the urgent run back to the rim, lateral cover and visible sprint match.
    if (Retreat && Point && I==Call.Stopper && !MatchSprint && !P.Hot &&
        Gap(Plan.Target,Rim(Team)) > ThreeLine() && (Unit(To)|Unit(P.P-Rim(Team))) > T.Cone)
        Fuel=false;
    // Keep enough for one hard closeout and the first slides when an
    // ordinary jog already covers the approach. Never ration transition.
    if (Point && !Call.Retreating && !MatchSprint && !P.Hot && P.Route == ERoute::Closeout &&
        Range <= D.SprintBeyondM)
        Fuel &= P.Fuel > DefenseRules.CloseoutCost + DefenseRules.DrainPerS * DefenseRules.LockBankS;
    // Leave a hard closeout and the first slides in reserve on routine
    // spacing. Do not ration a cut, help rotation, pass or transition.
    const bool Routine = !Has && Phase == EPlay::Carry && !Plan.Urgent && !MatchSprint &&
        !Retreat && !(Call.Id == Id && Call.Retreating) && !HoopsAI::Transition(*this) &&
        (P.Route == ERoute::Space || P.Route == ERoute::Deny);
    // Bank a sustained press on routine trips. Buying the first slides
    // once in position is a separate decision. Neither changes the debit.
    auto RunCost=[&](float Seconds)
    {
        if (!FirstStepEnabled) return T.SprintCost*Seconds;
        const double Age=Live-P.LaunchAt;
        return float(T.SprintCost*FirstStep::Cost(!P.Sprinting && FirstStep::Ready(Age,P.Velocity.SizeSquared()) ? 0. : Age,Seconds));
    };
    if (Routine && !P.Hot)
    {
        // Reserve the trip back as well as the closeout. A spacer at the
        // far basket otherwise spends the entire bank before meeting the ball.
        const double ReturnM = FMath::Max(0., Gap(P.P,Rim(1-TeamOf(I))) -
            DefenseRules.ScoringRangeM);
        const double ReturnCost = T.SprintCost * ReturnM / Speed(I,true);
        // The return gets cheaper on each stride toward home. Starting
        // on a single frame of surplus would toggle Turbo every other
        // tick. Keep the bank intact and start only with a usable burst.
        const float RunS=P.ReadTurbo ? Dt : FMath::Max(Dt,.4f);
        Fuel &= P.Fuel >= ReturnCost + DefenseRules.CloseoutCost +
            DefenseRules.DrainPerS * DefenseRules.LockBankS + RunCost(RunS);
    }
    if (P.Route == ERoute::Help && Help.Helper == I && Phase == EPlay::Carry)
    {
        // Turn uses the normal body yaw limit. Brake through the pivot instead
        // of sprinting backwards, then let Act pay for each running stride.
        if (Range > T.Defense.MinCushionM && (P.Face | Unit(To)) < .5)
            return C;
        Fuel = Fuel && !P.Hot && Range > T.Defense.MinCushionM;
    }
    const bool Attack = TeamOf(I)==Team && TeamSize==3;
    const float TimeLeft = Deadline(*this);
    if (Attack && !P.Hot && (Phase==EPlay::Carry || Phase==EPlay::Pass))
    {
        // "Urgent" includes ordinary trips into position. Only a real
        // deadline warrants spending the last stride on these routes.
        if (TimeLeft <= T.Shot.DesperationBelowS)
            Fuel = true;
        else
        {
            const bool Cut = P.Route==ERoute::Roll || P.Route==ERoute::Flash ||
                P.Route==ERoute::Backdoor || P.Route==ERoute::Pop;
            const bool Drive = Has && (Live < Plan.AdvantageUntil ||
                (Plan.Urgent && (Unit(To) | Unit(Rim(Team)-P.P)) > T.Cone));
            const bool Burst = Drive || Cut || HoopsAI::Transition(*this);
            const float Capacity = TurboCapacity(I);
            const float Bank = Capacity * (Burst ? .10f : .35f);
            // Save the actual price of a finish. A fraction alone would
            // leave a smaller meter short of the dunk it just ran to take.
            const float Payment = Drive && P.Fuel >= T.DunkCost ? T.DunkCost : 0.f;
            // A new sprint needs enough runway for a real burst. Otherwise
            // jogging lets regeneration continue across consecutive reads.
            const float RunS = P.ReadTurbo ? Dt : FMath::Max(Dt,Burst ? .15f : .40f);
            Fuel &= P.Fuel >= FMath::Max(Bank,Payment) + RunCost(RunS);
        }
    }
    // The trailer jogs into position. Keep the burst for a live cut,
    // a press screen or an actual race to the basket.
    if (Attack && !Has && Phase==EPlay::Carry && Data[I].Pace<60 && !HumanControlled(I) &&
        !InFrontcourt(A[Owner].P) && !InFrontcourt(P.P) && !Call.BackcourtPress &&
        !Plan.CalledPick && !P.Cut && P.Route==ERoute::Space &&
        !ChasingMultipleScores(*this) && TimeLeft>T.Shot.BestLookByS &&
        !(HoopsAI::Transition(*this) && ((P.P-A[Owner].P) | Unit(Rim(Team)))>T.Pass.AheadM))
        Fuel=false;
    if (Attack) Fuel &= CanSprint(I);
    V2 Dir = Unit(To);
    const V2 Basket=Rim(Team);
    const bool AttackRim=Has && !P.DeadDribble && !P.Hold && !P.Committed &&
        (Plan.Run || Plan.Urgent || Live<=Plan.AdvantageUntil || Live<=Plan.RimRunUntil || HoopsAI::Transition(*this)) &&
        Gap(Plan.Target,Basket)<=T.Close && (Dir|Unit(Basket-P.P))>T.Cone;
    C.Turbo = !C.Stance && Fuel && (AttackRim || Plan.Run || Range > D.SprintBeyondM || Plan.Urgent || Retreat || MatchSprint);
    // A fast guard can cover a metre between tactical reads. The drive
    // is already called. Time its last step from the current stride when
    // the lane is clear and waiting cannot earn a dunk. A chaser
    // alongside or behind the runner does not close the lane.
    if (AttackRim && TeamSize==3 && !Basics && !HumanControlled(I) && P.Free() &&
        !P.Post.Active && !Plan.FollowFake && (P.Velocity|Unit(Basket-P.P))>T.DriveSpeed &&
        Gap(P.P,Basket)<=DunkLimits.RimAttackM &&
        Gap(P.P,Basket)<=LayReach(*this,I,P.Velocity,LayTiming.ShortS)+.6 &&
        (!MayDunk(I) || !Open(I)))
    {
        FCommands Go=C;
        Go.Move=Unit(Basket-P.P);
        bool Clear=true;
        for (int K=0;K<TeamSize;++K)
        {
            const auto& Q=Plan.Seen[K];
            const V2 Gap=Q.P-P.P;
            const double Ahead=Gap|Go.Move;
            if (!Q.Down && !Q.Stun && Ahead>0 && Ahead<(Basket-P.P).Size() &&
                FMath::Abs(Gap^Go.Move)<T.Lane) Clear=false;
        }
        // An exhausted runner still has momentum. Use the current legal
        // shot choice even when the last step no longer has Turbo.
        if (Clear && Choose(I,Go)==EFinish::Lay)
        {
            Go.Shoot=true;
            return Go;
        }
    }
    double Cap = Speed(I,C.Turbo);
    const double Brake = Braking(I);
    double Wanted = AttackRim ? Cap : FMath::Min(Cap,FMath::Sqrt(2*Brake*Range+Plan.Arrival.SizeSquared()));
    // A lift starts and ends at rest. Budget the peak of a triangular
    // speed profile. Motor and the stopping-distance check still limit
    // each stride, including the first step from a standing start.
    const auto &Lift = Plan.ArcStep;
    if (!Has && Phase == EPlay::Carry && P.Route == ERoute::Space && Lift.At >= 0 &&
        Live - Lift.At <= T.Partner.VInS && Plan.Target == Lift.Plant && Lift.Start != Lift.Plant)
    {
        const double PeakMps = 2. * Gap(Lift.Start, Lift.Plant) / FMath::Max(Dt, T.Partner.VInS);
        Wanted = FMath::Min(Wanted, PeakMps);
    }
    // Leave urgent attacks, breakaways and hip escapes at speed.
    const bool Push = ChasingMultipleScores(*this);
    const bool SettingUp = Has && !AttackRim && !Plan.Urgent && Live > Plan.AdvantageUntil &&
        !HoopsAI::Transition(*this) && TimeLeft > T.Possession - T.Partner.AttackS;
    bool BringUp = SettingUp && !Push && Gap(P.P, Rim(Team)) > T.Partner.SetRangeM;
    bool Marked = false;
    for (int K = 0; BringUp && K < TeamSize; ++K)
    {
        const V2 ToMark = Plan.Seen[K].P - P.P;
        const double GuardGap = ToMark.Size();
        Marked |= GuardGap <= T.Pass.OpenM;
        BringUp = GuardGap > T.Pass.OpenM || (GuardGap > T.Gap && (ToMark | (Rim(Team) - P.P)) > 0);
    }
    if (BringUp)
    {
        C.Turbo = false;
        Cap = Speed(I, false);
        Wanted = FMath::Min(Wanted, Cap);
        // Once across, stay under control while the pick arrives against
        // a set defender. Never pace the trip upcourt by the screen clock.
        if (Marked && (P.P | Rim(Team)) >= 0)
            Wanted = FMath::Min(Wanted, double(T.Partner.SpaceM /
                (T.Partner.SwingS + T.Partner.ApproachS + T.Partner.ScreenHoldS)));
    }
    const int Chaser = Has ? HoopsAI::ScreenUse::HipChaser(*this, Plan) : -1;
    if (Has)
    {
        Wanted = DriveApproachSpeed(*this, Plan, P.P, Dir, Wanted);
        if (C.Turbo && Wanted <= Speed(I, false))
        {
            C.Turbo = false;
            Cap = Speed(I, false);
        }
    }
    const double Stop=StopDistance(I,P.Velocity.Size())*FMath::Max(0.,Unit(P.Velocity)|Dir);
    // A cutter has a through velocity at the screen just like a ballhandler.
    // Keep the collision checks below. A rejected pick clears Arrival.
    const bool Through=!Has && Attack && Phase==EPlay::Carry && Plan.Run && Plan.Urgent &&
        !Plan.Arrival.IsNearlyZero() && (Plan.Arrival|Dir)>0;
    if (!AttackRim && !Through && Chaser<0 && Range<=Stop+UE_SMALL_NUMBER)
    {
        C.Turbo=false;
        return C;
    }
    if (!Has && !Through && Range < D.ArrivalM + Stop)
        Wanted *= FMath::Clamp((Range - Stop) / D.ArrivalM, 0., 1.);
    // Do not buy a burst which would have to brake again before the
    // next read. Once running, hold it until normal pace can do the job.
    const double Walk=Speed(I);
    const double ReadWindow=D.PerceptionS+1./D.Hz;
    const double StartRoom=FMath::Max(StopDistance(I,Walk),Stop)+D.ArrivalM+
        FMath::Max(Walk,P.Velocity.Size())*ReadWindow;
    if (C.Turbo && !AttackRim && Chaser<0 && !Retreat && !MatchSprint &&
        (Wanted<=Walk || (!P.ReadTurbo && Range<StartRoom)))
    {
        C.Turbo=false;
        Cap=Walk;
        Wanted=FMath::Min(Wanted,Walk);
    }
    // Turning the stick doesn't cancel momentum. During a probe reserve a
    // decision tick and stopping distance along the actual next stride.
    const V2 Step = Has ? Motor(I, P.Velocity, Dir * Wanted, Dt, C.Turbo) : V2::ZeroVector;
    if (Has && DriveNeedsBrake(*this,I,Step))
        return {};
    // Let an advance or a catch play out before treating it as a probe.
    const bool Probe = SettingUp && Wanted > 0 && T.Possession - TimeLeft >= T.Pass.OutletWindowS &&
        P.Caught >= T.Pass.ReturnLockS;
    const V2 Drift = Probe ? Step / D.Hz + Unit(Step)*StopDistance(I,Step.Size()) : V2::ZeroVector;
    for (int K = 0; K < TeamSize; ++K)
    {
        const auto &Q = Plan.Seen[K];
        V2 Hip = Q.P - P.P;
        if (Probe && !Q.Air && !Q.Down && !Q.Broken && !Q.Bowl.StumbleSpan && !Q.Stun &&
            (Q.Stance || Q.Velocity.Size() <= DefenseRules.SetSpeedMps) &&
            (Unit(Hip) | Step) >= BowlRules.MinClosingMps && LineGap(Hip, {}, Drift) < T.Gap + T.Drive.HipRoomM)
            return {};
        if (Q.Air || Hip.Size() > T.Separate || (Hip | Dir) <= 0)
            continue;
        // Retain the planted-guard check outside the setup window too.
        if (Has && (Chaser < 0 || RivalOrder(I)[K] != Chaser) &&
                   (Front(*this, Q, P.P, P.P + Step * Dt, Dt) ||
                    Front(*this, Q, P.P, P.P + Dir * (Stop + Cap * Dt), Dt)))
            return {};
        // A late read must meet the screen through Sweep. Once a defender
        // sees the obstruction, take a tangent around the nearer shoulder.
        const auto &Pick=Audit.Trio;
        if (TeamSize==3 && TeamOf(I)!=Team && Pick.Id==Id && Pick.Chaser==I &&
            Pick.Setter==RivalOrder(I)[K] && Pick.ReadAt>=0 && Live>=Pick.ReadAt &&
            Live<Pick.CoverUntil && Q.Route==ERoute::Set && Q.Stationary>=HoopsAI::ScreenUse::PlantS &&
            Hip.Size()<T.Gap+D.ArrivalM && FMath::Abs(Dir^Hip)<T.Gap)
        {
            const V2 Side=Across(Unit(Hip));
            Dir=Side*((Side|To)<0 ? -1 : 1);
            continue;
        }
        // A chaser meets the pick through Sweep just like the point defender.
        if (!Has && (Q.Sealed || (!Point && Q.Route == ERoute::Set &&
            !HoopsAI::ScreenUse::Chasing(*this,RivalOrder(I)[K],I))) && Hip.Size() < T.Gap + D.ArrivalM)
        {
            V2 Side = Across(Unit(Hip));
            Dir = Side * ((Side | To) < 0 ? -1 : 1);
        }
    }
    // Yield only to teammates on a collision course. Opposing screens
    // and challenges must reach the normal contact code, even when blind.
    if (TeamSize==3 && !Has && !C.Jump && !Plan.ChaseShot && !Through &&
        P.Free() && !P.Sealed && P.Route!=ERoute::Set && Wanted>0)
    {
        double Soon=.34;
        V2 Lane=Dir;
        for (int J : Teammates(I))
        {
            const auto& Q=A[J];
            if (Q.Down || Q.Air || Q.Bowl.StumbleSpan || OffCourt(J)) continue;
            const V2 Gap=Q.P-P.P;
            const double Ahead=Gap|Dir;
            if (Ahead<=0 || Ahead>Range+T.Body || (Gap|P.Face)<0) continue;
            const V2 Relative=Dir*Wanted-Q.Velocity;
            const double Closing=Relative|Gap;
            if (Closing<=0 || Relative.IsNearlyZero()) continue;
            const double Meet=Closing/Relative.SizeSquared();
            const V2 Miss=Gap-Relative*Meet;
            if (Meet>Soon || Miss.Size()>=T.Body) continue;
            const V2 Side=Across(Dir);
            // For a head-on tie each athlete takes their own right.
            const double Offset=Miss|Side;
            const double Sign=Offset>.03 ? -1. : 1.;
            const double Bend=(T.Body-Miss.Size())/FMath::Max(.25,Ahead);
            Lane=Unit(Dir+Side*(Sign*FMath::Min(1.4,Bend)));
            Soon=Meet;
        }
        Dir=Lane;
    }
    C.Move = Dir * (Wanted / Cap);
    // Match this tick to AI IMPACT. Distinguish a command aimed at a
    // visible body from a collision during braking or a late rotation.
    if (Has && TeamSize == 2 && Harness && Audit.Tracking && !C.Move.IsNearlyZero())
    {
        int Slot = 0;
        for (int J : RivalOrder(I))
        {
            const auto &Seen = Plan.Seen[Slot++];
            if (!Seen.Air && (Seen.Stance || Seen.Velocity.Size() <= DefenseRules.SetSpeedMps) &&
                ((Seen.P - P.P) | Dir) > 0 &&
                LineGap(Seen.P, P.P, P.P + Dir * FMath::Min(Range, double(T.Drive.MoveMaxGapM))) < T.Gap)
                COURT_REPORT(TEXT("AI BODY_INPUT id=%d live=%.3f actor=%d guard=%d"), Id, Live, I, J);
        }
    }
    return C;
}

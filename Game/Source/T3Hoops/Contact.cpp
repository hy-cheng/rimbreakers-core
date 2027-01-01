#include "Match.h"
#include "FirstStep.h"
#include "QuickDrive.h"
#include "LooseRace.h"
#include "PassBoundary.h"
#include "AICourt.h"
#include "AIHandle.h"
#include "StickCurve.h"
#include "OffenseView.h"
#include "TripleThreatMotion.h"
#include "AIScreens.h"
#include "TrioSkills.h"
#include "LightsOut.h"
#include "DribbleRead.h"
#include "StealSkills.h"
#include "FrameMods.h"
#include "CourtReport.h"
#include "CarryBounce.h"
#include "PressureSlow.h"
#include "LatePress.h"
#include "ShotOpenness.h"

namespace HoopsAI::ScreenUse
{
// Shared with the web pose getter. A human must actually hold stance off
// ball. Standing in a chase lane (or inheriting an AI route) isn't a pick.
bool PlantedPose(const FMatch& M, int S)
{
    const auto& P = M.A[S];
    // Match the speed used to accumulate Stationary in FMatch::Step.
    // Check this frame too, so the first step out of stance disarms the pick.
    if (M.Phase != EPlay::Carry || !M.IsTeammate(M.Owner, S) || !P.Free() ||
        P.Stun || P.Sealed || P.Sprinting || P.Velocity.Size() >= .1)
        return false;
    return M.HumanControlled(S) ? P.Stance > 0 :
        P.Route == ERoute::Set && P.RouteTime > 0;
}

bool Planted(const FMatch& M, int S)
{
    // PublicPose carries visible stance duration but never copies held inputs.
    return PlantedPose(M,S) && (!M.HumanControlled(S) || M.A[S].Brace);
}
}

void FMatch::Spend(int I, float Cost)
{
    auto &P = A[I];
    if (P.Hot || P.Fuel<=0 || Cost<=0)
        return;
    P.Fuel = FMath::Max(0.f, P.Fuel - Cost);
    // Start once on depletion. Further spend requests cannot extend the wait.
    constexpr float ExhaustionSeconds = 5.f;
    if (P.Fuel<=0) P.SprintRecovery=true;
    P.Rest = P.Fuel<=0 ? ExhaustionSeconds : T.RegenDelay;
    if (Cost >= 1 && AlleyProbe==EAlleyProbe::Off)
        UE_LOG(LogTemp, Display, TEXT("T3 %.3f id=%d actor=%d turbo=-%.1f owner=%d"), Live, Id, I, Cost,
               Owner);
}

// Sweep the moving centre against grounded defenders. A launch probe never advances the runner.
bool FMatch::Sweep(int I, V2 Delta, float Dt, bool Probe)
{
    auto &P = A[I];
    const bool Attack=TeamOf(I)==Team && (Phase==EPlay::Carry || Phase==EPlay::Pass) &&
        !P.Air && !P.Sealed && P.Route!=ERoute::Set;
    if (!Probe && Attack) Delta=DefensiveContact::Travel(*this,I,Delta);
    if (P.Bowl.SlowLeft>0 && (P.CrossAge || P.Lay || P.Extra)) Delta*=P.Bowl.Keep;
    V2 Start = P.P;
    int Hit = -1;
    double Len = Delta.Size(), Near = Len;
    if (Len < UE_SMALL_NUMBER)
        return false;
    V2 Dir = Delta / Len;
    const bool Carrier = Phase == EPlay::Carry && I == Owner;
    const bool HookTravel=(P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook) || P.HookCarryS>0;
    // The gather moves on its own track after takeoff. Keep its footprint
    // in the grounded defender's sweep through the rebound setup.
    const bool GuardFinish = TeamOf(I)!=Team && !P.Air && !Ultimate &&
        ((Phase==EPlay::Carry && A[Owner].Lay) ||
         (Phase==EPlay::Shot && Scoop));
    // Only ordinary off-ball motor steps can share a body-width slide.
    const auto Grounded = [&](int K)
    {
        const auto& H=A[K];
        return H.Free() && !H.Landing && !H.Stun && !H.Broken && !H.Fallen && !H.Committed &&
            !H.Sealed && !H.Post.Active && H.Route!=ERoute::Set && H.Route!=ERoute::PostSeal &&
            H.FinishClip.IsNone() && !H.Bowl.StumbleSpan && !H.Bowl.ScreenLeft &&
            !H.Bowl.ImpactLeft && !H.Bowl.SlowLeft && !H.Bowl.PushLeft &&
            !H.Bowl.Touch.JoltLeft && !H.Bowl.Touch.Checking() && Runout[K].Kind==FRunout::None;
    };
    const bool Cutter=!Probe && Dt>0 && !Ultimate && Attack && I!=Owner &&
        Grounded(I) && Delta==P.Velocity*Dt;
    bool Body[MaxPlayers]{};
    bool HitPick = false;
    for (int J = 0; J<PlayerCount(); J++)
    {
        if (OffCourt(J)) continue;
        const bool LandingSpace=GuardFinish && J==Owner;
        if (I == J || (A[J].Air > 0 && !LandingSpace) || (Phase == EPlay::Dunk && Owner == J))
            continue;
        if (A[J].Bowl.StumbleSpan>0) continue;
        // The ball handler can step past a flattened opponent. Other bodies
        // still participate in the same sweep, including any rotating helper.
        if (Carrier && TeamOf(J)!=Team && A[J].LaidOutByScreen()) continue;
        // Only the beaten shoulder is clear. A helper or a recovered mark
        // still enters the regular sweep and bowl-through below.
        if (I==Owner && Phase==EPlay::Carry && ThreatState.Move==TripleThreat::EMove::BlowBy &&
            ThreatState.Mark==J && A[J].Broken && BiteRecovery(A[J])>0) continue;
        const bool Drive = (Attack || Carrier) && TeamOf(J)!=Team;
        if (!Probe && Drive && Carrier)
        {
            auto& Q=A[J];
            auto& B=Q.Bowl;
            if (V2::Distance(Start,Q.P)>DefenseRules.EngageM) B.Driver=-1;
            else if (B.Driver!=I || B.DriveId!=Id)
            {
                B.Driver=I;
                B.DriveId=Id;
                B.Shoulder=0;
                B.Resolved=false;
                B.Locked=IsLockedDown(J) && !Q.GuardState.Closing;
                B.Recovering=Q.Retreat || Q.GuardState.MovingCloseout(Q.Velocity.Size(),T.PlantSpeed) ||
                    Q.Velocity.Size()>DefenseRules.SetSpeedMps || !Facing(Q,P.P);
            }
        }
        const bool Screen = TeamOf(I) != Team && HoopsAI::ScreenUse::Planted(*this,J);
        // A pass ends the screen-hit window, not the physical obstacle.
        // Keep sliding around stationary feet until the setter rolls.
        const bool Pin = Phase==EPlay::Pass && TeamOf(I)!=Team &&
            TeamOf(J)==Team && J!=PassReceiver && A[J].Route==ERoute::Set &&
            A[J].Stationary>=HoopsAI::ScreenUse::PlantS && A[J].Velocity.Size()<.1 &&
            A[J].Free() && !A[J].Down;
        // Only the matched defender has to go around the planted hip.
        const bool PostPin = (Phase==EPlay::Carry || (Phase==EPlay::Pass && PassReceiver==J)) &&
            TeamOf(J)==Team && J!=Owner && A[J].Route==ERoute::PostSeal &&
            A[J].Mark==I && A[J].RouteTime>0 && A[J].Free() && A[J].Velocity.Size()<.6;
        bool Brace = A[J].Sealed || P.Sealed || Pin || PostPin;
        if (!Drive && !Screen && !Brace && !LandingSpace && !HookTravel)
            continue;
        // Give cutters room to slide past at body width. Only a live
        // ballhandler can drive through a defender.
        double Gap = (Drive && Carrier) || Screen || Brace || (HookTravel && TeamOf(J)!=Team) ? T.Gap : T.Body;
        Body[J]=Cutter && Drive && !Screen && !Brace && !LandingSpace && Grounded(J);
        V2 To = A[J].P - Start;
        double Along = To | Dir, D2 = To.SizeSquared() - Along * Along;
        if (Along <= 0 || D2 >= Gap * Gap)
            continue;
        double Entry = FMath::Max(0., Along - sqrt(Gap * Gap - D2));
        if (Entry <= Near)
        {
            Near = Entry;
            Hit = J;
            HitPick = Screen;
        }
    }
    if (Hit < 0)
    {
        if (!Probe)
            MoveBy(I,Delta,Len);
        return false;
    }
    auto &Q = A[Hit];
    V2 Impact = Start + Dir * Near, N = (Impact - Q.P).GetSafeNormal();
    if (Probe) return false;
    if (HookTravel)
    {
        // Stop at first contact. No push or unswept slide into a second body.
        MoveBy(I,Dir*Near,Near);
        return true;
    }
    const float Closing=Dt>0 ? -(Delta|N)/Dt : 0;
    // Show the brace while the feet settle. A slow shuffle, a tangent
    // outside the torso, or a pick planted on top of a guard only slides.
    const bool SetFeet = HitPick && Q.Stationary >= HoopsAI::ScreenUse::PlantS &&
        (HumanControlled(Hit) ? Q.Stance >= T.Partner.SetFeetS : Q.RouteTime <= T.Partner.ScreenHoldS);
    if (SetFeet && Closing >= T.DriveSpeed && FMath::Abs(Dir ^ (Q.P-Start)) <= T.Body &&
        V2::Distance(Start,Q.P) >= T.Body)
    {
        ScreenHit = true;
        if (EarnedSpecials())
        {
            Economy.Screener=Hit;
            Economy.ScreenAt=Live;
        }
        if (A[Owner].Mark==I || P.Mark==Owner || IsLockedDown(I) || HoopsAI::ScreenUse::Chasing(*this,Hit,I))
        {
            const auto Result=ResolveScreen(Hit,I);
            if (P.Bowl.ScreenLeft>0 && (Result==EScreenResult::Caught || Result==EScreenResult::LaidOut))
            {
                MoveBy(I,Dir*Near,Len);
                return true;
            }
            // Redirect the remaining step around the chosen shoulder. Preserve
            // speed and stance, including on a square, zero-tangent approach.
            V2 Slide(-N.Y,N.X);
            // The tangent changes sign against the rim axis halfway around
            // a pick. Keep the chosen turn until this contact clears.
            int Turn=P.Bowl.ScreenBy==Hit ? P.Bowl.ScreenTurn : 0;
            if (!Turn)
            {
                const V2 In=(Rim(Team)-Q.P).GetSafeNormal();
                const bool Under=P.Bowl.ScreenLeft>0 ? Result==EScreenResult::Under : ((P.P-Q.P)|In)>0;
                Turn=((Slide|In)>0)==Under ? 1 : -1;
                if (P.Bowl.ScreenBy==Hit) P.Bowl.ScreenTurn=Turn;
            }
            Slide=Slide*Turn;
            MoveBy(I,Dir*Near+Slide*(Len-Near),Len);
            return true;
        }
        Audit.TrioMotion.Impact(*this,Hit,I);
    }
    // A loaded hip moves the pair together. A second body or the
    // baseline can stop the defender giving ground.
    if (Carrier && P.Post.Backing() && TeamOf(Hit)!=Team && !Q.Down && !Q.Stun &&
        !Q.Air && (Dir|N)<-.65 && !Q.Broken)
    {
        P.Post.Contact=Hit;
        const double Yield=PostYield(I,Hit);
        const double Push=(Len-Near)*Yield*FMath::Min(1.f,3.f*P.Post.Impact());
        const V2 To=Bound(Q.P+Dir*Push);
        bool Room=Push>0 && V2::Distance(To,Q.P+Dir*Push)<.0001;
        for (int J=0;Room && J<PlayerCount();++J)
            if (J!=I && J!=Hit && !A[J].Down && !A[J].Air &&
                V2::Distance(A[J].P,To)<T.Body && ((A[J].P-Q.P)|Dir)>0) Room=false;
        if (Room)
        {
            MoveBy(Hit,Dir*Push,Push);
            if (P.Post.Impact()>=.5f) SeatEvents[I].LastPostPush=Live;
        }
        MoveBy(I,Dir*(Near+(Room ? Push : 0.)),Len);
        if (SeatRules[I].PostShoveChance>0 && Len>Near) TryPostShove(I,Hit,Dir);
        return true;
    }
    // During a grounded dunk gather, Hold makes this a non-dribble. Sending
    // it through the power-move branch would automatically stun the helper.
    const bool DunkGather=Carrier && TeamSize==3 && !Ultimate && !P.Post.Drop && P.Hold>0 &&
        (P.Finish==EFinish::Power || P.Finish==EFinish::Auto);
    const auto& Touch=P.Bowl.Touch;
    if (Carrier && !DunkGather && Attack && TeamOf(Hit)!=Team && Closing>=BowlRules.MinClosingMps &&
        !(Touch.JoltLeft>0 && Touch.JammedBy==Hit) &&
        !(P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook) &&
        !Q.Stun && !Q.Down && !Q.Landing && !Q.Broken && ResolveDrive(I,Hit,Dir,Closing))
    {
        MoveBy(I,Dir*(Near+(Len-Near)*P.Bowl.Keep),Len);
        return false;
    }
    const auto& B=Q.Bowl;
    if (Carrier && B.Driver==I && B.DriveId==Id && B.Shoulder && Q.Broken)
    {
        const V2 Slide(N.Y,-N.X);
        MoveBy(I,Dir*Near+Slide*(B.Shoulder*(Len-Near)),Len);
        return true;
    }
    V2 Rest = Dir * (Len - Near);
    V2 Slide=Rest-N*(Rest|N);
    if (Body[Hit] && Len-Near>UE_SMALL_NUMBER)
    {
        // A sweep can stop exactly at contact, before the overlap pass runs.
        const auto Clip=[](V2 V,V2 Axis,double Limit)
        {
            return V+Axis*FMath::Max(0.,Limit-(V|Axis));
        };
        const V2 Sliding=Clip(P.Velocity,N,FMath::Min(0.,Q.Velocity|N));
        const double Length=Slide.Size(), Width=T.Body;
        const V2 AlongSlide=Length>UE_SMALL_NUMBER ? Slide/Length : V2::ZeroVector;
        int Other=-1;
        double Clear=Length;
        // Include a touching shoulder moving with the cutter, even at zero closure.
        for (int J=0;J<PlayerCount();++J)
        {
            if (J==Hit || !Body[J]) continue;
            const V2 To=A[J].P-Impact;
            if (To.SizeSquared()<=Width*Width+1.e-12 && ((Sliding-A[J].Velocity)|To)>=-UE_SMALL_NUMBER)
            {
                Clear=0;
                Other=J;
                break;
            }
            const double Along=To|AlongSlide, Side2=To.SizeSquared()-Along*Along;
            if (Along<=0 || Side2>=Width*Width) continue;
            const double Entry=FMath::Max(0.,Along-sqrt(Width*Width-Side2));
            if (Entry<Clear) { Clear=Entry; Other=J; }
        }
        if (Other<0)
            P.Velocity=Sliding;
        else
        {
            const double U=Clear>0 ? Clear/Length : 0.;
            const V2 Meet=Impact+Slide*U;
            const auto& R=A[Other];
            const V2 First=(Meet-Q.P).GetSafeNormal(), Second=(Meet-R.P).GetSafeNormal();
            // Project onto the open shoulder, or the intersection of both limits.
            const auto Both=[&](double L,double S)
            {
                const V2 One=Clip(P.Velocity,First,L);
                if ((One|Second)>=S-1.e-12) return One;
                const V2 Two=Clip(P.Velocity,Second,S);
                if ((Two|First)>=L-1.e-12) return Two;
                const double Det=First^Second;
                // Opposite closing normals still leave their common tangent free.
                if (FMath::Abs(Det)<=UE_SMALL_NUMBER)
                    return P.Velocity-First*(P.Velocity|First);
                return V2(L*Second.Y-S*First.Y,S*First.X-L*Second.X)/Det;
            };
            // Follow shared motion. Do not let an approaching guard add momentum.
            const double L=Q.Velocity|First, S=R.Velocity|Second;
            const V2 Follow=Both(L,S);
            P.Velocity=(Follow|(P.Velocity-Follow))>=-1.e-12 ? Follow :
                Both(FMath::Min(0.,L),FMath::Min(0.,S));
            Slide=Slide*U+P.Velocity*(Dt*(Len-Near)/Len*(1.-U));
        }
    }
    MoveBy(I,Dir*Near+Slide,Len);
    if (DunkGather && Dt>0 && TeamOf(Hit)!=Team)
    {
        // A glancing hit can slide by. A body that takes away the run-up
        // forces a layup. Never restore the pre-impact sprint on the next tick.
        const V2 In=(Rim(Team)-Start).GetSafeNormal();
        const V2 Incoming=Delta/Dt;
        const double Entry=Incoming|In;
        // Use velocity after impact, independent of how late in the tick
        // the bodies met. Keep the tangent and follow a retreating guard.
        const double Limit=FMath::Min(0.,Q.Velocity|N);
        P.RunIn=Incoming+N*FMath::Max(0.,Limit-(Incoming|N));
        const double Kept=P.RunIn|In;
        const bool Disrupted=Entry>=T.DriveSpeed && (Kept<T.DriveSpeed || Entry-Kept>=T.DriveSpeed);
        if (!SeatRules[I].ShotMode && !P.Committed && Disrupted && ((Q.P-Impact)|In)>0 &&
            Q.Free() && !Q.Stun && !Q.Broken && !Q.Landing &&
            ShotOpenness::Contest(*this,I,Hit,Impact,EFinish::Lay)>=.5f)
        {
            P.Finish=EFinish::Lay;
            P.GatherDefender=Hit;
        }
    }
    if (Carrier && TeamOf(Hit)!=Team) ProtectContact(I,Hit,Dir);
    return true;
}

bool FMatch::TrapPair(int Lead,int Helper) const
{
    if (Phase!=EPlay::Carry || !IsPlayer(Owner) || !IsTeammate(Lead,Helper) || TeamOf(Lead)==Team) return false;
    const auto& H=A[Owner];
    if (H.Air || H.Committed || H.CurtainChain || H.Shield || H.Lay || H.Hold || H.Throw.Left || H.GuardState.Burst) return false;
    const auto Close=[&](int D) {
        const auto& P=A[D];
        return !P.Down && !P.Stun && !P.Fallen && !P.Broken && !P.Air && !P.LaidOutByScreen() &&
            V2::Distance(P.P,H.P)<=PressureRangeM() && Facing(P,H.P) && ShotOpenness::Earned(*this,D).Until<=Live;
    };
    // Two players trailing in a line aren't a trap.
    return Close(Lead) && Close(Helper) &&
        ((A[Lead].P-H.P).GetSafeNormal() | (A[Helper].P-H.P).GetSafeNormal()) < .75;
}

void FMatch::TrackContainment(float Dt)
{
    auto& C=Containment;
    if (Phase!=EPlay::Carry || !IsPlayer(Owner) || Ultimate ||
        A[Owner].CrossAge || A[Owner].Post.Drop || A[Owner].Post.Hook || A[Owner].Hold || A[Owner].Throw.Left ||
        A[Owner].Lay || A[Owner].Air || A[Owner].Shield || A[Owner].Committed)
    {
        C={};
        return;
    }
    if (C.Handler==Owner && TrapPair(C.First,C.Second))
    {
        C.GapS=0;
        C.Age+=Dt;
        return;
    }
    // A lunge can turn one guard away for a few frames. Pause the
    // clock through it, but never allow a reach while the pair is broken.
    if (C.Handler==Owner && (C.GapS+=Dt)<(C.Age>=.3f ? .42f : .22f) &&
        V2::Distance(A[C.First].P,A[Owner].P)<1.7 && V2::Distance(A[C.Second].P,A[Owner].P)<1.7 &&
        !A[C.First].Down && !A[C.Second].Down) return;
    C={};
    for (int D:Opponents(Owner))
        for (int J:Opponents(Owner))
            if (D<J && TrapPair(D,J))
            {
                C={Owner,D,J,Dt};
                if (FLatePress::Urgent(*this)) C.Next=.10f;
                return;
            }
}

void FMatch::UpdateTrap(float Dt)
{
    // The assigned press pair can close from two angles before auto-follow
    // engages. Still require both defenders in range and facing the ball.
    const bool Urgent=Phase==EPlay::Carry && FLatePress::Urgent(*this);
    if (Urgent && Trap.Handler<0 && Dribbling && !TeamReach[1-Team])
    {
        const FLatePress Press(*this);
        if (TrapPair(Press.Point,Press.Help) && A[Press.Point].Free() &&
            V2::Distance(A[Press.Point].P,A[Owner].P)<=T.StealRange)
        {
            Trap={Owner,Press.Point};
            return;
        }
    }
    // Sustained body pressure can set up help without forcing the lead
    // defender to intentionally whiff against a protected dribble.
    if (Trap.Handler<0 && Phase==EPlay::Carry && Dribbling && !TeamReach[1-Team])
    {
        for (int D:Opponents(Owner))
        {
            if (!IsLockedDown(D) || !A[D].Free() || V2::Distance(A[D].P,A[Owner].P)>T.StealRange) continue;
            for (int J:Opponents(Owner))
                if (TrapPair(D,J)) { Trap={Owner,D}; return; }
        }
    }
    if (Trap.Handler<0) return;
    Trap.Age+=Dt;
    if (Owner==Trap.Handler && Phase==EPlay::Carry && Trap.Age<=1.f &&
        (TeamReach[1-Team] || IsLockedDown(Trap.Lead) || (Urgent && A[Trap.Lead].Free())))
    {
        for (int J:Opponents(Owner))
            if ((Trap.Helper<0 || Trap.Helper==J) && TrapPair(Trap.Lead,J)) return;
    }
    Trap={};
}

bool FMatch::TrapContact(int I) const
{
    if (Trap.Handler<0 || Owner!=Trap.Handler || !TrapPair(Trap.Lead,I)) return false;
    const bool QuickHelp=!HumanControlled(I) && FLatePress::Urgent(*this) &&
        V2::Distance(A[Trap.Lead].P,A[Owner].P)<=T.StealRange;
    if (Trap.Age<(QuickHelp ? .12f : .22f)) return false;
    if (!QuickHelp && !TeamReach[1-Team] && A[Trap.Lead].Stance<.22f) return false;
    const auto& H=A[Owner];
    const V2 Gap=A[I].P-H.P;
    return (Dribbling || (H.CrossAge && Window(Owner,0))) && !H.DeadDribble && !H.Post.Active &&
        Gap.Size()<=T.StealRange && !CarryBounce::Shielded(H.Left,H.Face^Gap.GetSafeNormal());
}

void FMatch::PokeLoose(int I)
{
    auto& H=A[Owner];
    const V2 Exit=(Ball-A[I].P).GetSafeNormal()*3.4+H.Velocity*.3;
    H.Cancel();
    Loose(I,false);
    Spill.Stripped=true;
    LooseRace::Launch(*this,FVector(Exit,1.85));
    Event(TEXT("POKED LOOSE"),I,true);
}

void FMatch::Steal(int I)
{
    auto &P = A[I];
    auto &Q = A[Owner];
    if (P.PressureReach)
    {
        const auto& C=Containment;
        const bool Urgent=!HumanControlled(I) && FLatePress::Urgent(*this);
        const bool Valid=C.Handler==Owner && P.Victim==Owner && C.Includes(I) && (Urgent || C.Age>=.65f) &&
            TrapPair(C.First,C.Second) && V2::Distance(P.P,Q.P)<=T.StealRange &&
            StealSkills::InReach(*this,I,Ball);
        const bool OpenSide=!CarryBounce::Shielded(Q.Left,Q.Face^(P.P-Q.P).GetSafeNormal());
        const float Grip=.5f*SecureHandle(Owner)+.3f*Data[Owner].Ratings().Security+.2f*Data[Owner].Power;
        const float Hands=.75f*StealRating(I)+.25f*Data[I].Power;
        // Early flurries threaten an exposed hip or a low bounce. Discount
        // each late attempt because the pair gets more tries per second.
        const float Base=C.Age>=2 ? .75f : C.Age>=1.5f ? .52f : C.Age>=1 ? .31f : .14f;
        const float Rate=Urgent ? (C.Age<.65f ? .145f : Base*.92f) : Base;
        const float Chance=FMath::Clamp(Rate*(1.f+.008f*(Hands-Grip))*(OpenSide ? 1.f : .70f),.025f,.85f);
        const bool Won=Valid && (C.Age>=1.5f || (OpenSide && (Z<.85f || Q.Post.Backing())) || (Urgent && (OpenSide || Z<.7f))) && ReadRolls.FRand()<Chance;
        P.Cancel();
        if (Won)
        {
            P.Pose="Steal_Lunge";
            P.PoseTime=T.Recovery;
            // A sustained pin can end in a clean rip at the exposed hip.
            // Low bounces and glancing reaches still spill the ball.
            if ((C.Age>=1.2f || (Urgent && C.Age>=.20f)) && OpenSide && (Z>=.7f || Q.DeadDribble) &&
                V2::Distance(P.P,Ball)<=T.StealRange)
            {
                ++Q.Turnovers;
                Break(Owner);
                Award(I,Stop,T.StopAward);
                Gain(I);
                Event(TEXT("STEAL"),I,true);
            }
            else PokeLoose(I);
        }
        else { P.Lock=P.Whiff=T.Miss*.5f; P.PoseTime=0; }
        return;
    }
    if (P.TrapReach)
    {
        // A helper never gets a second full strip roll, even if the trap
        // dissolves during the lunge. Only a low, exposed bounce can spill.
        const bool Valid=Trap.Helper==I && P.Victim==Owner && TrapContact(I) && Z<.7f &&
            StealSkills::InReach(*this,I,Ball);
        const float Chance=FMath::Clamp(.055f+.001f*(StealRating(I)-(.7f*SecureHandle(Owner)+.3f*Data[Owner].Ratings().Security*(Q.TurboExhausted()?.85f:1.f))),.025f,.08f);
        const bool SpillBall=Valid && ReadRolls.FRand()<Chance;
        P.Cancel();
        if (SpillBall)
        {
            P.Pose="Steal_Lunge";
            P.PoseTime=T.Recovery;
            PokeLoose(I);
        }
        else
        {
            P.Lock=P.Whiff=T.Miss*.5f;
            P.PoseTime=0;
        }
        return;
    }
    const bool Ok=Owner==P.Victim && CanPoke(I,Q.P);
    // Logging only: the victim's frame and lockdown state as AI LOCKFRAME counts it (the
    // handler's mark is locked down), read before the possession changes hands. target is the
    // handler the reach was aimed at; when it differs from victim the ball moved during the reach.
    const int LogVictim=Owner;
    const bool LogForward=Harness && Q.ForwardRig;
    const bool LogLocked=Harness && IsLockedDown(Q.Mark);
    const bool LogReacherLocked=Harness && IsLockedDown(I);
    const bool LogPlain=Harness && Phase==EPlay::Carry && DribbleRead::PlainOpen(*this,Owner,0);
    // Inside a dribble move's exposure window, on the open side, the reach strips at a chance
    // scaled by Defense vs Handle (DribbleRead.h). A failed strip is a held ball: no steal, a
    // short recovery, but not the whiff a mistimed reach earns.
    // Paying to break containment does not turn the next reach into a
    // guaranteed steal. Use the same hands vs handle read through the move.
    const bool Handle=Ok && Phase==EPlay::Carry && Q.CrossAge>0 && !Q.Lay;
    const bool Held=Handle && ReadRolls.FRand()>=DribbleRead::StripChance(*this,Owner,I);
    DribbleRead::TraceContact(*this,I,Ok);
    // One roll per exposed bounce. Reward reaching on the ball side.
    bool Strip=true, Guarded=false, CleanRead=false;
    if (Ok && Phase==EPlay::Carry && !Q.CrossAge && !Q.Lay && DribbleRead::PlainOpen(*this,Owner,0))
    {
        const float Bounce=DribbleRead::BounceAt(*this,Owner);
        const float Pct=DribbleRead::PlainStripChance(*this,Owner,I);
        const bool Fresh=FMath::Abs(Bounce-Q.PlainRolledAt)>.05f;
        Strip=Fresh && ReadRolls.FRand()<Pct;
        // A timed hand inside the pocket can take the ball off the bounce.
        // A fingertip reach still dislodges a low ball.
        CleanRead=Strip && HumanControlled(I) && V2::Distance(P.P,Ball)<=1.;
        Guarded=Fresh && !Strip;
        Q.PlainRolledAt=Bounce;
        if (Harness) COURT_REPORT(TEXT("PLAIN POKE actor=%d defender=%d live=%.3f pct=%.1f strip=%d"),Owner,I,Live,100*Pct,int(Strip));
    }
    if (Harness)
        COURT_REPORT(TEXT("FRAME STEAL id=%d live=%.3f victim=%d target=%d phase=%d forward=%d locked=%d reacher=%d reacherLocked=%d plain=%d outcome=%s"),
                     Id,Live,LogVictim,P.Victim,int(Phase),int(LogForward),int(LogLocked),I,int(LogReacherLocked),int(LogPlain),
                     Held ? TEXT("held") : (Ok && Strip) ? TEXT("steal") : Ok ? TEXT("rolled") : TEXT("missed"));
    P.Cancel();
    if (Handle) DribbleRead::Report(*this,Owner,Held ? TEXT("held") : TEXT("turnover"));
    else if (!Ok && Phase==EPlay::Carry && Q.CrossAge>0 && !Q.Lay) DribbleRead::Report(*this,Owner,TEXT("missed"));
    if (Held || Guarded)
    {
        P.Lock = P.Whiff = T.Miss*.5f;
        P.Retreat = P.Lock + T.Retreat*.5f;
        P.PoseTime = 0;
    }
    else if (Ok && Strip)
    {
        P.Pose = "Steal_Lunge";
        P.PoseTime = T.Recovery;
        // A poke at a low moving dribble knocks it away. Clean catches,
        // scripted counters still take possession directly.
        if (!CleanRead && Phase==EPlay::Carry && (Dribbling || Handle) && Z<.55f)
        {
            PokeLoose(I);
            return;
        }
        if(Passives && Data[I].SkillKit()=="Skill_Needle_Rush" && !P.Passive && !P.TurboExhausted()) {P.Fuel=FMath::Min(TurboCapacity(I),P.Fuel+20);P.Passive=true;}
        if(Phase==EPlay::Tell) TracePlay(TEXT("strip"),I);
        Q.Turnovers++;
        Break(Owner);
        Award(I, Stop, T.StopAward);
        Gain(I);
        Event(TEXT("STEAL"), I, true);
    }
    else
    {
        P.Lock = P.Whiff = T.Miss;
        P.PoseTime = 0;
        P.Retreat = T.Miss + T.Retreat;
        Event(TEXT("REACH MISSED"), I);
    }
}

void FMatch::BeginJump(int I,V2 Direction,float Dt,bool Forced,V2 Approach)
{
    auto& P=A[I];
    const auto& D=Data[I];
    if (Forced)
    {
        P.Cancel();
        P.Stun=P.Whiff=P.Lock=0;
        P.Sprinting=false;
        P.Velocity={};
    }
    P.Plant = 0;
    P.Takeoff = P.Rank;
    P.Sealed = false;
    P.Seal = 0;
    P.BlockPeakS=0;
    P.Air = Dt;
    P.BoardCarry=P.BlockCarry=false;
    P.NormalJump = true;
    P.RearClaw=!Forced && D.ReplacesMove=="Jump:RearClaw" && TeamOf(I)!=Team && ((A[Owner].P-P.P)|(Rim(Team)-A[Owner].P))>0;
    // A descending shot or loose ball is a rebound opportunity, not a block.
    const bool BlockJump=Forced || (TeamOf(I)!=Team && Phase!=EPlay::Loose && Phase!=EPlay::Inbound &&
        (Phase!=EPlay::Shot || Rising()) && !Ultimate && !P.RearClaw);
    P.BoostedBlock=BlockJump && !Forced && SeatRules[I].BlockPower>0;
    P.BlockTrimM=BlockJump && !Forced ? BlockTrim(I) : 0.f;
    if (P.BoostedBlock) ++SeatEvents[I].Block;
    P.AlleyLift=BlockJump && Alley.Valid() && Elapsed<=Alley.Apex ? AlleyRules.BlockLiftM : 0.f;
    P.Stride = Direction * AirSpeed(P);
    // A stick reversal at the button edge cannot redirect a planted jump.
    // Scripted closes, alley contests and board jumps have their own paths.
    if (BlockJump && !Forced && MomentumBlock(I))
    {
        P.Stride=BlockDrift(Approach);
        P.BlockCarry=!P.Stride.IsNearlyZero();
    }
    P.Blocks.Load=0;
    if (BlockJump)
    {
        P.Blocks.Jump(Live,Legs);
        if (Legs.TurboCost>0) Spend(I,Legs.TurboCost);
        OnBlockJump.Broadcast(I,HeavyLegs(I),Turbo(I));
    }
    ReadBlockJump(I);
    if (Harness && BlockJump)
        UE_LOG(LogTemp,Display,TEXT("AI BLOCK_JUMP actor=%d live=%.5f"),I,Live);
}

void FMatch::ActivateSig(int I,SigMoves::EMove Move,float Reserve)
{
    auto& P=A[I];
    const auto Slots=SigSlots(I);
    const FName MoveId=Slots.IdFor(Move);
    const auto* Def=SigMoves::FindMove(MoveId);
    // Empty or unqualified slots fall back to the normal action. Turbo only, never POWER.
    if (Move==SigMoves::EMove::Empty || !Def || RatedHandle(Data[I].Handle,Data[I].AppliesHandlePenalty(P.ForwardRig))<Def->MinHandle || P.Fuel<Slots.Cost+Reserve) return;
    Spend(I,Slots.Cost);
    P.SigMove=P.LastSig=Move;
    P.SigId=MoveId;
    ++P.SigSerial;
}

const SigMoves::FMove* FMatch::SigDribble(int I) const
{
    const auto* Def=SigMoves::FindMove(SigSlots(I).BId);
    // Either hand: a left-hand entry plays the X-mirrored take (Animator 14) and exits right.
    return Def && Def->Kind==SigMoves::EMove::Handle && !Def->Clip.IsNone() &&
        RatedHandle(Data[I].Handle,Data[I].AppliesHandlePenalty(A[I].ForwardRig))>=Def->MinHandle && !MoveTiming(Def->Clip).Root.IsEmpty() ? Def : nullptr;
}

void FMatch::AddSigTimings()
{
    // An Ultimate dribble reused as a Signature handle plays only its dribble portion, to
    // EndFrame. Exposure runs from the push-out to the pull-back, where the read resolves
    // and a won read bites. The base handle lends fumble and exit data.
    for (const auto& Row : SigMoves::Catalogue().Moves)
    {
        if (Row.Kind!=SigMoves::EMove::Handle || Row.Clip.IsNone() || Row.EndFrame<=0 ||
            T.MoveTiming.Contains(Row.Clip)) continue;
        const FMoveTiming* Base=T.MoveTiming.Find(Row.Base);
        V2 End;
        if (!Base || !LightsOut::DribbleRoot(Row.Clip,false,Row.EndFrame/30.,End) || End.IsNearlyZero() ||
            !(0<Row.PushFrame && Row.PushFrame<Row.PullFrame && Row.PullFrame<Row.EndFrame)) continue;
        FMoveTiming D=*Base;
        const float Push=Row.PushFrame/30.f, Pull=Row.PullFrame/30.f, Exit=Row.EndFrame/30.f;
        D.DurationS=Exit;
        D.GatherS=D.SetupBounceS=0;
        D.SpinExitM={};
        D.BreakResolveS=Pull;
        D.FirstExposureSStart=D.RepeatExposureSStart=Push;
        D.FirstExposureSEnd=D.RepeatExposureSEnd=Pull;
        D.SellS=Push;
        D.FumbleS=D.BiteAtS=Pull;
        D.ChainCancelStartS=Pull;
        D.ChainCancelEndS=Exit;
        D.bSwitchesHand=true;
        D.LayTime=D.ReleaseS=D.ClipDurationS=0;
        D.Root.Reset();
        for (int K=0;K<=Row.EndFrame;++K)
        {
            V2 Delta;
            LightsOut::DribbleRoot(Row.Clip,false,K/30.,Delta);
            D.Root.Add(V2(End|Delta,End^Delta)/End.SizeSquared());
        }
        T.MoveTiming.Add(Row.Clip,D);
    }
    // Traced handles on an existing family's beats keep that family's profile, clip for clip.
    for (const auto& Alias : SigMoves::Aliases())
        for (const TCHAR* Suffix : {TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
        {
            const FName Name(*(TEXT("OB_")+Alias.Family+Suffix));
            const FMoveTiming* Base=T.MoveTiming.Find(FName(*(TEXT("OB_")+Alias.Base+Suffix)));
            if (!Base || T.MoveTiming.Contains(Name)) continue;
            FMoveTiming D=*Base;
            D.bSwitchesHand=Alias.bSwitchesHand;
            T.MoveTiming.Add(Name,D);
        }
}

// Detect a stick cut before either the shoulder or the motor turns.
// The rated skill, like move eligibility, is independent of body frame.
void FMatch::ReadCarryTurn(int I,FCommands& C,float Dt)
{
    auto& P=A[I];
    auto& G=P.GuardState;
    // Let the button take over now. A running finish can still receive
    // this stroke, even if the press comes on the floor contact.
    if (C.Ultimate && Dribbling && CarryTurn.Active()) return;
    const bool Brace=ShieldBounce.Carrier==I;
    const bool separate=Split.I==I && Split.Stage>0 && Split.Stage<6;
    const auto& steer=separate ? Split.Motor : DribbleBeat;
    const bool FreeBounce=(separate?Split.MotorDribbling:Dribbling) && !HandleBeat.Linked && (!HandleBeat.Valid() || HandleBeat.Study==10);
    if (Dt<=0 || (!Brace && !FreeBounce) || !P.Free() || P.Sealed ||
        P.Post.Active || P.Post.PivotOut || P.DeadDribble || P.Committed || P.PoseTime || P.Stun ||
        !P.Link.Clip.IsNone() || ThreatState.Holding() || ThreatState.Move==TripleThreat::EMove::Retreat ||
        C.Pass || C.Shoot || P.FadePickup.Waiting || C.Jump || C.Post || C.Pick || C.Spin || C.Ultimate ||
        C.Flick.Size()>=T.InputMin || !Runout[I].Inward.IsNearlyZero() ||
        RatedHandle(Data[I].Handle,Data[I].AppliesHandlePenalty(P.ForwardRig))<DribbleRead::Rules().EliteHandle)
    {
        CarryTurn={};
        return;
    }

    const V2 In=(Rim(Team)-P.P).GetSafeNormal();
    bool Close=false;
    for (int D:RivalOrder(I))
    {
        const auto& Q=A[D];
        const V2 Gap=Q.P-P.P;
        if (!Q.Down && Gap.SizeSquared()<=FMath::Square(CarryBounce::PressureRangeM))
        {
            Close=true;
            break;
        }
    }
    // A late cutoff can change the clip hand without changing the live ball.
    const bool Palm=Brace ? DribbleBeat.To : P.Left;
    const bool Loading=CarryTurn.Read(C.Move,In,Close,steer,Palm,Dt);
    if (!CarryTurn.Active()) return;
    if (C.Move.SizeSquared()<.24*.24) C.Move={};
    if (Brace)
    {
        G.Reaction={};
        P.Left=Palm;
    }
    if (CarryTurn.Move==CarryBounce::FTurn::Retreat || CarryTurn.Move==CarryBounce::FTurn::BackSplit) C.Turbo=false;
    if (Loading)
    {
        // Brake on the existing path. Keep the trigger ready for the
        // exit, without spending a fresh launch against the old heading.
        C.Move=P.Velocity.GetClampedToMaxSize(1.15)/Speed(I);
        C.Turbo=false;
    }
}

// Left-stick gestures are independent of right-stick dribble moves.
// Capture the facing before steering can turn a lateral cut into a drive.
void FHooper::FShotStick::Read(const FHooper& P,FCommands& C,float Dt)
{
    auto& G=*this;
    const double Strength=C.Move.Size();
    if (Strength>=.45)
    {
        if (!G.Held) { G.Facing=(C.ShotAxis.IsNearlyZero() ? P.Face : C.ShotAxis).GetSafeNormal(); G.Window=0; }
        G.Held+=Dt;
        G.Direction=C.Move.GetSafeNormal();
    }
    else if (G.Held)
    {
        G.Held+=Dt;
        if (Strength<=.25)
        {
            G.Window=G.Held<=.18f ? .20f : 0.f;
            G.Held=0;
        }
    }
    else G.Window=FMath::Max(0.f,G.Window-Dt);
    if (!C.Shoot) return;
    if ((G.Window>0 || Strength>=.45) && !C.Pass && !C.Ultimate && !C.Pick && !C.Spin)
    {
        const double Along=G.Facing|G.Direction, Side=G.Facing^G.Direction;
        if (Along<0 || FMath::Abs(Side)>FMath::Abs(Along))
        {
            C.ShotAxis=G.Facing;
            C.ShotTravel=G.Direction;
            C.ShotStep=G.Window>0 && !P.DeadDribble && !P.Sealed && !P.Brace && !C.Stance && !C.Post && !P.StepBonusS;
        }
    }
    G={};
}

// A lateral step uses the existing last live bounce before the gather.
static bool CrossIntoShot(FMatch& M,int I,const FCommands& C,float Dt)
{
    auto& P=M.A[I];
    auto& X=P.CrossShot;
    if (!X.Side)
    {
        const bool RandomSide=M.SeatRules[I].ShotMode==5 && !M.Ultimate;
        if (!C.Shoot || !P.Free() || P.DeadDribble || P.Stun || C.Pass || C.Ultimate) return false;
        // The AI holds stance for the fallback fade. Step has already
        // copied that input into Brace, so use the actual live dribble here.
        const bool FadeStep=C.ShotStep && C.Stance && !M.HumanControlled(I);
        if (FadeStep && (!M.Dribbling || P.Sealed || P.StepBonusS>0)) return false;
        if (!RandomSide && (M.SeatRules[I].ForceFade || M.SeatRules[I].ShotMode || (!M.Dribbling && !C.ShotStep) || P.Post.Active ||
            C.Post || C.Pick || C.SigHeld || (C.Stance && !FadeStep) || P.RimPress>0 ||
            M.ThreatState.Holding() || !C.Flick.IsNearlyZero() || C.Spin)) return false;
        const V2 To=M.Rim(M.Team)-P.P;
        if (!RandomSide && !C.ShotStep && To.Size()<=M.DunkLimits.RimAttackM) return false;
        const V2 Forward=RandomSide && !P.Face.IsNearlyZero() ? P.Face.GetSafeNormal() :
            !RandomSide && M.HumanControlled(I) ? C.ShotAxis : To.GetSafeNormal();
        const V2 Across(-Forward.Y,Forward.X);
        double Width=FMath::Clamp(M.Speed(I,true)*.18, .85, 1.25);
        int Side=0;
        if (RandomSide)
        {
            // A private roll per accepted step never consumes a shooting or contact roll.
            auto& Count=M.SeatEvents[I].Shot;
            const uint32 Key=HashCombineFast(uint32(M.Audit.Seed)^0x53544550u,uint32(++Count)*8u+uint32(I));
            Side=FRandomStream(int32(Key)).FRand()<.5f ? -1 : 1;
            Width*=1.+M.SeatRules[I].ShotPower*.02;
            P.Post={};
        }
        else if (M.HumanControlled(I))
        {
            if (!C.ShotStep) return false;
            const double Lateral=C.ShotTravel|Across;
            if (FMath::Abs(Lateral)<.55 || FMath::Abs(C.ShotTravel|Forward)>=FMath::Abs(Lateral)) return false;
            Side=Lateral<0 ? -1 : 1;
        }
        else
        {
            const auto& Plan=M.Plans[I];
            if (Plan.FollowFake || Plan.Hold<M.T.ReadTime || M.Choose(I,C)!=(FadeStep ? EFinish::Fade : EFinish::Jumper) ||
                FMath::Min(M.Time,M.Clock)<Plan.Hold+X.Span+.2f || P.Caught<.45f ||
                M.Live-P.LastCross<M.T.CooldownS) return false;
            // Only spend a dribble on a committed jumper if the new shoulder
            // actually opens separation, including the second defender.
            auto Space=[&](V2 At)
            {
                double Gap=4;
                for (int J:M.Opponents(I))
                    if (!M.A[J].Down) Gap=FMath::Min(Gap,V2::Distance(M.A[J].P,At));
                return Gap;
            };
            double Best=Space(P.P)+.28;
            if (Best>2.1) return false;
            for (int Sign:{-1,1})
            {
                if (FadeStep && (C.Move|Across)*Sign<=0) continue;
                const V2 End=M.Bound(P.P+Across*(Sign*Width));
                const double Gap=Space(End);
                if (Gap>Best && V2::Distance(End,M.Rim(M.Team))<=M.T.Shot.OrdinaryThreeMaxM)
                {
                    Best=Gap;
                    Side=Sign;
                }
            }
            if (!Side) return false;
        }
        X.Step=RandomSide ? Across*(Side*Width) : M.Bound(P.P+Across*(Side*Width))-P.P;
        if (X.Step.Size()<.55) return false;
        X.Side=Side;
        P.DirectionLocked=RandomSide || M.HumanControlled(I);
        P.Face=Forward;
        P.LastCross=M.Live;
        P.Sprinting=false;
        M.CatchDribbleAvailable=false;
        M.HandleBeat={};
        M.ShieldBounce={};
        M.CarryTurn={};
    }
    X.Released|=C.Release;
    if (X.Age>=X.Span-UE_KINDA_SMALL_NUMBER)
    {
        const bool Pickup=X.Released && !P.DirectionLocked;
        const bool Early=X.Released && P.DirectionLocked;
        X={};
        X.Released=Pickup;
        P.Velocity={};
        P.DeadDribble=true;
        P.RimPress=0;
        if (!Pickup)
        {
            FCommands Shot;
            Shot.Shoot=Shot.ShootHeld=true;
            M.HandleShot(I,Shot,Dt);
            if (Early) P.JumperButtonS=UE_SMALL_NUMBER;
        }
        return true;
    }
    const float Next=FMath::Min(X.Span,X.Age+Dt);
    const double Progress=FMath::SmoothStep(0.f,X.Span,Next)-FMath::SmoothStep(0.f,X.Span,X.Age);
    const V2 Before=P.P;
    X.Age=Next;
    const V2 NextPoint=Before+X.Step*Progress;
    const bool Hit=M.Sweep(I,X.Step*Progress,Dt);
    if (!Hit && M.SeatRules[I].ShotMode==5 && NextPoint!=M.Bound(NextPoint))
    {
        P.Cancel();
        M.Ball=NextPoint;
        M.Event(TEXT("OUT OF BOUNDS"),I);
        M.Break(I);
        M.Restart(1-M.Team,false,false,true);
        M.SetBoundaryDefense();
        return true;
    }
    if (X.Side && Dt>0) P.Velocity=(P.P-Before)/Dt;
    return true;
}

// T16-18 push, T28 release, T38 landing. The post clock still owns the shot.
static constexpr float HookLandingS=10.f/60;
static void HookStep(FMatch& M,int I,V2 Velocity,float Dt)
{
    auto& P=M.A[I];
    const V2 Start=P.P;
    const double Room=V2::Distance(Start,M.Rim(M.Team))-M.PostRules.StopM;
    P.Velocity={};
    if (Dt<=0 || Room<=0 || Velocity.IsNearlyZero()) return;
    P.Velocity=Velocity.GetClampedToMaxSize(Room/Dt);
    M.Sweep(I,P.Velocity*Dt,Dt);
    P.Velocity=(P.P-Start)/Dt;
}

// Check the chord before PostUp commits the hook. The stride uses the incoming velocity.
bool FMatch::RunningHookPress(int I,const FCommands& C) const
{
    const auto& P=A[I];
    return C.Post && C.Turbo && C.Shoot && HumanControlled(I) &&
        P.Free() && !P.Stun && !P.Committed && !P.Post.Active && !P.Post.PivotOut &&
        !P.DeadDribble && !P.PoseTime && CanSprint(I) && !ThreatState.Holding() &&
        !C.ScoreConflict() && !C.Pick && C.Flick.Size()<T.InputMin && !P.RimPress &&
        !P.Landing && !P.Sealed && !Ultimate && !Oop && !Freeze && !HoldFrame && !StopLeft && !LegendaryFrozen() &&
        P.FinishClip.IsNone() && Height(I)<=UE_KINDA_SMALL_NUMBER &&
        (C.ContextFamily==SigMoves::EFamily::None || C.ContextFamily==SigMoves::EFamily::Hook);
}

bool FMatch::RunningHookStride(int I,const FCommands& C,V2 Previous) const
{
    const auto& P=A[I];
    const V2 To=Rim(Team)-P.P, In=To.GetSafeNormal();
    return To.Size()>PostRules.StopM && C.Move.Size()>=PostRules.StickMin &&
        (C.Move.GetSafeNormal()|In)>=.7 && (Previous|In)>=.5*Speed(I) &&
        (Previous.GetSafeNormal()|In)>=.7 && RunReady(P,C.Move,Previous);
}

void FMatch::Act(int I, FCommands C, float Dt)
{
    auto &P = A[I];
    auto &D = Data[I];
    auto& Sprint=SeatEvents[I];
    const auto& Rules=SeatRules[I];
    if (Rules.SprintMode)
    {
        Sprint.BurstCooldown=FMath::Max(0.f,Sprint.BurstCooldown-Dt);
        if (!C.Turbo)
        {
            Sprint.SprintHeld=false;
            Sprint.SprintAge=0;
        }
    }
    bool Has = Phase == EPlay::Carry && Owner == I;
    if (Has && C.BoardAction!=EBoardAction::None && !HumanControlled(I) && P.Free() &&
        !P.Stun && !P.Broken && !C.Pass && !C.Ultimate && V2::Distance(P.P,Rim(Team))<=T.Under)
    {
        if (C.BoardAction==EBoardAction::Fake) { PumpFake(I,false); return; }
        if (C.BoardAction==EBoardAction::Lay) { StartPutback(I); return; }
        if (Open(I) && MayDunk(I) && InsideSeatPlant(I,P.P))
        {
            P.Finish=EFinish::Auto;
            if (LaunchGather(I)) { Put=true; ++Audit.Automatic; Event(TEXT("PUTBACK"),I); return; }
        }
        return;
    }
    if (P.PutbackDunk)
    {
        // Check once at the first legal plant. Never substitute a layup
        // or wait for a defender to leave after control has returned.
        if (!Has || !HumanControlled(I) || !LivePlay() || P.Down || P.Stun ||
            C.Pass || C.Shoot || C.Post || C.Pick || C.Spin || C.Ultimate || !C.Flick.IsNearlyZero())
            P.PutbackDunk=false;
        else if (!P.Air && !P.Lock)
        {
            P.PutbackDunk=false;
            if (P.Free() && Open(I) && MayDunk(I) && InsideSeatPlant(I,P.P) &&
                V2::Distance(P.P,Rim(Team))<=T.Under && !SeatRules[I].ForceFade && !SeatRules[I].ShotMode)
            {
                P.Finish=EFinish::Auto;
                if (LaunchGather(I))
                {
                    Put=true;
                    ++Audit.Automatic;
                    Event(TEXT("PUTBACK"),I);
                    return;
                }
            }
        }
    }
    if (Phase==EPlay::Pass && LayLob && PassReceiver==I && P.Free())
    {
        P.Face=(Ball-P.P).GetSafeNormal();
        P.Velocity={};
        return;
    }
    // The passer advances the cut once per tick, independent of slot order.
    if (Phase==EPlay::Carry && I==PassReceiver && IsTeammate(I,Owner) &&
        A[Owner].Throw.Cut && A[Owner].Throw.Left>0 && P.Free()) return;
    if (P.CrossShot.Side && (!Has || P.Down || P.Stun || P.Lock)) { P.CrossShot={}; P.DirectionLocked=false; }
    const bool Plant=P.DeadDribble && P.Pose=="PumpFake" && !P.Hold;
    if (Has && HumanControlled(I) && LivePlay() && (P.Free() || Plant) && !Ultimate && !P.Stun &&
        (!C.ScoreMove || Height(I)>UE_KINDA_SMALL_NUMBER) && P.ScoreStyle==EScoreStyle::Ordinary && !P.FadePickup.Waiting)
        P.ShotStick.Read(P,C,Dt);
    else P.ShotStick={};
    if (C.Pass && P.CrossShot.Side && P.DirectionLocked && TryJumpPass(I,C)) return;
    // Only a new press during this transfer can survive to the first free tick.
    bool retreat=false;
    if (P.ScoreStyle==EScoreStyle::BetweenRetreat && !P.Hold)
    {
        const bool control=Has && HumanControlled(I) && LivePlay() && !Ultimate &&
            !P.Down && !P.Lock && !P.Stun && !P.DeadDribble && !P.Post.Active &&
            !C.ScoreConflict() && !C.Post && !C.SigHeld && !C.Pick && !P.Landing &&
            C.ContextFamily==SigMoves::EFamily::None && C.Flick.IsNearlyZero() &&
            !P.Link.Queued && P.Link.Clip.IsNone() && !P.StepBonusS;
        const bool transfer=P.CrossAge || P.Extra;
        constexpr float AlignS=1.f/30;
        const bool pending=P.RetreatWaitS>=0;
        if (pending) P.RetreatWaitS+=Dt;
        if (!control || (pending && (!transfer || P.RetreatWaitS>AlignS+UE_SMALL_NUMBER)))
            P.CancelRetreat();
        else if (P.RetreatHeld || pending || (transfer && C.Shoot))
        {
            if (!C.ShootHeld || CatchPumpPlanted || P.Brace || P.Sealed)
                P.CancelRetreat();
            else if (!P.RetreatHeld && C.Move.IsNearlyZero())
            {
                // Only the initial neutral edge may wait. Repeated edges cannot renew it.
                if (!pending) P.RetreatWaitS=0;
                else if (P.RetreatWaitS>=AlignS-UE_SMALL_NUMBER) P.CancelRetreat();
            }
            else if (C.Move.Size()<T.StepStickMinimum ||
                (C.Move.GetSafeNormal()|(Rim(Team)-P.P).GetSafeNormal())>T.StepAwayDot ||
                Choose(I,C)!=EFinish::StepBack)
                P.CancelRetreat();
            else
            {
                P.RetreatHeld=true;
                P.RetreatWaitS=-1;
            }
        }
        if (!transfer)
        {
            retreat=P.RetreatHeld && P.Free() && !P.RimPress && P.FinishClip.IsNone() &&
                Height(I)<=UE_KINDA_SMALL_NUMBER && StepBackProfile(I,C.Move);
            if(Split.I==I && Split.Stage==7) retreat=false;
            P.CancelRetreat();
        }
    }
    if (P.FadePickup.Waiting) C.Shoot=false;
    if (Has && LivePlay() && CrossIntoShot(*this,I,C,Dt)) return;
    if (C.Pass && TryJumpPass(I,C)) return;
    if (P.JumpPassAge>=0 && (P.Throw.Left>0 || P.JumpPassAge<P.JumpPassLandS)) return;
    if (!P.Air) P.JumpBlocked=false;
    if (!P.Air && !P.Lock) P.BoardCarry=P.BlockCarry=false;
    if (P.HookCarryS>0 && (Phase!=EPlay::Shot || Owner!=I || !Scoop || !P.Lock ||
        P.Stun || P.Down || P.Broken || P.Air || P.Whiff || P.Pose!="Hook_Left" || !P.PoseTime))
        P.HookCarryS=0;
    if (P.Down || !LivePlay() || (Owner == I && (Phase == EPlay::Dunk || Phase == EPlay::Tell)))
        return;
    if (ContinueRun(I,Dt)) return;
    if (AdvanceBite(I,Dt,C)) return;
    V2 Previous = P.Velocity;
    P.Velocity = {};
    const bool WasRunning=P.Sprinting;
    P.Sprinting = false;
    auto Deliver=[&]()
    {
        if (Dt>0 && PassBoundary::MovingPass(*this,I,Previous))
        {
            const V2 From=P.P;
            P.Velocity=PassBoundary::BrakePass(*this,I,Previous,Dt);
            Sweep(I,P.Velocity*Dt,Dt);
            if (P.Stun || P.Down || Owner!=I || Phase!=EPlay::Carry) return;
            P.Velocity=(P.P-From)/Dt;
        }
        // Re-aim from the actual swept position including contact.
        OrientForPass(I,C,Dt);
    };
    if (P.Throw.Left>0)
    {
        if (Has) { Deliver(); return; }
        P.Throw={};
        P.PoseTime=0;
    }
    if (P.Swipe)
    {
        if (AdvanceSwipe(P,Dt))
        {
            if (SeatRules[I].StealPower>0) P.Lock=P.Whiff+=.20f;
            // Logging only: a pass-lane swipe whiff, not a reach on a handler (hits log as FRAME PASS tip).
            if (Harness) COURT_REPORT(TEXT("FRAME SWIPE id=%d live=%.3f reacher=%d outcome=missed"),Id,Live,I);
            Event(TEXT("REACH MISSED"), I);
        }
        return;
    }
    if (P.Air)
    {
        if (Phase==EPlay::Shot && PendingBlock.Player==I && PendingBlock.ClosingMps>0)
        {
            const double MaxM=PendingBlock.ClosingMps*Dt;
            MoveBy(I,(PendingBlock.Feet-P.P).GetClampedToMaxSize(MaxM),MaxM);
        }
        else
        {
            const float Fly=FMath::Clamp(P.Air+Dt-Windup(P),0.f,Dt);
            MoveBy(I,P.Stride.GetClampedToMaxSize(AirSpeed(P))*Fly,AirSpeed(P)*Fly);
        }
        if ((P.BoardCarry || P.BlockCarry) && Dt>0) P.Velocity=(P.P-P.Prev)/Dt;
        P.Air += Dt;
        if (P.Air >= AirTime(P))
        {
            P.Air = 0;
            P.Lock = !P.Bite.Clip.IsNone() ? BiteRecovery(P) :
                BlockRecovery(P)+(P.RearClaw?D.MoveRecoveryS:0);
            P.BoostedBlock=false;
            P.NormalJump=false;
            P.RearClaw=false;
            P.BlockPeakS=0;
            P.BlockTrimM=0;
            if (Passives && !P.JumpBlocked)
                for (int J:RivalOrder(I))
                    if (Data[J].SkillKit()=="Skill_Lantern_Drop" && V2::Distance(P.P,A[J].P)<=2) A[J].Buff=1.5f;
            P.JumpBlocked=false;
        }
        return;
    }
    // A second press can branch out of the fake's recovery. Retain the
    // dead dribble and stick direction for the planted jumper or fade.
    if (Has && P.DeadDribble && (C.Shoot || C.Pass) && HumanControlled(I) && P.Pose=="PumpFake" &&
        P.Lock && !P.Stun && !P.Broken && !P.Whiff && !P.Bowl.StumbleSpan)
        P.Lock=P.PoseTime=0;
    if (P.Lock)
    {
        if (P.Bowl.StumbleSpan>0) { BowlStep(I,Dt); return; }
        if (P.FadePickup.Follow && P.Pose=="Fadeaway" && !P.Stun && !P.Broken && !P.Whiff && Dt>0)
        {
            const V2 Start=P.P;
            P.Velocity=Previous;
            Sweep(I,Previous*Dt,Dt);
            P.Velocity=(P.P-Start)/Dt;
            return;
        }
        if (P.HookCarryS>0 && Dt>0)
        {
            // Keep the release tangent, then load the landing over the last six frames.
            const double Left=P.HookCarryS, Step=FMath::Min(Left,double(Dt));
            const double Brake=FMath::Min(1.,(Left-.5*Step)/.1);
            const double Prior=FMath::Min(1.,(Left+.5*Step)/.1);
            HookStep(*this,I,Previous*(Brake/Prior),float(Step));
            P.HookCarryS=Left-Step>UE_KINDA_SMALL_NUMBER ? float(Left-Step) : 0.f;
            if (!P.HookCarryS) P.Velocity={};
            return;
        }
        if ((P.BoardCarry || P.BlockCarry) && !P.Stun && !P.Broken && !P.Whiff)
        {
            P.Velocity=Motor(I,Previous,{},Dt,false);
            MoveBy(I,P.Velocity*Dt,P.Velocity.Size()*Dt);
            return;
        }
        if (P.Whiff || P.Broken)
        {
            P.Velocity =
                C.Move * Speed(I) * (P.Broken ? T.StumbleSpeedScale : T.Slow);
            MoveBy(I,P.Velocity*Dt,Speed(I)*Dt);
        }
        return;
    }
    if (P.Reach)
    {
        P.Reach -= Dt;
        if (P.Reach <= .0001f)
        {
            Steal(I);
            if (P.Whiff && SeatRules[I].StealPower>0)
            {
                P.Lock=P.Whiff+=.20f;
                if (P.Retreat>0) P.Retreat+=.20f;
            }
        }
        return;
    }
    P.Broken = false;
    if (Has && P.CardHopActive)
    {
        AdvanceStepBack(I,Dt,true);
        return;
    }
    using ETake=SigMoves::ETake;
    ETake Take=ETake::Auto;
    const bool EquippedPick=C.Pick && SeatRules[I].HandleMode && !Ultimate;
    if (Has && C.Spin && !C.Pick && HumanControlled(I))
    {
        if (C.Spin==2)
        {
            // A retreat wrap uses the regular behind-the-back timing and cooldown.
            C.Spin=0;
            C.Pick=true;
            C.Take=ETake::Behind;
            C.Flick=(P.P-Rim(Team)).GetSafeNormal();
            C.SigHeld=false;
        }
        else C.Flick=SpinDirection(I,C.Spin);
    }
    if (Has && C.Pick && !C.Pass && !C.Shoot && !C.Jump && !C.Ultimate)
    {
        const auto& Mark=A[NearestOpponent(I)];
        const V2 Delta=Mark.P-P.P, Toward=Delta.GetSafeNormal();
        const bool Directed=C.Move.Size()>=T.InputMin;
        const V2 Aim=C.Move.GetSafeNormal();
        // Carry the button override through buffered chains. Explicit stick
        // takes and their return flicks retain the original control scheme.
        if (EquippedPick)
        {
            C.Take=ETake::Equipped;
            C.Spin=0;
            C.SigHeld=false;
        }
        else if (SeatRules[I].ForceSpin && !Ultimate)
        {
            C.Take=ETake::Spin;
            C.SigHeld=false;
        }
        if (C.Take!=ETake::Auto)
        {
            // Shared context picker (ContextPicker.h): the AI's chosen take with its previewed flick
            // and spin. A missing direction falls back as for B.
            Take=C.Take;
            if (C.Flick.Size()<T.InputMin && !C.Spin)
                C.Flick=Directed ? Aim : (Rim(Team)-P.P).GetSafeNormal().GetRotated(P.Left ? 90. : -90.);
            if (Take==ETake::Spin && !C.Spin) C.Spin=(Toward^C.Flick)>0 ? 1 : -1;
            if (C.Spin) C.Flick=SpinDirection(I,C.Spin);
        }
        else
        {
            Take=SigMoves::Pick(Previous.Size(),FMath::Clamp(Aim|Toward,-1.,1.),Delta.Size(),Mark.Velocity|Toward,Directed);
            // Keep the contextual dribble button responsive on a straight drive.
            if (Take==ETake::Spin && !T.Spin.Enabled) Take=ETake::Quick;
            C.Flick=Directed ? Aim : (Rim(Team)-P.P).GetSafeNormal().GetRotated(P.Left ? 90. : -90.);
            if (Take==ETake::Spin)
            {
                C.Spin=(Toward^Aim)>0 ? 1 : -1;
                C.Flick=SpinDirection(I,C.Spin);
            }
        }
        if (Harness) UE_LOG(LogTemp,Display,TEXT("B CONTEXT actor=%d speed=%.2f band=%s dot=%.2f gap=%.2f retreat=%.2f take=%s"),
            I,Previous.Size(),SigMoves::BandName(SigMoves::Band(Previous.Size())),Directed ? Aim|Toward : 0.,
            Delta.Size(),Mark.Velocity|Toward,SigMoves::TakeName(Take));
    }
    // A right-stick flick is always the single crossover (CONTROLS.md, BF1 ruling 18 Dec): the
    // defender-reactive takes belong to B only. It plays Animator 14's OB_DoubleCross take, which
    // a flick back returns as the double crossover. Human seats; the AI's flicks keep their picks.
    if (Has && !C.Pick && !C.Spin && C.Flick.Size()>=T.InputMin && ((Basics || LocalTeams) ? !Cpu[I] : I==Selected))
        Take=ETake::DoubleCross;
    // LT + B with an authored signature dribble equipped replaces the context take. StartCross
    // falls back to it if the Signature Move cannot be paid for.
    const ETake Context=Take;
    const int8 ContextSpin=C.Spin;
    if (Has && C.Pick && C.SigHeld && TeamOf(I)==Team && Take!=ETake::Auto)
    {
        // A traced take (InAndOut) plays through the normal handle path with the edge.
        const auto* Def=SigMoves::FindMove(SigSlots(I).BId);
        const ETake Own=SigDribble(I) ? ETake::Sig : Def && Def->Kind==SigMoves::EMove::Handle && Def->Clip.IsNone() &&
            RatedHandle(Data[I].Handle,Data[I].AppliesHandlePenalty(P.ForwardRig))>=Def->MinHandle ? Def->Take : ETake::Auto;
        if (Own!=ETake::Auto)
        {
            Take=Own;
            C.Spin=0;
            if (C.Flick.Size()<T.InputMin) C.Flick=(Rim(Team)-P.P).GetSafeNormal();
        }
    }
    // Optional right stick: a flick back to the other side before a stick crossover exits
    // returns it as one double crossover (Animator 14's double-crossover timing contract).
    if (!Has) P.DoubleSide=0;
    if (Has && P.CrossAge && P.StickCross==1 && !P.DoubleSide && !C.Pick && !C.Spin && C.Flick.Size()>=T.InputMin &&
        SigMoves::StickTake(P.MoveClip) && P.CrossAge<MoveTiming(P.MoveClip).ChainCancelEndS)
    {
        const V2 In=(Rim(Team)-P.P).GetSafeNormal();
        if ((In^C.Flick)*(In^P.Stride)<0)
        {
            P.DoubleSide=(In^C.Flick)>0 ? 1 : -1;
            C.Flick={};
        }
    }
    if (Has && (P.CrossAge || P.Lay) && (P.Link.Queued || !P.Link.Clip.IsNone() || TryChain(I,C,Take) || BufferChain(I,C,Take)))
    {
        AdvanceChain(I,Dt);
        return;
    }
    // 3v3 (Critic b0018): a human B during a won move's bonus step cuts the step and plays now.
    if (Has && P.Extra && !P.CrossAge && C.Pick && HumanControlled(I) && !C.Pass && !C.Shoot &&
        Live-P.LastCross>=T.CooldownS-.0001f) P.Extra=0;
    if (Has && (P.CrossAge || P.Extra))
    {
        const bool Bonus=P.Extra>0 && P.DrivingCross;
        CrossMove(I, Dt);
        if (P.RetreatWaitS>=0 && !P.CrossAge && !P.Extra) P.CancelRetreat();
        // Winning the read pays for one forced stride. If the stick has
        // cut back by the plant, don't carry that stride backwards into
        // free steering. Leave a running exit and a neutral coast alone.
        if (Bonus && !P.Extra && Phase==EPlay::Carry && Owner==I && C.Move.SizeSquared()>.04)
        {
            const double Against=-(C.Move.GetSafeNormal()|P.Velocity.GetSafeNormal());
            P.Velocity*=1.-FMath::SmoothStep(.10,.65,Against);
        }
        // The return: buffered, it commits at the take's chain-cancel marker; later, on the
        // flick's frame. Same clip, clock, read and exposure; it restores the starting hand.
        if (P.DoubleSide && P.CrossAge && P.StickCross==1 && Phase==EPlay::Carry && Owner==I && AtChainCancel(I))
            ReturnCross(I);
        return;
    }
    if (Has && (P.Lay || P.Hold))
    {
        if (P.Lay || P.Finish==EFinish::Jumper || P.FadePickup.GripZ>0 || P.PostTurnS>0) P.Velocity=Previous;
        HandleShot(I, C, Dt);
        return;
    }
    if (P.Hold && Has)
    {
        P.Hold += Dt;
        if (C.Release || P.Hold+.0001f >= ShotLimit(I))
            Shoot();
        return;
    }
    using ESig=SigMoves::EMove;
    const auto Slots=C.SigHeld && TeamOf(I)==Team ? SigSlots(I) : SigMoves::FSlots{};
    const bool HookPress=Has && RunningHookPress(I,C);
    const bool Running=Has && P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook;
    if (Running && Dt>0)
    {
        // Spend the approach on the plant, retaining 13% through flight.
        // Ratios use the last swept velocity so contact cannot restore speed.
        const auto Pace=[](double S) { return .13+.87*FMath::Max(0.,1.-S/.11); };
        const auto TurnIn=[](double S) { return FMath::SmoothStep(7.,16.,60.*S); };
        const double A=P.Post.Age, B=A+Dt;
        const double Angle=(P.Left ? 18. : -18.)*(TurnIn(B)-TurnIn(A));
        // Sweep before PostUp so Shoot sees the final step at the real origin.
        HookStep(*this,I,SeatRules[I].KeepHookMomentum ? Previous : Previous.GetRotated(Angle)*(Pace(B)/Pace(A)),Dt);
    }
    if (Has && (P.Post.Active || C.Post) && PostUp(I,C,Dt))
    {
        if (HookPress && P.Post.Hook && RunningHookStride(I,C,Previous))
        {
            // Outside palm, inside support. Keep the carry hand on the center line.
            const double Lane=Rim(Team).GetSafeNormal()^(Rim(Team)-P.P);
            if (FMath::Abs(Lane)>UE_KINDA_SMALL_NUMBER) P.Left=Lane>0;
            P.ScoreStyle=EScoreStyle::RunningHook;
            HookStep(*this,I,Motor(I,Previous,{},Dt,false),Dt);
        }
        if (Running && Phase==EPlay::Shot && Owner==I && Scoop && !P.Velocity.IsNearlyZero())
        {
            const auto& Flight=SeatRules[I].HookFlight;
            P.HookCarryS=Flight.Rise>0 ? Flight.Land()-Flight.Release+.1f : HookLandingS;
        }
        if (C.Jump && P.Post.Active && Slots.Y==ESig::Post) ActivateSig(I,Slots.Y);
        return;
    }
    if (!P.Post.Active)
    {
        P.SigMove={};
        P.SigId=NAME_None;
    }
    if (C.Ultimate)
    {
        if (!Commit(I, C.Move))
            Reject(I, TEXT("ULT NOT READY"));
        return;
    }
    if (C.Jump)
    {
        BeginJump(I,C.Move,Dt,false,Previous);
        // A rebounder can plant into a vertical jump but cannot erase the
        // approach. Keep room both for the flight and the braking step.
        const bool Board=(Phase==EPlay::Shot && !Rising()) || (Phase==EPlay::Loose && ReboundAvailable);
        if (Board && !Basics && !HumanControlled(I) && !P.RearClaw &&
            Runout[I].Kind==FRunout::None && P.NormalJump && C.Move.IsNearlyZero() &&
            (P.Route==ERoute::Box || P.Route==ERoute::Crash) && !Previous.IsNearlyZero())
        {
            const V2 Ahead=Previous.GetSafeNormal();
            const double Cap=FMath::Min(Previous.Size(),FMath::Min(double(T.JumpSpeed),Braking(I)*T.Land));
            const double Span=T.Jump+T.Land*.5;
            auto Runway=[&](V2 Dir,bool& Crossing)
            {
                double Room=Cap*Span;
                auto Allow=[&](V2 Gap)
                {
                    const double Along=Gap|Dir, Side=Gap^Dir;
                    if (Along<=0 || FMath::Abs(Side)>=T.Body) return;
                    Room=FMath::Min(Room,FMath::Max(0.,Along-FMath::Sqrt(T.Body*T.Body-Side*Side)));
                };
                for (int J:Players())
                {
                    const auto& Q=A[J];
                    if (J==I || Q.Down || OffCourt(J)) continue;
                    Allow(Q.P-P.P);
                    if (!Q.BoardCarry || !(Q.Air || Q.Lock)) continue;
                    // Reserve the rest of an earlier jumper's flight and
                    // brake. Their current feet alone can leave a false gap.
                    const V2 V=Q.Air ? Q.Stride : Q.Velocity;
                    const float Flight=Q.Air ? FMath::Max(0.f,AirTime(Q)-Q.Air) : 0.f;
                    const double Before=Room;
                    Allow(Q.P-P.P+V*Flight+V.GetSafeNormal()*StopDistance(J,V.Size()));
                    Crossing|=Room<Before;
                }
                return Room/Span;
            };
            bool Crossing=false;
            V2 Carry=Ahead*Runway(Ahead,Crossing);
            if (Crossing)
            {
                // Redirect at the plant only if a free shoulder preserves
                // more of the incoming stride. Never steer once airborne.
                const V2 Across=V2(-Ahead.Y,Ahead.X)*(T.Body/T.Separate);
                for (double Side:{-1.,1.})
                {
                    const V2 Dir=(Ahead+Across*Side).GetSafeNormal();
                    const V2 Bend=Dir*Runway(Dir,Crossing);
                    if ((Bend|Ahead)>(Carry|Ahead)) Carry=Bend;
                }
            }
            P.Stride=HoopsAI::CourtVelocity(*this,I,Carry,T.Jump);
            P.BoardCarry=!P.Stride.IsNearlyZero();
            P.Velocity=P.Stride;
            MoveBy(I,P.Stride*Dt,P.Stride.Size()*Dt);
        }
        if (Runout[I].Kind==FRunout::Closeout && P.Air)
        {
            // Keep the chosen block target and take the approach through
            // the jump. A lateral contest can redirect the landing.
            auto& R=Runout[I];
            R.Travel=Motor(I,R.Travel,{},Windup(P),false);
            if ((P.Stride|R.Travel)>0) R.Travel=P.Stride.GetSafeNormal()*R.Travel.Size();
        }
        if (P.Air && Slots.Y==ESig::Board && (Phase==EPlay::Shot || Phase==EPlay::Loose || Phase==EPlay::Dunk))
        {
            ActivateSig(I,Slots.Y);
            if (P.SigMove==ESig::Board && P.Takeoff>=0) P.Takeoff+=SigMoves::Edges().BoardFrames;
        }
        return;
    }
    if (Has && C.Pass)
    {
        if (!C.Lob && IsTeammate(I,CommandReceiver(I,C))) ActivateSig(I,Slots.A);
        Deliver();
        return;
    }
    // Turbo drive rule: a player's X during a rim attack keeps driving and finishes on arrival.
    // RimPress < 0 marks a finish that press launched; any other carry frame clears it. The AI
    // presses when the same FinishNow rule says so, so its press is never held back.
    const bool Pad = (Basics || LocalTeams) ? !Cpu[I] : I == Selected;
    // Judge the press on the carried run, not the velocity this frame has already cleared.
    const V2 Moving = P.Velocity;
    P.Velocity = Previous;
    if (!Has)
        P.RimPress = 0;
    else if (!P.Hold && !P.Lay)
    {
        if (P.RimPress > 0)
        {
            P.RimPress -= Dt;
            if (P.RimPress <= 0 || FinishNow(I, C))
            {
                C.Shoot = true;
                P.RimPress = -1;
            }
        }
        else
        {
            P.RimPress = 0;
            if (C.Shoot && Pad && C.ShotTravel.IsNearlyZero() && !P.DeadDribble && !FinishNow(I, C))
            {
                P.SigBuffered=C.SigHeld;
                P.RimPress = RimPressS;
                C.Shoot = false;
            }
        }
    }
    // Price a legal retreat on the entry stride. Use the ordinary motor,
    // pressure and live bounce until FBeat actually reaches a palm.
    auto& Pickup=P.FadePickup;
    const bool Grip=DribbleBeat.Phase>=.36f && DribbleBeat.Phase<=.64f;
    // A held entry with no running beat has no stroke to reintegrate.
    if (Has && C.Shoot && C.ScoreMove && Dribbling && (!Grip || DribbleBeat.Hz>0) && !HandleBeat.Linked &&
        (!HandleBeat.Valid() || HandleBeat.Study==10) && MidRangeDrive(I,C)==EMidDrive::None &&
        ScoreRequest(I,C,Choose(I,C))==EScoreStyle::OneLegFade)
    {
        Pickup.Waiting=true;
        Pickup.Descending=DribbleBeat.Phase>.64f;
        Pickup.Away=C.Move;
        Pickup.EntryMps=FMath::Max(0.,-(Previous|C.Move.GetSafeNormal()));
        C.Shoot=false;
    }
    if (Has && Pickup.Waiting)
    {
        if (C.Release && !Pickup.EdgeS) Pickup.EdgeS=Pickup.WaitS;
        if (Grip)
        {
            Pickup.Waiting=false;
            // Braking pays a fraction of the read. The grounded reach can
            // cover that same interval only on the remaining fraction.
            const double Against=FMath::Max(0.,-(Previous|Pickup.Away.GetSafeNormal()));
            const float Paid=Pickup.EntryMps>UE_KINDA_SMALL_NUMBER ?
                float(FMath::Clamp(1.-Against/Pickup.EntryMps,0.,1.)) : 1.f;
            const float Prepared=T.ReadTime*Paid+Pickup.ReachS*(1.f-Paid);
            Pickup.ReadS=FMath::Min(Pickup.WaitS,FMath::Min(T.ReadTime,Prepared));
            Pickup.GripOffset=Ball-P.P;
            Pickup.GripZ=Z;
            C.Move=Pickup.Away;
            C.Shoot=true;
        }
        else
        {
            // After a downstroke, start reaching when the rising ball is
            // within one radius of the ordinary pocket. Still a live dribble.
            if (Pickup.Descending && DribbleBeat.Phase<.36f && !Height(I) &&
                Z*100>=116-23*DribbleBeat.Push()-2*CarryBounce::RadiusCm)
                Pickup.ReachS+=Dt;
            Pickup.WaitS+=Dt;
            Pickup.Load=FMath::SmoothStep(0.f,T.ReadTime,Pickup.WaitS);
        }
    }
    P.Velocity = Moving;
    if (retreat)
    {
        C.Shoot=true;
        C.ScoreMove=false; // A buffered step is never a fresh fade request.
    }
    if (Has && C.Shoot)
    {
        P.Velocity = Previous;
        if (P.RimPress<0) C.SigHeld=P.SigBuffered;
        P.SigBuffered=false;
        HandleShot(I, C, Dt);
        if (retreat && P.Hold && P.Finish==EFinish::StepBack)
            P.ScoreStyle=EScoreStyle::BetweenRetreat;
        return;
    }
    // A catch fake leaves the first dribble available. After a pickup, keep
    // the pivot until a pass or finish above actually releases the ball.
    if (Has && P.DeadDribble)
    {
        P.Velocity={};
        P.Bowl.Touch.Driving=false;
        Turn(P,Rim(Team),Dt);
        return;
    }
    if (Has && (C.Spin || C.Flick.Size() >= T.InputMin) && Live - P.LastCross >= T.CooldownS - .0001f)
    {
        // Human seats, and an AI's context-picked DoubleCross (ContextPicker.h), whose return flick
        // the AI supplies; other AI crossovers never pair into a double.
        const bool Stick=(!C.Pick && ((Basics || LocalTeams) ? !Cpu[I] : I==Selected)) ||
            (C.Pick && !C.Spin && Take==ETake::DoubleCross);
        if (P.StepBackCard && !C.Spin && (!C.Pick || (Take==ETake::Back && !C.Turbo && Slots.B==ESig::Empty)))
        {
            P.Velocity=Previous;
            BeginStepBack(I,C.Flick,true);
        }
        else
        {
            P.Velocity=Previous;
            if (C.Pick && Take!=ETake::DirectQuick && !EquippedPick) ActivateSig(I,Slots.B,C.Turbo && CanBlowBy(I) ? DefenseRules.BlowByCost : 0.f);
            if (C.Pick && Take!=Context && P.SigMove!=ESig::Handle)
            {
                Take=Context;
                C.Spin=ContextSpin;
                if (C.Spin) C.Flick=SpinDirection(I,C.Spin);
            }
            const bool between=!Stroke.Requested && Split.I<0 && C.ScoreMove && C.Pick && Take==ETake::DirectQuick &&
                HumanControlled(I) && P.Free() && !P.Stun && !P.Post.Active && !C.Post &&
                C.Take==ETake::DirectQuick &&
                (C.ContextFamily==SigMoves::EFamily::None || C.ContextFamily==SigMoves::EFamily::Dribble) &&
                !C.ScoreConflict() && !C.SigHeld && !C.Shoot && !C.ShootHeld &&
                !P.Landing && !P.Sealed && !P.Committed && !P.RimPress && !P.Link.Queued && P.Link.Clip.IsNone() &&
                !Ultimate && !Oop && !Freeze && !HoldFrame && !StopLeft && !LegendaryFrozen() &&
                D.Handle>=T.Drive.EliteHandle && P.FinishClip.IsNone() && Height(I)<=UE_KINDA_SMALL_NUMBER;
            StartCross(I,C.Flick,false,false,C.Spin,C.Turbo,Take,between);
            if (between && P.CrossAge && I==Owner && Phase==EPlay::Carry)
                P.ScoreStyle=EScoreStyle::BetweenRetreat;
            if (C.Pick && !EquippedPick && Take!=ETake::DirectQuick && P.CrossAge && !C.Spin && I==Owner)
            {
                const auto& Marker=A[NearestOpponent(I)];
                const V2 Toward=(Marker.P-P.P).GetSafeNormal(), Aim=C.Move.GetSafeNormal();
                const uint8 Study=CarryStudy::Select(Take,Aim|Toward,FMath::Abs(Aim^Toward),
                    (Previous|Toward)<-.25,Marker.Velocity.Size()<.4,!Marker.Stance,P.Repeat);
                // Respect kit replacements and signature hand ownership.
                if (Study && P.MoveClip.ToString().StartsWith(FString(TEXT("OB_"))+SigMoves::TakeName(Take)+TEXT("_")))
                    HandleBeat.Study=Study;
            }
            if (P.CrossAge>0 && Stick) P.StickCross=C.Spin ? 2 : 1;
            P.Velocity={};
            if (P.CrossAge && P.DrivingCross && !P.CrossEntryMps.IsNearlyZero() && Dt>0)
            {
                const V2 Start=P.P;
                Sweep(I,P.CrossEntryMps*Dt,Dt);
                if (P.CrossAge && !P.Stun) P.CrossEntryMps=P.Velocity=(P.P-Start)/Dt;
            }
        }
        if (P.CrossAge && C.Pick && C.ContextFamily==SigMoves::EFamily::Dribble && !HumanControlled(I))
            HoopsAI::RecordHandle(*this,HoopsAI::FPlanRead(*this,I),C);
        return;
    }
    // Regain footwork before another swipe. Discard presses during recovery.
    if (TeamOf(I) != Team && C.Reach && !P.Retreat)
    {
        if (Phase == EPlay::Pass && D.ReplacesMove == "Poke:Swipe" &&
            (C.Move.GetSafeNormal() | (Ball - P.P).GetSafeNormal()) >= .6)
        {
            P.Swipe = UE_SMALL_NUMBER;
            if (SeatRules[I].StealPower>0) ++SeatEvents[I].Steal;
        }
        else if (Phase == EPlay::Carry || Phase == EPlay::Tell || Phase == EPlay::Pass)
        {
            P.Plant = 0;
            P.Reach = T.Poke;
            if (SeatRules[I].StealPower>0) ++SeatEvents[I].Steal;
            P.Victim = Owner;
            auto& Cooldown=TeamReach[TeamOf(I)];
            P.PressureReach=C.PressureReach;
            if (P.PressureReach) { Cooldown=T.TeamDelay; Event(TEXT("POKE"),I); return; }
            P.TrapReach=Trap.Handler>=0 && Trap.Helper<0 && TrapContact(I) &&
                (Cooldown || (!HumanControlled(I) && !CanPoke(I,A[Owner].P,T.Poke)));
            if (P.TrapReach)
            {
                Trap.Helper=I;
                if (!Cooldown) Cooldown=T.TeamDelay;
            }
            else
            {
                if (!Cooldown && Phase==EPlay::Carry && V2::Distance(P.P,A[Owner].P)<=T.StealRange)
                    for (int J:Opponents(Owner))
                        if (TrapPair(I,J)) { Trap={Owner,I}; break; }
                Cooldown=T.TeamDelay;
            }
            Event(TEXT("POKE"), I);
        }
        return;
    }
    if (C.Palm && TeamOf(I) != Team)
        P.Palm = T.PalmTime;
    // Read containment with the incoming velocity, before reactions or the motor move either body.
    if (Has && C.Turbo && !P.Sealed && !P.DeadDribble && P.Free())
    {
        P.Velocity=Previous;
        DefensiveContact::DriveStart(*this,I,C.Move);
        P.Velocity=Moving;
    }
    else P.Bowl.Touch.Driving=false;
    // The retreat stick already selected a fade. Do not spend it twice on
    // a new exit dribble. Existing reactions and the contact sweep still run.
    if (Has && (!Pickup.Waiting || !P.GuardState.Reaction.Clip.IsNone()) &&
        ThreatState.Move!=TripleThreat::EMove::Retreat && HandlerReaction(I,C.Move,Previous,Dt)) return;
    bool Slide = P.Stance > 0 && TeamOf(I) != Team;
    const bool Burn = !Slide && !P.Sealed && C.Turbo && CanSprint(I) && !C.Move.IsNearlyZero();
    // A held trigger spends fuel through the turn. Only the forward
    // push gets sprint pace, even on the tick after a turnover or catch.
    const bool Run = P.Sprinting = Burn && RunReady(P,C.Move,Previous);
    float PaidSeconds=Dt;
    if (FirstStepEnabled && Run)
    {
        if (C.Move.SizeSquared()>=.64 && FirstStepReady(I,Previous.SizeSquared(),WasRunning))
            P.LaunchAt=Live;
        PaidSeconds=float(FirstStep::Cost(Live-P.LaunchAt,Dt));
    }
    double PaceScale=1.;
    if (Run && Rules.SprintMode)
    {
        if (!Sprint.SprintHeld)
        {
            Sprint.SprintHeld=true;
            if (Rules.SprintMode==2 || Sprint.BurstCooldown<=UE_KINDA_SMALL_NUMBER)
            {
                ++Sprint.Sprint;
                if (Rules.SprintMode==1) Sprint.BurstCooldown=2.5f;
            }
            else Sprint.SprintAge=.5f; // A second tap cannot recover a cancelled burst.
        }
        if (Rules.SprintMode==1)
        {
            // The burst clock runs even while turning. Holding RT after the
            // boost expires continues a regular sprint without retriggering.
            if (Sprint.BurstCooldown>2.f && Sprint.SprintAge<.5f)
                PaceScale+=Rules.SprintPower;
        }
        else
        {
            PaceScale=FMath::Lerp(.85f,1.f+Rules.SprintPower,FMath::Min(1.f,Sprint.SprintAge/1.25f));
        }
        Sprint.SprintAge+=Dt;
    }
    if (Burn && Rules.SprintMode==2) PaidSeconds*=1.f-Rules.SprintPower;
    if (Burn)
        Spend(I, PaidSeconds * T.SprintCost * SeatRules[I].SprintCostScale * (Passives && D.SkillKit()=="Skill_Afterburn" && TeamOf(I)==Team && Live-ControlAt<=4?.5f:
            Passives && D.SkillKit()=="Skill_Talon_Swoop" && TrioSkills::TrailsRunner(*this,I) && (C.Move|(Rim(Team)-P.P))>0?.7f:1.f));
    // Every ordinary step uses the same acceleration and pace cap, even in stance.
    const double Speed = this->Speed(I,Run) * PaceScale * (Slide && D.MoveSpeedScale>0?D.MoveSpeedScale:1);
    // A pad stick's deflection maps to speed through the stick curve; AI, scripts and keys stay linear.
    const V2 Desired = (C.Analog ? FStickCurve::Get().Shape(C.Move) : C.Move.GetClampedToMaxSize(1)) * Speed;
    const bool PaidSlide=Slide && IsLockedDown(I);
    const V2 Lateral(-P.Face.Y,P.Face.X);
    const V2 Boost=PaidSlide ? Lateral*((Desired|Lateral)*(DefenseRules.LockSpeedScale-1)) : V2::ZeroVector;
    V2 Target=Slide ? DefenseRules.LimitSlide(P.Face,Desired+Boost,PaidSlide) : Has ? AngleDrive(I,Desired) : Desired;
    // Assisted travel is a motor target, never a correction to the world position.
    // Cap the resultant diagonal as well as the lateral component.
    const auto& G=P.GuardState;
    if (Slide && (G.Assisting || IsLockedDown(I)))
    {
        const float Cap=G.SealLeft>0 ? DefenseRules.SealCapMps :
            G.SwingLeft>0 ? DefenseRules.SwingCapMps : DefenseRules.ShuffleCapMps*(PaidSlide ? DefenseRules.LockSpeedScale : 1.f);
        Target=Target.GetClampedToMaxSize(Cap);
    }
    if (!Slide) Target=FootSpeed(P.Face,Target,I);
    // Near a boundary, braking from an outward run can still cross
    // it after the user has turned back in. Discard just that component
    // of momentum. Outward input still incurs the normal turnover.
    if (Has && I==PossessionReceiver && Pad)
    {
        auto BrakeAtLine=[&](double At,double Extent,double Stick,double& SpeedAxis)
        {
            if (FMath::Abs(At)>=Extent-T.Decision.ArrivalM && At*Stick<0 && At*SpeedAxis>0)
                SpeedAxis=0;
        };
        BrakeAtLine(P.P.X,T.Length*.5,Desired.X,Previous.X);
        BrakeAtLine(P.P.Y,T.Width*.5,Desired.Y,Previous.Y);
    }
    if (Has && ThreatState.Move!=TripleThreat::EMove::None)
        TripleThreatMotion::LimitTarget(*this,Dt,Target);
    P.Velocity=Motor(I,Previous,Target,Dt,Run);
    if (Has && Pickup.Waiting && Pickup.EntryMps>Speed && !Pickup.EdgeS)
    {
        // A sprint reversal has to shed the opposing component by takeoff.
        // Add only the missing longitudinal impulse to the live motor.
        const V2 Away=Pickup.Away.GetSafeNormal();
        const double Into=-(Previous|Away);
        if (Into>0)
        {
            const double Exit=T.FadeTravel/(T.Perfect-T.ReadTime);
            const double Required=(Pickup.EntryMps+Exit)/Pickup.SupportS;
            const double Brake=FMath::Min(Pickup.MaxBrake,FMath::Max(PlantBrake(I,Into),Required));
            const double Need=FMath::Min(Into,Brake*Dt);
            const V2 Change=P.Velocity-Previous;
            const V2 Firm=Change+Away*FMath::Max(0.,Need-(Change|Away));
            P.Velocity=Previous+Firm.GetClampedToMaxSize(Pickup.MaxBrake*Dt);
        }
    }
    if (!Has && TeamOf(I)==Team) DefensiveContact::Cut(*this,I,P.Velocity);
    if (P.Bowl.SlowLeft>0) P.Velocity=P.Velocity.GetClampedToMaxSize(P.Bowl.CarryMps);
    // Stance caps the target above. An incoming sprint still has to brake
    // into that stance. The paid boost only helps a new lateral push.
    if (PaidSlide && (Previous|Lateral)*(Target|Lateral)>=0 &&
        FMath::Abs(Target|Lateral)>FMath::Abs(Previous|Lateral))
    {
        const double Extra=(Motor(I,Previous,Target,Dt*DefenseRules.LockAccelScale,Run)-P.Velocity)|Lateral;
        P.Velocity+=Lateral*Extra;
    }
    if (P.Sealed)
        P.Velocity = P.Velocity.GetClampedToMaxSize(1.2*RunScale(I));
    if (Has)
    {
        P.Idle = P.Velocity.Size() <= T.IdleMaxMps ? P.Idle + Dt : 0;
        if (P.Idle >= T.IdleResetS)
            P.LastCross = -100;
    }
    // Reserve stopping distance before the unbounded Next projection can
    // whistle a turnover. Keep the tangential and inward axes responsive.
    const bool Chase=!Pad && TeamOf(I)!=Team && Plans[I].Id==Id && Plans[I].ChaseShot &&
        (Phase==EPlay::Carry || Phase==EPlay::Pass || Phase==EPlay::Shot) && C.Palm;
    if (Chase)
    {
        auto& R=Runout[I];
        const double Pace=P.Velocity.Size();
        const V2 End=P.P+P.Velocity*Dt+P.Velocity.GetSafeNormal()*StopDistance(I,Pace);
        if (Pace>T.DriveSpeed && Bound(End)!=End)
        {
            R.Kind=FRunout::Closeout;
            R.Travel=P.Velocity;
        }
        else if (R.Kind==FRunout::Closeout) R={};
    }
    // A straight run at the basket can use the gather and the landing
    // space. Keep the ball inside for every step before release.
    const V2 In=Rim(Team)-P.P;
    const bool Finishing=Has && !Pad && In.Size()<=DunkLimits.RimAttackM &&
        (P.Velocity.GetSafeNormal()|In.GetSafeNormal())>T.Cone &&
        P.P+P.Velocity*Dt==HoopsAI::CourtTarget(*this,P.P+P.Velocity*Dt);
    // A genuine hard close may spend the sideline inset. Applying the
    // routine stop buffer even one tick early would erase the overrun.
    if ((!Pad || ProtectCarrier(I)) && !Finishing && !Chase)
        P.Velocity = HoopsAI::CourtVelocity(*this, I, P.Velocity, Dt);
    V2 Next = P.P + P.Velocity * Dt;
    if (Has)
    {
        if (Sweep(I, P.Velocity * Dt, Dt))
            return;
        if (Next != Bound(Next))
        {
            if (PassBoundary::Recording(*this))
                COURT_REPORT(TEXT("COURT EXIT id=%d live=%.3f actor=%d hero=%s control=%s selected=%d next=%.3f,%.3f velocity=%.3f,%.3f"),
                    Id,Live,I,*Data[I].Id.ToString(),PassBoundary::Control(*this,I),Selected,Next.X,Next.Y,P.Velocity.X,P.Velocity.Y);
            Ball = Next;
            Event(TEXT("OUT OF BOUNDS"), I);
            Break(I);
            Restart(1 - Team,false,false,true);
            SetBoundaryDefense();
        }
    }
    else
        Sweep(I, P.Velocity * Dt, Dt);
}


void FMatch::StartCross(int I,V2 Flick,bool Chained,bool PreviewOnly,int8 Spin,bool TurboHeld,SigMoves::ETake Take,bool DirectBetween)
{
    if (!T.Spin.Enabled && !SeatRules[I].ForceSpin && (Spin || Take==SigMoves::ETake::Spin) &&
        !(Spin && HumanControlled(I) && !PreviewOnly)) return;
    auto& P=A[I];
    const auto& D=Data[I];
    // Separate crossovers inside ResetGapS expose the ball, unless the chain rolls clean: in 3v3 a
    // chance rising smoothly with Handle (DribbleRead::CleanChainChance) of no repeat penalty at all.
    const bool Chain = Live - P.LastCross <= T.ResetGapS + .0001f;
    // A preview (AI planning) draws nothing and expects the likelier result.
    const float Clean = Chain ? DribbleRead::CleanChainChance(*this,I) : 0.f;
    P.CleanChain = Chain && (PreviewOnly ? Clean>=.5f : HandleRolls.FRand()<Clean);
    P.Repeat = Chain && !P.CleanChain;
    if (Spin && SpinClip(Spin,P.Repeat).IsNone())
    {
        UE_LOG(LogTemp,Warning,TEXT("Skipping unavailable spin actor=%d live=%.3f"),I,Live);
        P.Cancel();
        return;
    }
    if (I==Owner && !PreviewOnly) HandleBeat.Study=0;
    P.LastCross = Live;
    P.Idle = 0;
    P.StickCross = P.DoubleSide = 0; // Act marks a stick move after this returns.
    using ETake=SigMoves::ETake;
    const int Mode=Take==ETake::Equipped ? SeatRules[I].HandleMode : 0;
    const float Power=SeatRules[I].HandlePower;
    if (Mode)
    {
        Take=Mode==1 ? ETake::Hesitation : Mode==2 ? ETake::Back : ETake::DirectQuick;
        if (Mode==2 || Mode==3) Flick=Mode==2 ? P.P-Rim(Team) : Rim(Team)-P.P;
        TurboHeld=false; // Do not replace the selected read with the turbo blow-by.
    }
    // Only a paid Signature Move plays the authored take (chains pay in AdvanceChain).
    const SigMoves::FMove* Sig=Take==ETake::Sig && !Spin && P.SigMove==SigMoves::EMove::Handle ? SigDribble(I) : nullptr;
    if (Take==ETake::Sig && !Sig) Take=ETake::Quick;
    // A take no [ContextDribble] row reaches (InAndOut) is Signature-only: unpaid, it is the crossover.
    if (SigMoves::SignatureOnly(Take) && P.SigMove!=SigMoves::EMove::Handle) Take=ETake::Quick;
    // Kit moves replace their [ContextDribble] slot. Every current kit names the crossover.
    const bool CrossSlot=!Sig && Take!=ETake::DirectQuick && SigMoves::Slot(Take)==FName(TEXT("Crossover"));
    if (Take==ETake::DirectQuick)
        Take=DirectBetween ? ETake::Between : ETake::Quick;
    bool Back = Take==ETake::Back || (CrossSlot && !Spin && SigMoves::KitReplaces(D.ReplacesMove,Take) &&
        D.ReplacesMove=="Crossover:StepBack");
    if (Back && Take!=ETake::Auto)
    {
        if (Take!=ETake::Back) Flick=P.P-Rim(Team);
        Take=ETake::Back;
    }
    P.Stride = Back && Take==ETake::Auto ? (P.P - Rim(Team)).GetSafeNormal() : Flick.GetSafeNormal();
    P.TravelM = Back ? 1 : T.TravelM;
    V2 ToHoop=Rim(Team)-P.P, Inward=ToHoop.GetSafeNormal();
    if(CrossSlot && D.ReplacesMove=="Crossover:LongStride" && (P.Stride|Inward)>=D.MoveDot) P.TravelM=D.MoveTravelM;
    if(CrossSlot && D.ReplacesMove=="Crossover:DropStep" && ToHoop.Size()<=D.MoveRangeM &&
        FMath::Abs(Inward^P.Stride)>=T.InputMin)
    {
        P.Stride=Inward.GetRotated(FMath::Sign(Inward^P.Stride)*D.MoveAngleDeg);
        P.TravelM=D.MoveTravelM;
    }
    V2 SigEnd;
    if (Sig && LightsOut::DribbleRoot(Sig->Clip,P.ForwardRig,Sig->EndFrame/30.,SigEnd))
    {
        // The authored path in the attack basis, the same basis Lights Out uses. A left-hand
        // entry mirrors it across the attack line.
        if (P.Left) SigEnd.X=-SigEnd.X;
        const V2 Right(Inward.Y,-Inward.X);
        P.Stride=(Inward*SigEnd.Y+Right*SigEnd.X).GetSafeNormal();
        P.TravelM=SigEnd.Size();
    }
    if (Mode==1) P.TravelM*=1.f-Power;
    if (Mode==2 || Mode==3) P.TravelM*=1.f+Power;
    int J = P.Mark;
    P.TargetMark =
        J >= 0 && (A[J].Free() || A[J].Reach || A[J].Air) && Facing(A[J], P.P) && V2::Distance(A[J].P, P.P) <= T.TargetRangeM ? J
                                                                                                  : -1;
    Odds=BreakChance(I,J,P.Repeat);
    // A clean chain sells harder: break odds rise from EliteHandle to EliteTopHandle.
    if (P.CleanChain) Odds=FMath::Min(100.f,Odds+DribbleRead::Rules().EliteOdds*DribbleRead::Elite(*this,I));
    P.CrossAge = UE_SMALL_NUMBER;
    if (Spin) SelectSpin(I,Spin);
    else OffenseView::BeginCross(*this,I,Take);
    if (DirectBetween && Take==ETake::Between && !Spin && !PreviewOnly && FreeBeat.I==I && Dribbling && DribbleBeat.Hz>0 &&
        HumanControlled(I) && Split.I<0 && (FreeBeat.Origin-Ball).IsNearlyZero() && FreeBeat.Z0==Z &&
        Owner==I && Phase==EPlay::Carry && PalmOwner==I &&
        !HandleBeat.Valid() && !HandleBeat.Linked && !CarryTurn.Active())
    {
        Split={};
        Split.I=I;
        Split.Stage=1;
        Split.MotorLeft=P.Left; Split.Motor=DribbleBeat; Split.MotorDribbling=Dribbling;
        Split.Left=P.Left=FreeBeat.Left;
        Split.V=FreeBeat.V;
        if (DribbleBeat.Phase>=.36f && DribbleBeat.Phase<=.64f)
        {
            // Already attached by the ordinary palm law. No invented bounce.
            Split.Stage=2;
            Split.Contact=Ball;
            Split.ContactZ=Z;
            Split.IncomingZ=FreeBeat.V0;
            FreeBeat={};
            PalmOwner=-1;
        }
        const auto& Profile=MoveTiming(P.MoveClip);
        const auto& Take=HandleRhythm::Takes[HandleRhythm::Find(P.MoveClip)];
        Split.Drop=Profile.FumbleS*(1.f-Take.Keys[1].Frame/Take.Keys[2].Frame);
        Split.Rise=Profile.DurationS*.25f;
    }
    // A spin has its own two-axis path. It still needs to leave the motor
    // with the actual velocity of the last step, including any obstruction.
    P.DrivingCross=(Spin || QuickDrive::CarriesSpeed(P.MoveClip));
    P.CrossEntryMps=P.DrivingCross && !Chained && (Spin || QuickDrive::Uses(P.MoveClip) || SigMoves::StickTake(P.MoveClip))
        ? P.Velocity : V2{};
    // The stick take names its starting hand and never switches in its profile: the single
    // transfers the ball here, and a return restores it.
    if (!Spin && SigMoves::StickTake(P.MoveClip)) P.Left=!P.Left;
    if (PreviewOnly)
    {
        P.GuardState.Pressured=IsContained(I);
        P.CurtainChain=Chained;
        if (Chained) P.Exposed=0;
        return;
    }
    BeginHandle(I,Chained);
    auto& Events=SeatEvents[I];
    Events.GearHandle=Mode!=0;
    if (Mode)
    {
        ++Events.Handle;
        if (Mode==2) Spend(I,5.f);
        if (P.TargetMark>=0)
        {
            const int Mark=P.TargetMark;
            if (Mode==1 && BiteRolls.FRand()<Power) P.Read.Committed=true;
            if (Mode==4 && Turbo(Mark)<=Power*TurboCapacity(Mark))
                P.Read.Committed=P.Read.Severe=true;
        }
    }
    StartDefenseMove(I,TurboHeld);
    DribbleRead::Report(*this,I,TEXT("start"));
    // Signature dribble edge: a stronger roll in the shared blow-by and read resolution.
    if (P.SigMove==SigMoves::EMove::Handle) Odds=FMath::Min(100.f,Odds+SigMoves::Edges().HandleOdds);
    if (Sig)
    {
        Event(Sig->Id.ToString().ToUpper(),I);
        return;
    }
    if (const TCHAR* TakeEvent=SigMoves::EventName(Take))
    {
        Event(TakeEvent,I);
        return;
    }
    Event(Spin ? TEXT("SPIN") : P.MoveClip.ToString().StartsWith(TEXT("OB_Hesitation")) ? TEXT("HESITATION") :
        P.Repeat ? TEXT("WIDE CROSS") : Back ? TEXT("STEP BACK") : TEXT("CROSSOVER"), I);
}

// The double crossover's return in the stick take: no new StartCross, read or handle roll.
// After a won read it only finishes the move, so the ball is not exposed again.
void FMatch::ReturnCross(int I)
{
    auto& P=A[I];
    P.Stride=(Rim(TeamOf(I))-P.P).GetSafeNormal().GetRotated(P.DoubleSide>0 ? 90. : -90.);
    P.DoubleSide=0;
    P.StickCross=3;
    P.Left=!P.Left;
    if (P.Read.Won) P.Read.Finish=true;
    Event(TEXT("DOUBLE CROSSOVER"),I);
}

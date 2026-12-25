#include "Scouting.h"
#include "DriveRead.h"
#include "OffenseView.h"
#include "AIHandle.h"
#include "DribbleRead.h"

namespace HoopsAI
{
FName NextCross(const FMatch &M, int I)
{
    FMatch Preview = M;
    Preview.StartCross(I, Unit(M.Rim(M.Team) - M.A[I].P), M.CanChain(I), true);
    return Preview.A[I].MoveClip;
}

FName GatherClip(const FMatch &M, int I, float Hold)
{
    FMatch Gather = M;
    Gather.A[I].MoveClip = NAME_None;
    for (int J : M.RivalOrder(I))
        for (float Left = Hold; Left > UE_SMALL_NUMBER;)
        {
            const float Dt = FMath::Min(Left, 1 / M.T.Verification.SimulationHz);
            Project(Gather, J, Gather.A[J], Dt);
            Left -= Dt;
        }
    return OffenseView::Pick(Gather, I, "Layup_L", NAME_None);
}

// A Euro is the ordinary moving layup with a defender on the near hip.
// Get outside the body first. The finish itself travels toward the basket.
static bool EuroGather(const FPlanRead &R, FIntent &N, const FLook &Shot)
{
    const auto &M = R.M;
    const auto &T = R.T;
    const auto &P = R.P;
    const V2 In = Unit(R.Hoop - P.P);
    FCommands C;
    C.Shoot = true;
    C.Move = In;
    if ((P.Velocity | In) < T.DriveSpeed || M.Choose(R.I, C) != EFinish::Lay ||
        Deadline(M) <= T.Shot.FinishHoldS + M.MoveTiming("OB_Euro_Step").LayTime + T.Shot.LastReleaseBufferS)
        return false;
    FMatch Gather = M;
    for (int J : R.M.RivalOrder(R.I))
    {
        auto &Q = Gather.A[J];
        for (float Left = T.Shot.FinishHoldS; Left > UE_SMALL_NUMBER;)
        {
            const float Dt = FMath::Min(Left, 1 / T.Verification.SimulationHz);
            Project(Gather, J, Q, Dt);
            Left -= Dt;
        }
        if (!Q.Air && LineGap(Q.P, P.P, R.Hoop) < T.Gap && ((Q.P - P.P) | In) > 0)
            return false;
    }
    if (OffenseView::Pick(Gather, R.I, "Layup_L", NAME_None) != "OB_Euro_Step")
        return false;
    const auto Lay = R.Look(C);
    if (Lay.Utility <= 0 || Lay.Risk || Lay.Utility < Shot.Utility)
        return false;
    N.Edge = C;
    N.Edge.ContextFamily = SigMoves::EFamily::Euro;
    N.Hold = Lay.Hold;
    return true;
}

// A layup cannot steer after the gather. Look for a swept approach
// past the helper's shoulder, then reassess the finish at the next read.
bool EuroApproach(const FPlanRead &R, const FLane &L, const FLook &Shot)
{
    const auto &T = R.T;
    const auto &P = R.P;
    if (P.Mark < 0 || R.D.Handle < T.Drive.MoveMinHandle || L.Index < 0 ||
        Gap(L.Target, R.Hoop) > T.BigRadius || Gap(L.Target, R.Hoop) >= Gap(P.P, R.Hoop) ||
        Deadline(R.M) <= T.Decision.RolloutS + T.Shot.FinishHoldS + R.M.MoveTiming("OB_Euro_Step").LayTime + T.Shot.LastReleaseBufferS)
        return false;
    bool InLane = false;
    for (int J : R.M.Teammates(P.Mark))
        InLane |= LineGap(R.M.A[J].P, P.P, R.Hoop) <= T.Drive.HelpCorridorM &&
                  ((R.M.A[J].P - P.P) | (R.Hoop - P.P)) > 0;
    if (!InLane)
        return false;
    FMatch End = R.M;
    End.Clock -= T.Decision.RolloutS;
    End.Time -= T.Decision.RolloutS;
    auto &H = End.A[R.I];
    H.P = L.Target;
    H.Velocity = Unit(L.Target - P.P) * End.Speed(R.I,L.Sprint);
    for (int J : R.M.RivalOrder(R.I))
        for (float Left = T.Decision.RolloutS; Left > UE_SMALL_NUMBER;)
        {
            const float Dt = FMath::Min(Left, 1 / T.Verification.SimulationHz);
            Project(End, J, End.A[J], Dt);
            Left -= Dt;
        }
    FIntent Gather;
    return EuroGather(FPlanRead(End, R.I), Gather, Shot);
}

// Check the entire route, including the extra step that only happens on
// a successful break. Sweep the actual footwork against each moving
// defender. A straight chord can hit a guard's old position.
static bool SafeFlick(const FPlanRead &R, FMatch &Preview, V2 Stick, const FMoveTiming &Profile)
{
    const auto &P = R.P;
    const auto &T = R.T;
    const auto &H=Preview.A[R.I];
    const V2 End=P.P+Preview.HandleDelta(H,0,Profile.BreakResolveS)+Stick*T.BonusStepM;
    if (End != R.M.Bound(End))
        return false;
    const bool Repeat = Preview.A[R.I].Repeat;
    const float Start = Repeat ? Profile.RepeatExposureSStart : Profile.FirstExposureSStart;
    const float Stop = Repeat ? Profile.RepeatExposureSEnd : Profile.FirstExposureSEnd;

    for (int J : R.M.RivalOrder(R.I))
    {
        auto Q = R.M.A[J];
        // A repeat telegraphs the hand. Allow for a turn and sprint
        // until the latest instant the defender could start a poke.
        if (Repeat && Preview.Window(R.I, Start) && R.M.TeamReach[R.M.TeamOf(J)] + T.Poke <= Stop)
        {
            const float CloseTime = T.Decision.PerceptionS + Stop - T.Poke;
            const double Speed = R.M.Speed(J,Q.Hot || Q.Fuel>0);
            if (LineGap(Q.P, P.P, End) <= T.RepeatPokeRangeM + Speed * CloseTime)
                return false;
        }
        // A guard can redirect after seeing the setup bounce. Keep the
        // coasting path for collision checks and test that second read too.
        const bool Pursuit = R.M.Facing(Q, P.P) &&
            (Q.Velocity | Unit(P.P - Q.P)) > 0;
        auto Closing = Q;
        V2 Prev = P.P;
        const float Total = Profile.BreakResolveS + T.BonusStepS;
        for (float At = 0; At < Total - UE_SMALL_NUMBER;)
        {
            const float Dt = FMath::Min(1 / T.Verification.SimulationHz, Total - At);
            const V2 Was = Q.P;
            Project(R.M, J, Q, Dt);
            At += Dt;
            const V2 Base = Preview.HandleDelta(H,0,FMath::Min(At,Profile.BreakResolveS));
            const float Extra = FMath::Max(At - Profile.BreakResolveS, 0.f) / T.BonusStepS;
            const V2 Next = P.P + Base + Stick * (T.BonusStepM * Extra);
            if (Next != R.M.Bound(Next))
                return false;
            const double GapM = LineGap({}, Prev - Was, Next - Q.P);
            if (!Q.Air && (GapM < T.Gap || Front(R.M, Q, Prev, Next, Dt)))
                return false;
            // Repeats telegraph the wide window. A first move is only
            // vulnerable to a reach already in motion or a fast enough read.
            if (Pursuit && At <= Stop + Dt)
            {
                const bool Read = At >= T.Decision.PerceptionS;
                if (Read) R.M.Turn(Closing, Next, Dt);
                Project(R.M, J, Closing, Dt, Read ? &Next : nullptr);
            }
            if (At >= Start && At - Dt <= Stop &&
                (Repeat || R.M.A[J].Reach || R.M.A[J].Rush || At >= T.Decision.PerceptionS + T.Poke))
            {
                Preview.A[J] = Q;
                if (Preview.CanPoke(J, Next, At)) return false;
                if (Pursuit && Closing.Free() && R.M.TeamReach[R.M.TeamOf(J)] + T.Poke <= At)
                {
                    Preview.A[J] = Closing;
                    if (Preview.CanPoke(J, Next, At)) return false;
                }
            }
            Prev = Next;
        }
    }
    return true;
}

bool Dribble(const FPlanRead &R, FIntent &N, const FLook &Shot, const FLane &Lane, float *Utility)
{
    const auto &M = R.M;
    const auto &T = R.T;
    const auto &B = T.Drive;
    const auto &P = R.P;
    const auto &D = R.D;
    const int I = R.I;
    const bool Chain = M.CanChain(I);
    if (P.Mark < 0 || (!Chain && (!P.Free() || P.Exposed || P.ReadTimer)))
        return false;
    const bool Low = D.Handle < B.MoveMinHandle;
    const bool Elite = D.Handle >= B.EliteHandle;
    const bool Trapped = Crowded(M, I, B.MoveMaxGapM) &&
                         (Lane.Index < 0 || Gap(Lane.Target, R.Hoop) + T.Decision.ArrivalM >= Gap(P.P, R.Hoop));
    if (Low && (!Trapped || R.Delivery().Risk <= T.Pass.MaxRisk || Shot.Utility > 0))
        return false;
    if (!Chain && EuroGather(R, N, Shot))
    {
        if (Utility)
            *Utility = R.Look(N.Edge).Utility;
        return true;
    }
    // A combo return is part of the original input. A second AI flick,
    // even during a legal chain window, is a separate decision.
    if (M.TeamSize == 3 && M.Live < N.NextSizeUp) return false;
    const auto Spot = HandleSpot(R);
    // Low-block footwork is priced by PlayInterior. This also guards a
    // queued chain whose first move brought the ball into the paint.
    if (Spot.RimM <= 3.f || Spot.Spot == SigMoves::ESpot::Rim || Spot.Spot == SigMoves::ESpot::Post)
        return false;
    // Advance past midcourt under normal control if a swept lane is open.
    // The flick trades forward speed for separation and a possible break.
    if (Lane.Index >= 0 && P.P.X * R.Hoop.X < 0 &&
        Gap(Lane.Target, R.Hoop) + (N.Crosses ? 0.f : T.TravelM) < Gap(P.P, R.Hoop) &&
        (N.Crosses || Gap(P.P,M.A[P.Mark].P)>M.DefenseRules.EngageM ||
         LineGap(M.A[P.Mark].P,P.P,Lane.Target)>B.HelpCorridorM))
        return false;
    if (N.Crosses >= (Chain ? B.ChainMaxMoves : B.CrossMaxPerTouch) || (N.Crosses && D.Handle < B.ChainHandle) ||
        (!Chain && M.Live - P.LastCross < T.CooldownS) ||
        (Shot.Utility > 0 && !Shot.Risk && !Shot.Contested))
        return false;

    const V2 In = Unit(R.Hoop - P.P);
    const float Range = Gap(P.P, R.Hoop);
    const auto &Q = M.A[P.Mark];
    auto InPath = [&](int J)
    {
        const auto &A = M.A[J];
        return !A.Air && !A.Down && !A.Broken && ((A.P - P.P) | In) > 0 &&
               Gap(A.P, P.P) <= B.MoveMaxGapM && LineGap(A.P, P.P, R.Hoop) < B.HelpCorridorM;
    };
    int Help = M.Teammates(P.Mark)[0];
    for (int J : M.Teammates(P.Mark))
        if (InPath(J) && (!InPath(Help) || Gap(M.A[J].P, P.P) < Gap(M.A[Help].P, P.P)))
            Help = J;
    const bool Driving = (P.Velocity | In) >= T.DriveSpeed;
    // On a switch the new on-ball defender can already be in the lane
    // before the matchup changes. Read the body actually cutting us off.
    const bool HelpClosing = InPath(Help) &&
        ((Driving && Range <= T.BigRadius + T.TravelM) ||
         (!InPath(P.Mark) && (M.A[Help].Plant || M.A[Help].Stance)));
    const bool Retreat = Driving && (Q.Velocity | In) > T.PlantSpeed;
    const bool Anchor = Driving && InPath(Help) && Gap(M.A[Help].P, R.Hoop) <= T.Defense.HelpInM &&
                        CanChallenge(M, Help);
    const bool Pressure = Chain && !Q.Air && !Q.Broken && Gap(Q.P, P.P) <= B.MoveMaxGapM;
    const auto &Threat = M.A[HelpClosing || Anchor ? Help : P.Mark];
    const bool Change =
        (Pressure || Trapped || HelpClosing || Anchor ||
         (InPath(P.Mark) && (Q.Plant || Q.Stance || Retreat || M.Facing(Q, P.P))));
    // Read the defender's shaded hip and lateral momentum from the delayed
    // sample. A square defender retreating straight back calls for a hesi.
    const V2 Offset = Threat.P - P.P;
    const double Lean = In ^ (Offset + Threat.Velocity * T.Decision.PerceptionS);
    const bool Crowd = Driving && Offset.Size() <= T.HandRange && (Offset | In) >= 0;
    const bool Cutoff = (Offset | In) > 0 && Offset.Size() <= B.MoveMaxGapM &&
                        FMath::Abs(In ^ Offset) <= B.HelpCorridorM;
    const bool Turn = !Threat.Down && !Threat.Air && !Threat.Broken &&
                      (Crowd || Cutoff) && FMath::Abs(Lean) > T.Decision.ArrivalM;
    if (!Change && !Turn)
        return false;
    const double Current = LineGap(Threat.P, P.P, R.Hoop);
    const float Skill = FMath::GetMappedRangeValueClamped(
        FVector2f(B.MoveMinHandle, B.ChainHandle), FVector2f(0, 1), float(D.Handle));
    // A creator accepts a smaller positive gain, but still has to pass
    // SafeFlick, the turnover cost and the open-shot check above.
    const float Appetite=FHeroStyle::Get(D.Id).Moves;
    const float Required = FMath::Lerp(B.MoveNoviceGainM, B.MoveGainM, Skill) /
        FMath::Clamp(Appetite,.55f,2.4f);
    // Do not trade a clear downhill route for a slower lateral step.
    if (Lane.Index >= 0 && !HelpClosing && !Retreat && !Anchor &&
        LineGap(Threat.P, P.P, Lane.Target) > B.HelpCorridorM &&
        Gap(Lane.Target, R.Hoop) + T.TravelM < Range)
        return false;
    // Use the same move, repeat penalty, stride and odds as a real flick.
    // All projections operate on the delayed sample and never draw a roll.
    FMatch Preview = M;
    const float Scale = Low ? B.MoveLowScale : Elite ? B.MoveEliteScale : B.MoveMidScale;
    using namespace SigMoves;
    const double Minimum = FMath::Max(0.f, Shot.Utility - FMath::Max(B.ValueReset, Lane.Value));
    double Best = Minimum;
    FCommands Pick;
    bool Found = false;
    // Use a paid change of pace to attack a square guard. Keep enough
    // fuel for the exit, and respect the cooldown after a real sprint.
    const bool AttackHip = !Low && !Chain && !N.Crosses && Cutoff &&
        P.SprintCommit>=0 && P.Fuel>=M.DefenseRules.BlowByCost+T.Decision.SprintReserve &&
        P.Fuel>=Threat.Fuel && Gap(Threat.P,P.P)<=M.DefenseRules.EnterM;
    auto Consider = [&](const FCommands &Input)
    {
        auto &H = Preview.A[I];
        H = P;
        for (int J : M.RivalOrder(I))
            Preview.A[J] = M.A[J];
        auto Take = Input.Take;
        if (Input.SigHeld)
        {
            Preview.ActivateSig(I, Preview.SigSlots(I).B,
                Input.Turbo && M.CanBlowBy(I) ? M.DefenseRules.BlowByCost : 0.f);
            if (H.SigMove != SigMoves::EMove::Handle) return;
            if (!Preview.SigDribble(I))
            {
                const auto *Def = SigMoves::FindMove(H.SigId);
                if (!Def || Def->Take == ETake::Auto) return;
                Take = Def->Take;
            }
        }
        // Do not count an equipped step-back as a forward crossover.
        if (D.ReplacesMove == "Crossover:StepBack" && Take != ETake::Back && !Input.Spin &&
            KitReplaces(D.ReplacesMove,Take)) return;
        Preview.StartCross(I, Input.Flick, Chain, true, Input.Spin, Input.Turbo, Take);
        // The preview skips the debit and contact roll. Include only the
        // displacement that the same held input would actually purchase.
        H.GuardState.Burst=Input.Turbo && M.CanBlowBy(I);
        if (H.GuardState.Burst) H.GuardState.Pressured=false;
        if (!H.CrossAge || H.MoveClip.IsNone()) return;
        const auto &Profile = M.MoveTiming(H.MoveClip);
        if (Deadline(M) <= Profile.BreakResolveS + T.BonusStepS + T.Perfect + T.Shot.LastReleaseBufferS)
            return;
        const V2 Stick = H.Stride;
        const bool Spin = Input.Spin != 0;
        if (Spin ? (!Turn || (In ^ Stick) * Lean >= 0) :
                   (!Change || (Input.Take != ETake::Back && FMath::Abs(In ^ Input.Flick) < B.MoveSideMin)))
            return;
        const float Beat = H.TargetMark < 0 ? 0.f : Preview.Odds / T.Decision.RatingScale;
        const V2 End = P.P + M.HandleDelta(H, 0, Profile.BreakResolveS);
        const double Clear = LineGap(Threat.P, End, R.Hoop) - Current;
        const double Space = Gap(Threat.P, End) - Gap(Threat.P, P.P);
        const double Progress = Range - Gap(End, R.Hoop);
        if ((Clear <= 0 && !(Pressure && Space > 0)) || (Space <= 0 && Progress <= 0))
            return;
        // Credit the next stride only if the move actually clears the
        // near shoulder, with no help sitting in the exit lane.
        const bool ClearHip = !Low && !Chain && !N.Crosses && Cutoff &&
            Input.Take != ETake::Back && Progress > -B.CushionM &&
            Current + Clear > T.Gap + B.PlantBufferM && (In ^ Stick)*Lean <= 0;
        const V2 LaneEnd=End+Unit(R.Hoop-End)*T.TravelM;
        bool ExitOpen=ClearHip;
        if (ClearHip)
            for (int J:M.RivalOrder(I))
                if (&M.A[J]!=&Threat && !M.A[J].Down &&
                    LineGap(M.A[J].P,End,LaneEnd)<T.Gap+B.HipRoomM) ExitOpen=false;
        const double Exit = ExitOpen ? T.TravelM*(.5+.5*Beat)*Skill : 0.;
        if (Input.Take==ETake::Back && !Pressure && !Trapped && Driving &&
            Shot.Utility<=0 && D.InsideShot()>=D.BestJumper()) return;
        if (H.GuardState.Burst && !ExitOpen && Progress<=0) return;
        const double Gain = Clear + B.MoveProgressWeight * Progress + B.MoveSpaceWeight * Space + Exit;
        const double Value = (Gain - Required + Beat * WonStepProgress(R, End, Stick)) * B.MovePointsPerM +
                             (Trapped ? B.TrapGain : 0.f) + (Pressure ? B.ChainGain : 0.f);
        // MoveEV adds the lane back after ranking. A fumble forfeits that
        // opportunity too. Only charge extra time versus a viable drive.
        const double Foregone = Lane.Index >= 0 ? FMath::Max(0.f, Lane.Value) : 0.f;
        const double Delay = Foregone > 0 ? FMath::Max(0.f, Profile.BreakResolveS - T.Decision.RolloutS) : 0.f;
        const float Loss = DribbleRead::CrossLossPct(Preview,I) / T.Decision.RatingScale;
        const double Score = (1 - Loss) * Scale * Value - Loss * (B.MoveLossCost + Foregone) - B.DriveTimeCost * Delay;
        if (Score <= Best || !SafeFlick(R, Preview, Stick, Profile))
            return;
        Best = Score;
        Pick = Input;
        Found = true;
    };
    // Keep the safest high-value exit for each move. Sampling directions
    // instead would multiply a move's weight by its number of free angles.
    struct FExit { FCommands Cmd; double Value; };
    TArray<FExit,TInlineAllocator<16>> Exits;
    auto Rolls = HandleRolls(R);
    const auto Choice = SigMoves::Choose(M, I, Spot, Rolls, [&](const FOption &O)
    {
        if (O.Family != EFamily::Dribble || O.Take == ETake::Auto) return false;
        if (Chain && O.Take == ETake::DoubleCross) return false;
        FCommands Input;
        SigMoves::Apply(O,Input);
        const bool Push=Spot.Spot==ESpot::Transition || Spot.Spot==ESpot::Drive;
        Input.Turbo = Input.Take!=ETake::Back && P.SprintCommit>=0 &&
            (AttackHip || (Push && P.Fuel>0 && !M.IsContained(I)));
        if (!Input.SigHeld && SignatureOnly(Input.Take)) return false;
        Best = Minimum;
        Found = false;
        if (O.Take == ETake::Spin)
        {
            if (!Turn) return false;
            for (int8 Direction : {-1, 1})
            {
                Input.Spin = Direction;
                Input.Move = Input.Flick = M.SpinDirection(I, Direction);
                if ((In ^ Input.Flick) * Lean < 0) Consider(Input);
            }
        }
        else if (O.Take == ETake::Back)
        {
            Input.Move = Input.Flick = -In;
            Consider(Input);
        }
        else if (Change)
        {
            for (float Angle : B.AnglesDeg)
            {
                Input.Move = Input.Flick = In.GetRotated(Angle);
                if ((In | Input.Flick) >= -UE_KINDA_SMALL_NUMBER &&
                    FMath::Abs(In ^ Input.Flick) >= B.MoveSideMin)
                    Consider(Input);
            }
        }
        if (Found) Exits.Add(FExit{Pick, Best});
        return Found;
    });
    if (!Choice.IsSet()) return false;
    const auto *Exit = Exits.FindByPredicate([&](const FExit &E) { return E.Cmd.Take == Choice->Take; });
    if (!Exit) return false;
    Pick = Exit->Cmd;
    Best = Exit->Value;
    if (Utility)
        *Utility = FMath::Max(B.ValueReset, Lane.Value) + Best;
    N.Edge = Pick;
    N.Bait = false;
    N.Angle = -1;
    N.EscapeUntil = 0;
    ++N.Crosses;
    return true;
}
} // namespace HoopsAI

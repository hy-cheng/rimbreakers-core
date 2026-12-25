#include "AITendencies.h"
#include "RimProtection.h"
#include "Scouting.h"
#include "FinishRead.h"
#include "AITravel.h"
#include "AIShotTiming.h"
#include "CourtReport.h"
#include "LightsOut.h"
#include "TrioUltimates.h"
#include "FrameMods.h"

namespace HoopsAI
{
// Test the closing helper against the remaining path, including the rim
// endpoint. A stale trade or a runner moving back to the shooter adds no
// exposure. Arrival alone is weaker evidence than a reachable block.
float FPlanRead::HelpRisk(float Seconds, int Helper) const
{
    if (Seconds <= 0) return 0;
    const auto &Help = M.Audit.Help;
    if (Helper < 0 && Help.Id == M.Id && Help.Handler == I && Help.Screen < 0 && M.Live < Help.Until)
        Helper = Help.Helper;
    float Exposure = 0;
    for (int J : M.RivalOrder(I))
    {
        if (Helper >= 0 ? J != Helper : J == P.Mark) continue;
        const auto &Q = M.A[J];
        if (Q.Down || Q.Stun || Q.Broken || (!Q.Free() && !Q.Air)) continue;
        const V2 End = Q.P + (Q.Air ? Q.Stride : Q.Velocity) * Seconds;
        const double Approach = LineGap({},Q.P - P.P,End - Hoop);
        if (Approach >= T.HandRange) continue;
        if (Q.Air || LaneClosingSpeed(P.P,Hoop,Q.P,Q.Velocity) > 0 ||
            (Q.Velocity | Unit(Hoop - Q.P)) >= T.DriveSpeed)
        {
            const float Overlap = 1.f - float(Approach) / T.HandRange;
            Exposure = FMath::Max(Exposure,.5f * T.Shot.BlockRisk * Overlap);
        }
    }
    return Exposure;
}

float BiteChance(const FHoopsDefense &B, float Guard, float Range)
{
    return FMath::Clamp(B.BiteChance - (Guard - B.BiteGuardPivot) * B.BiteGuardSlope +
                        (Range >= B.BiteThreatRange ? B.BiteThreatBonus : 0.f), B.BiteMin, B.BiteMax);
}

bool PumpRoll(const FMatch &Game, int Actor, float Chance)
{
    // One independent stream per decision. Forecasts never consume gameplay draws.
    const int Tick = FMath::RoundToInt(Game.Live * Game.T.Verification.SimulationHz);
    const uint32 Key = HashCombine(GetTypeHash(Game.Audit.Seed), GetTypeHash(Tick));
    FRandomStream Stream(HashCombine(Key, GetTypeHash(Actor)));
    return Stream.FRand() < Chance;
}

int PumpMark(const FMatch &M, bool React)
{
    const auto &H = M.A[M.Owner];
    int Mark = -1;
    for (int J : M.RivalOrder(M.Owner))
    {
        const auto &Q = M.A[J];
        if (!Q.Free() || !M.Facing(Q, H.P))
            continue;
        const double Distance = Gap(Q.P, H.P);
        // On a visible fake the defender can cover the approach with
        // a normal jump. On offense require an actual contest or closeout.
        const double Reach = M.OrdinaryReach(J) + M.T.JumpSpeed * (M.T.BlockEnd+M.OrdinaryPad());
        // A free defender can raise a hand before the gather commits.
        const double Contest = M.T.HandRange;
        const V2 Close = Q.P + Q.Velocity * M.T.ReadTime;
        if (Distance > Reach || (!React && Distance > Contest && Gap(Close, H.P) > Contest))
            continue;
        if (Mark < 0 || Distance < Gap(M.A[Mark].P, H.P))
            Mark = J;
    }
    return Mark;
}

int PumpTarget(const FMatch &M)
{
    const auto &H = M.A[M.Owner];
    const double Range = Gap(H.P, M.Rim(M.Team));
    if (Deadline(M) <= M.T.Shot.DesperationBelowS || Range > M.T.Shot.OrdinaryThreeMaxM ||
        Range <= M.T.Under || !H.Free() || M.Choose(M.Owner, {}) != EFinish::Jumper)
        return -1;
    return PumpMark(M);
}

float Gate(const FMatch &M, float Time)
{
    const auto &P = M.T.Shot.EvByTimeS;
    if (!ensureMsgf(P.Num() >= 2 && P.Num() % 2 == 0, TEXT("Invalid shot gate curve size=%d"), P.Num()))
        return 0.f; // Do not defer a legal shot on a missing threshold.
    for (int K = 2; K < P.Num(); K += 2)
        if (Time <= P[K])
            return FMath::Lerp(P[K - 1], P[K + 1],
                               FMath::Clamp((Time - P[K - 2]) / (P[K] - P[K - 2]), 0.f, 1.f));
    return P.Last();
}

bool FPlanRead::Ultimate() const
{
    if (!M.CanUltimate(I, Unit(Hoop - P.P)))
        return false;
    if (M.TeamOf(I) != M.Team)
        return true;
    if (Deadline(M) < D.UltimateTellS + T.Decision.ReleaseMarginS)
        return false;
    FMatch Tell = M;
    Tell.Phase = EPlay::Tell;
    Tell.Caller = I;
    Tell.ManualUltimate = M.PressAnywhere(I);
    Tell.Audit.Tracking = false;
    Tell.Elapsed = 0;
    Tell.Duration = D.UltimateTellS;
    Tell.Origin = P.P;
    Tell.Goal = Hoop;
    // Match the committed tell, including a pivot which binds a defender
    // instead of a relay partner. Keep this projection on the delayed view.
    Tell.RelayReceiver = TrioUltimates::Bind(M, I, Unit(Hoop - P.P));
    auto &H = Tell.A[I];
    H.Cancel();
    if (M.UltimateBindsMark(I))
    {
        H.TargetMark = Tell.RelayReceiver;
        Tell.RelayReceiver = INDEX_NONE;
    }
    Tell.FeedSpot = Tell.RelayReceiver >= 0 ? M.A[Tell.RelayReceiver].P : P.P;
    H.Velocity = {};
    // Mirror the moving tells in Travel. Sample roots only, without firing
    // animation events, spending meter or looking at the next live dunk draw.
    const auto &K = D.UltimatePrimary;
    if (K == "UpAndUnder")
    {
        Tell.DunkRolls.Initialize(0);
        LightsOut::Launch(Tell);
    }
    if (K == "DoubleSpinFade")
    {
        H.FinishClip = D.UltimateTiming.Clip;
        H.FinishOrigin = P.P;
        H.FinishAxis = Unit(Hoop - P.P);
    }
    const float Tick = 1 / T.Verification.SimulationHz;
    const float End = FMath::Min(D.UltimateTellS, D.UltimatePokeEndS);
    const int Steps = FMath::CeilToInt(End / Tick);
    TArray<V2, TInlineAllocator<64>> Path;
    for (int Step = 0; Step <= Steps; ++Step)
    {
        Tell.Elapsed = FMath::Min(End, Step * Tick);
        if (K == "PivotSpinDunk")
            Tell.AdvanceFinish(Tick);
        else if (K == "UpAndUnder" || K == "DoubleSpinFade")
            Tell.SeekFinish(I, Tell.Elapsed);
        Path.Add(H.P);
    }
    for (int J : M.RivalOrder(I))
    {
        const auto &Q = M.A[J];
        const float Wait = J == M.Selected ? 0.f : M.TeamReach[M.TeamOf(J)];
        const float Last = End - T.Poke;
        const bool Pending = Q.Reach > 0 && Q.Victim == I && !Q.Rush;
        if (!Pending && (Wait > Last || P.Shield > End))
            continue;
        // An existing close needs no second reaction delay. Also test a
        // defender who coasts until seeing the tell, then brakes or pursues.
        // A guard seen within hand range can plant instead of carrying
        // her last outbound velocity through traffic. Keep this conservative
        // position bound separate from the uninterrupted motor trajectory.
        const bool Near = Q.Free() && M.Audit.SampleAge > 0 &&
                          FMath::Min(Gap(Q.Prev, P.P), Gap(Q.P, P.P)) <= T.HandRange;
        // A crossing guard can stop on either side of the handler. Preserve
        // both endpoints, particularly when a fade reverses the separation.
        for (int Route = Near ? -2 : 0; Route < 3; ++Route)
        {
            auto &Closing = Tell.A[J];
            Closing = Q;
            if (Route < 0)
            {
                Closing.P = Route == -1 ? Q.Prev : Q.P;
                Closing.Velocity = {};
            }
            // The public sample was coasted up to the decision. A free
            // defender may instead have been closing throughout that blind
            // interval. Reconstruct that alternative from the same sample.
            // Stationary tells leave a fixed target. Even a planted guard
            // can have started closing on that spot before the press. For
            // moving roots only an existing pursuit can anticipate the cut.
            const bool Inbound = (Q.Velocity | (P.P - Q.P)) > 0;
            const bool CanTrack = Inbound || Gap(Path.Last(), P.P) <= T.Decision.ArrivalM;
            if (Route == 0 && Q.Free() && M.Audit.SampleAge > 0 && CanTrack)
            {
                Closing.P = Q.Prev;
                for (float Left = M.Audit.SampleAge; Left > UE_SMALL_NUMBER; Left -= Tick)
                {
                    const float Dt = FMath::Min(Tick, Left);
                    M.Turn(Closing, P.P, Dt);
                    Project(M, J, Closing, Dt, &P.P);
                }
            }
            for (int Step = 0; ; ++Step)
            {
                const float At = Step * Tick;
                if (At >= D.UltimateTellS || (At > Last + UE_KINDA_SMALL_NUMBER &&
                    (!Pending || At > Q.Reach + Tick))) break;
                Tell.Elapsed = At;
                H.P = Path[FMath::Min(Step, Steps)];
                const bool InFlight = Pending && At < Q.Reach && At + Tick >= Q.Reach;
                const float Contact = InFlight ? Q.Reach : At + T.Poke;
                if (InFlight || (At >= Wait && Closing.Free() && Contact <= End + UE_KINDA_SMALL_NUMBER))
                {
                    H.Shield = FMath::Max(0.f, P.Shield - Contact);
                    const V2 AtContact = Path[FMath::Min(Steps, FMath::RoundToInt(Contact / Tick))];
                    if (Tell.CanPoke(J, AtContact, Contact - At))
                        return false;
                }
                M.Turn(Closing, H.P, Tick);
                const bool React = At >= T.Decision.PerceptionS;
                if (React && Route == 1)
                    Closing.Velocity = M.Motor(J, Closing.Velocity, {}, Tick);
                const bool Chase = (Route == 0 && (React || CanTrack)) || (Route == 2 && React) ||
                                   (Route < 0 && Gap(Closing.P, H.P) > T.StealRange);
                Project(M, J, Closing, Tick, Chase ? &H.P : nullptr);
                Closing.Arm = FMath::Max(0.f, Closing.Arm - Tick);
                Closing.Down = FMath::Max(0.f, Closing.Down - Tick);
            }
        }
        Tell.A[J] = Q;
    }
    return true;
}

struct FHuntRules
{
    float Low=35, High=92, Floor=.12f, Ceiling=.98f, ReadDelayS=.09f, FakeBonus=.16f;
    FHuntRules()
    {
        auto Read=[](const TCHAR* Key,float& V){ GConfig->GetFloat(TEXT("BlockHunt"),Key,V,GGameIni); };
        Read(TEXT("Low"),Low); Read(TEXT("High"),High);
        Read(TEXT("Floor"),Floor); Read(TEXT("Ceiling"),Ceiling);
        Read(TEXT("ReadDelayS"),ReadDelayS); Read(TEXT("FakeBonus"),FakeBonus);
    }
};
static const FHuntRules& HuntRules()
{
    static const FHuntRules Rules;
    return Rules;
}
float HuntStrength(const FMatch& M,int J)
{
    const auto& R=HuntRules();
    return FMath::SmoothStep(R.Low,R.High,float(M.Data[J].Block));
}
float HuntBite(const FMatch& M,int J,float Base)
{
    return M.TeamSize==3 ? FMath::Min(M.T.Defense.BiteMax,Base+HuntStrength(M,J)*HuntRules().FakeBonus) : Base;
}

// One stable read per matchup and trip. Forecasts and repeated AI reads share
// the decision without consuming match RNG or rolling again every tick.
static bool HuntsBlock(const FMatch& M,int J)
{
    const auto& R=HuntRules();
    const float Chance=FMath::Lerp(R.Floor,R.Ceiling,HuntStrength(M,J));
    const uint32 Key=HashCombine(HashCombine(GetTypeHash(M.Audit.Seed),GetTypeHash(M.Id)),
        HashCombine(GetTypeHash(M.Owner),GetTypeHash(J)));
    return FRandomStream(int32(Key)).FRand()<Chance;
}

// Search the same swept ascending hand segment as Travel, including apex, landing and the rim hinge time.
bool FPlanRead::Block(int J, bool Roof, float &Start, V2 &Move) const
{
    if (M.Ultimate || M.PosterLocked || M.Phase == EPlay::Tell)
        return false;
    auto Q = M.A[J];
    bool Carry = M.Phase == EPlay::Carry;
    const auto &H = M.A[M.Owner];
    if (Carry && !(H.Committed || H.Margin || H.Comet || H.Lay))
        return false;
    bool Dunk = Carry ? (H.Finish == EFinish::Power || H.Finish == EFinish::Auto) : M.Phase == EPlay::Dunk;
    bool Lay = Carry ? (H.Lay || H.Finish == EFinish::Lay) : M.Scoop;
    bool Fade = Carry ? H.Finish == EFinish::Fade : M.Fading;
    bool Bank = Carry ? H.Comet : M.Bank;
    const float HoldLeft = H.Lay ? 0.f : FMath::Max(0.f, (Dunk || Lay ? T.Shot.FinishHoldS : M.ShotTarget(M.Owner)) - H.Hold);
    float Release = Carry ? HoldLeft + H.Step / T.StepSpeed : -M.Elapsed;
    if (Carry && H.Finish==EFinish::StepBack)
        if (const auto* Hop=T.StepBacks.Find(H.MoveClip)) Release=FMath::Max(0.f,Hop->ShotReleaseS-H.Hold);
    if (Carry && Lay)
        Release += H.LaySpan > 0 ? H.LaySpan - H.LayElapsed
                   : M.LayTiming.Span(M.MoveTiming(H.Lay ? H.MoveClip : GatherClip(M, M.Owner, HoldLeft)).LayTime) - H.Lay;
    const auto Shape = Dunk ? FMatch::EShotShape::Plain : !Carry ? M.LiveShape() :
        H.FloatShot ? FMatch::EShotShape::Floater : H.Hook ? FMatch::EShotShape::AtLeastJumper :
        Fade ? FMatch::EShotShape::Fade : FMatch::EShotShape::Plain;
    float Flight = Carry ? (Dunk ? T.DunkTime : M.ShotFlightS(Lay,H.FloatShot,H.Hook)) : M.Duration;
    V2 From = Carry ? H.P : M.Origin;
    if (Carry && Lay) From=LayReleaseSpot(M,H,Hoop);
    if (Carry && H.Margin)
        From += H.Stride * H.Step;
    if (Carry && Fade)
        From += H.Lean * FMath::Max(0.f, T.FadeTravel * (1 - (H.Hold - T.ReadTime) / T.FadeTime));
    const float Step = 1 / T.Verification.SimulationHz;
    const bool Air = Q.Air > 0;
    if (!Air && !Q.Free())
        return false;
    // Only jump from the goal side with a clear inside angle. Apply the same
    // policy in CPU shot forecasts, but never assume it of a human defender.
    const bool Ordinary = !Air && !Roof && (M.LocalTeams ? M.Cpu[J] : M.Selected != J);
    if (!Air && !Roof)
    {
        Q.NormalJump=true;
        Q.Blocks.Load=Q.Blocks.Next(M.Live,M.Legs);
    }
    const float Delay=M.Windup(Q);
    const float Open=Roof ? T.BlockStart : M.BlockOpen(Q);
    const float Active=Open+Delay;
    const bool Edge = Dunk && PosterThreat(M, J);
    const bool Challenge = Ordinary && Edge;
    const bool Protector = Ordinary && RimProtection::Elite(M,J) && (Lay || Dunk || Gap(From,Hoop)<3.);
    const bool GatherRead = Ordinary && Carry && H.Lay && M.TeamOf(I)==M.TeamOf(J);
    // Fresh last-line challenges still use the existing Bravado policy.
    if (Ordinary && !Challenge && !CanChallenge(M,J)) return false;
    const bool Hunt=Ordinary && M.TeamSize==3;
    // A nearby defender who has seen the actual layup must protect the
    // basket even if they would normally stay down on a perimeter shot.
    const bool AtBasket=GatherRead && Gap(Q.P,H.P)<=T.HandRange;
    if (Hunt && !AtBasket && !HuntsBlock(M,J)) return false;
    // Reaction is in addition to the shared perception delay. Measure it
    // from the visible gather, so a replan cannot restart the delay.
    const float Seen=Carry ? FMath::Max(H.Hold,H.Lay) : M.Elapsed;
    const float React=Hunt ? FMath::Max(0.f,HuntRules().ReadDelayS*(1-HuntStrength(M,J))-Seen) : 0.f;
    // Conserve the last sprint reserve on marginal help rotations.
    if (Ordinary && !Challenge && M.BlockedAttempt && Tired(M, J) && Gap(Q.P, From) > T.HandRange)
        return false;
    if (Challenge)
    {
        // A fresh, funded last defender already square in the paint must
        // contest an ordinary running dunk, even against a turbo advantage.
        // The sweep below still requires real hand contact inside the rim.
        // Optional help rotations retain their possession-stable read.
        if (Q.Blocks.Load) return false;
        const bool RimDuty = M.TeamSize==3 && M.Phase==EPlay::Dunk && !M.DunkTrack() &&
            !M.Alley.Valid() && T.Defense.BravadoChallengeRate>0 && CanChallenge(M,J) &&
            ((Q.P-From)|(Hoop-From))>0 && M.Facing(Q,From) &&
            LineGap(Q.P,From,Hoop)<=M.PosterReachM &&
            Gap(Q.P,Hoop)<=M.PosterReachM+T.JumpSpeed*Open;
        if (!RimDuty && !Bravado(M,J)) return false;
    }
    if (Ordinary && !Challenge)
    {
        // A rim defender can be square to the gather and still end up
        // behind its projected release spot. Read the actual runner first.
        // The hand forecast below still has to reach the release.
        const V2 Runner=GatherRead || (Protector && Carry) ? H.P : From;
        const V2 Line = Hoop - Runner;
        const bool Square=Protector ? (Q.Face | Unit(Runner-Q.P))>=T.Cone-.30 : M.Facing(Q,Runner);
        if (((Q.P - Runner) | Line) <= 0 || !Square) return false;
        if (!Dunk && !Lay)
        {
            if (!Hunt || Gap(Q.P,Runner)>M.OrdinaryReach(J)+T.HandOffset+T.JumpSpeed*Open ||
                (!Carry && (!M.Rising() || M.Elapsed>=M.BlockClose[J]))) return false;
        }
        else if (LineGap(Q.P, Runner, Hoop) > T.Defense.CushionM+(Protector?.50:0.) || Gap(Q.P, Hoop) > T.Defense.HelpInM+(Protector?.40:0.))
            return false;
    }
    if (Roof && (!M.Ready(J) || M.Data[J].SkillKit() != "amara_okafor" || Gap(Q.P, Hoop) > T.RoofZone))
        return false;
    if (Roof && !Air && M.Phase==EPlay::Shot && I==J && Q.Mark==M.Owner && M.Data[J].SignatureBlock.Late)
    {
        // Use late burst reach against our own assignment. Help defenders
        // still use the standard forecast below and stay available to box out.
        // The real press rechecks this delayed read against the live shot.
        Q.Air=Step;
        Q.Roof=true;
        Q.Stride={};
        FBlockContact Proposal;
        if (!M.PlanShotBlock(J,false,false,Proposal,&Q)) return false;
        Start=0;
        Move={};
        return true;
    }
    // A normal jump is live from BlockStart, not just at its predicted
    // apex. For a last-line challenge stay upright until the first active
    // frame and the defender's feet will both be at the hoop.
    const double Cylinder = M.PosterReachM - T.Decision.ArrivalM;
    const double Enter = Release + Flight * FMath::Max(0., 1. - Cylinder / FMath::Max(Gap(From, Hoop), .01));
    if (Challenge && Gap(Q.P, Hoop) > Cylinder + T.JumpSpeed * Open)
        return false;
    Q.Roof |= Roof;
    const FVector Socket=Dunk || Lay ? FVector::ZeroVector :
        Carry ? M.ReleaseOffset(M.Owner,H.Finish) : M.ShotSocketOffset;
    const auto* Track = Dunk && !Carry ? M.DunkTrack() : nullptr;
    for (float At = FMath::Max(Release, Air ? 0.f : Active); At <= Release + Flight; At += Step)
    {
        // Gameplay does not accept a hit during an authored ground gather.
        if (Track && At - Release < Track->Takeoff)
            continue;
        float U = (At - Release) / Flight;
        // The same shot flight the match runs (ShotArc), floater and hook lift included.
        auto B = Dunk ? M.Arc(From, Hoop, U, true, Lay, Bank) : M.ShotArc(M.Owner, From, Hoop, U, Lay, Bank, Shape, Socket);
        auto A = Dunk ? M.Arc(From, Hoop, U - Step / Flight, true, Lay, Bank)
                      : M.ShotArc(M.Owner, From, Hoop, U - Step / Flight, Lay, Bank, Shape, Socket);
        if (!Dunk && B.Z < A.Z)
            break;
        V2 Aim(B.X, B.Y);
        // Bravado is a vertical challenge at the hoop, never a chase
        // from behind. Seek real swept contact within the rim cylinder.
        if (Challenge && (Gap(Aim, Hoop) > M.PosterReachM || !M.Facing(Q, From)))
            continue;
        for (float Age = Air ? Q.Air + At : Active;
             Age <= (Roof ? T.BlockEnd : M.BlockWindowEnd(Q)) + Delay + .0001f && Age <= At + Q.Air + .0001f; Age += T.Decision.RolloutStepS)
        {
            if (Age<Active || (Hunt && At-Age+.0001f<React) || (Challenge && At - Age + Active < Enter))
                continue;
            FHooper Trial = Q;
            Trial.Air = Age;
            // Aim the leading hand at the flight path, not the defender's feet.
            const V2 Target = Challenge ? Hoop : Protector ? Aim-Q.Face*T.HandOffset : Aim;
            V2 Dir = Roof ? V2::ZeroVector : Unit(Target - Q.P);
            Trial.P = M.Bound(
                Q.P + (Air ? Q.Stride * FMath::Max(0.f,At-FMath::Max(0.f,Delay-Q.Air)) : (Target - Q.P).GetClampedToMaxSize(M.AirSpeed(Q) * (Age-Delay)) * (!Roof)));
            const bool AtRim = Edge && Gap(Aim, Hoop) <= M.PosterReachM &&
                Gap(Trial.P, Hoop) <= M.PosterReachM && Gap(Aim, Trial.P) <= M.PosterReachM;
            if (Challenge && !AtRim)
                continue;
            float Miss;
            // Leave a hand-width of clearance for timing uncertainty.
            if (M.HandGap(J, Trial, A, B, Fade, Miss) <= (Ordinary && !Protector ? -T.Decision.ArrivalM : 0.f))
            {
                // A hand in the area still warrants a jump. Only the
                // shooter's forecast requires a reachable ordinary swat.
                if (I==M.Owner && M.TeamSize==3 && !Dunk && M.OrdinaryBlock(Trial))
                {
                    FBlockContact Hand;
                    Hand.Player=J;
                    if (!Hand.FitPalm(M,Trial,B)) continue;
                }
                // For the offensive forecast, only a qualifying normal
                // contact is favorable. Roofline and chase skills still win.
                if (I == M.Owner && AtRim && !Roof && !Q.Roof && !Q.Chasing && !Q.RearClaw &&
                    (!Air || Q.NormalJump))
                    return false;
                // Roof is stationary. Aim for the middle of its active
                // window so a fresh read cannot keep pushing takeoff
                // to the last legal frame as the ball approaches.
                if (Roof && !Air)
                {
                    const float Center = (Active + T.BlockEnd + Delay) * .5f;
                    Trial.Air = FMath::Min(At, Center);
                    if (M.HandGap(J, Trial, A, B, Fade, Miss) <= 0)
                    {
                        Start = At - Trial.Air;
                        Move = V2::ZeroVector;
                        return true;
                    }
                }
                // An untracked dunk carries the ball above a normal arm until
                // just before the rim. Put the jump apex there instead of
                // launching on the first coarse overlap high above the hand.
                const bool RimRead = Ordinary && !Challenge && M.Phase==EPlay::Dunk && !Track && M.TeamOf(I)==M.TeamOf(J);
                if (RimRead || GatherRead || (Ordinary && Carry && !Dunk && H.Committed))
                {
                    // Start the leap during a moving gather if needed. Keep
                    // existing perception, fatigue and first active frame.
                    const float Peak=Delay+T.Jump*.5f;
                    Trial.Air=Peak;
                    if (RimRead && B.Z>M.AirHeight(Trial)+(Q.ForwardRig?2.34:2.20)+RimProtection::Extension(M,J,Trial)) continue;
                    Age=FMath::Clamp(Peak,Age,FMath::Max(Age,At-React));
                }
                Start = Air ? 0 : At - Age;
                Move = Dir * FMath::Min(1., Gap(Target, Q.P) / FMath::Max(UE_SMALL_NUMBER, M.AirSpeed(Q) * (Age-Delay)));
                return true;
            }
            if (Air)
                break;
        }
    }
    return false;
}

// A helper can get back to the glass before a long take finishes. Advance
// from the delayed read, then re-use the normal counter and hand sweeps.
// This is a scratch match. Keep the projected release pose for grading.
static bool RecoveringStop(FMatch &Trial, int J, float Reaction)
{
    auto &Q = Trial.A[J];
    const auto &T = Trial.T;
    const V2 ToRim = Trial.Goal - Trial.Origin;
    if (((Q.P - Trial.Origin) | ToRim) <= 0 && !Q.Air)
        return false;
    const auto AtLaunch = Q;
    const V2 Box = Q.Mark < 0 ? Trial.Goal :
        Trial.Goal + Unit(Trial.A[Q.Mark].P - Trial.Goal) * T.Defense.BoxOffsetM;
    const float Tick = 1 / T.Verification.SimulationHz;
    // The take is identifiable only once the launch has been perceived.
    // Before that the helper cannot start a route specific to this clip.
    float Next = FMath::Max(Reaction, T.Decision.PerceptionS);
    bool Stop = false;
    for (float At = 0; At < Trial.Duration - Trial.OrdinaryOpen(Q); At += Tick)
    {
        if (At >= Next)
        {
            Trial.Elapsed = At;
            float Start;
            V2 Move;
            const FPlanRead Read(Trial, Trial.Owner);
            if (Read.Block(J, false, Start, Move) || Read.Block(J, true, Start, Move))
            {
                Stop = true;
                break;
            }
            Next += T.Decision.RolloutS;
        }
        Trial.Turn(Q, Trial.Origin, Tick);
        Project(Trial, J, Q, Tick, At >= T.Decision.PerceptionS ? &Box : nullptr);
    }
    Q = AtLaunch;
    Trial.Elapsed = 0;
    return Stop;
}

// Price the public pool of plausible authored takes without sampling or
// peeking at the gameplay RNG. A legacy take retains the ordinary arc.
static float DunkExposure(FMatch &Trial, int J, float Reaction, float BaseRisk, int PaidTrack)
{
    const double Range = Gap(Trial.Origin, Trial.Goal);
    const bool LongOnly=Trial.DunkLimits.Enabled && Range>Trial.T.DunkRadius;
    float LongWeight = 0, BlockedWeight = 0, BaseWeight = 0;
    for (int K = PowerDunks::Count; ; ++K)
    {
        const auto* Track = PowerDunks::Timing(K);
        if (!Track) break;
        if (PaidTrack >= 0 ? K != PaidTrack :
            ((LongOnly && !Trial.DunkLimits.LongClips.Contains(Track->Clip)) ||
             Track->Weight <= 0 || Range < Track->NearM || Range > Track->FarM))
            continue;
        Trial.DunkIndex = K;
        Trial.DunkDir = Unit(Trial.Goal - Trial.Origin);
        Trial.DunkStart = Trial.Goal - Trial.DunkDir * Track->RimM;
        Trial.SetDunkEntry();
        Trial.Duration = Track->Contact;
        const float Weight=Track->Weight*Trial.FinishHistory.Scale(FName(Track->Clip));
        LongWeight += Weight;
        if (RecoveringStop(Trial, J, Reaction))
            BlockedWeight += Weight;
    }
    Trial.DunkIndex = -1;
    Trial.Duration = Trial.T.DunkTime;
    if (!LongWeight)
        return BaseRisk;
    // Base weights are an upper bound because a mismatched approach can
    // reduce legacy selection odds. Never assume a particular future clip.
    for (int K = 0; PaidTrack < 0 && !LongOnly && K < PowerDunks::Count; ++K)
    {
        const auto &Take = PowerDunks::Takes[K];
        if (Range >= Take.NearM && Range <= Take.FarM)
            BaseWeight += Take.Weight*Trial.FinishHistory.Scale(FName(Take.Clip));
    }
    // A stop against the ordinary arc only applies to its share of the
    // pool. In particular it cannot veto every authored poster take.
    return (BaseRisk * BaseWeight + Trial.T.Shot.BlockRisk * BlockedWeight) / (LongWeight + BaseWeight);
}

// LT modifies a normal X press. POWER specials use a different input and budget.
bool FPlanRead::SignatureDunk(FCommands &Press) const
{
    if (!Press.Turbo || Press.Special || M.Phase != EPlay::Carry || M.Owner != I || !P.Free())
        return false;
    const auto Slot = M.SigSlots(I);
    if (Slot.X != SigMoves::EMove::Dunk || !SigMoves::CanEquip(Slot.XId, 'X', RatedHandle(D.Handle,D.AppliesHandlePenalty( P.ForwardRig))) ||
        P.Fuel < Slot.Cost + T.DunkCost || !M.Open(I))
        return false;
    // A stock signature has no distance-specific track. Do not spend
    // turbo for a named ground gather outside its authored takeoff band.
    if (M.SigLongDunk(I) < 0 && SigMoves::ClipFor(Slot.XId, NAME_None) != "Dunk_Long")
        return false;
    FCommands Input = Press;
    Input.Shoot = Input.SigHeld = true;
    if (!M.CanPowerDunk(I, Input)) return false;
    Press = Input;
    return true;
}

bool FPlanRead::WideMidrange() const
{
    if (M.TeamSize != 3 || M.Owner != I || M.Phase != EPlay::Carry) return false;
    const double Range = Gap(P.P, Hoop);
    return Range > T.Close && !M.BeyondThree(Range, P.P.Y) &&
        ShotOpenness::Read(M,I,P.P,EFinish::Jumper).Band == ShotOpenness::EBand::WideOpen;
}

float JumperPlant(const FMatch& M,int I,V2& Drift)
{
    const auto& P=M.A[I];
    Drift={};
    const double Speed=P.Velocity.Size(), Set=M.T.DriveSpeed;
    if (M.Owner!=I || M.Phase!=EPlay::Carry || M.TeamSize!=3 || M.HumanControlled(I) ||
        Speed<=Set || !P.Free() || P.Committed || P.DeadDribble || P.Post.Active ||
        CatchGather(M,I) || Deadline(M)<=M.T.Shot.DesperationBelowS) return 0;
    const double Delay=M.StopTime(I,Speed,Set);
    Drift=Unit(P.Velocity)*M.StopDistance(I,Speed,Set);
    return float(Delay);
}

FLook FPlanRead::Look(FCommands C, float Hold) const
{
    FLook L;
    bool Val = C.Special && D.SkillKit() == "val_kovacs", Step = C.Special && D.Id == "camille_laurent",
         Comet = C.Special && D.Id == "dani_reyes",
         Hook = C.Special && D.SkillKit() == "sina_taufa", Float = C.Special && D.Id == "tala_dizon";
    float R = Gap(P.P, Hoop), Time = Deadline(M);
    if (C.Special &&
        (!M.Ready(I) || !(Val || Step || Comet || Hook || Float) ||
         (Hook && (R > 4.5 || Gap(P.P, M.A[ClosestRival(M, I, P.P)].P) > 2)) ||
         (Float && (R < 2.5 || R > 5)) ||
         (Val && (!M.CanDunk(I, C, D.SignatureValue, M.SignatureTurboCost(I)))) ||
         (Step && (R <= T.Arc || R > D.SignatureRadiusM)) || (Comet && (R < T.CometMin || R > T.CometMax))))
        return L;
    // Ordinary post hooks use the close-shot flight from a stationary seal.
    // Only the signature changes the flight and grants the signature bonus.
    const bool Seal = C.Post && C.Shoot && !C.Special;
    if (Seal && (P.DeadDribble || R > M.PostRules.HookM || R > M.PostRules.RangeM ||
        M.PostRules.HookS <= 0 || Time < M.PostRules.HookS + T.Decision.ReleaseMarginS))
        return L;
    const bool MovingLay = !Hook && !Seal;
    auto Finish = (Hook || Seal) ? EFinish::Lay : C.Special ? (Val ? EFinish::Power : EFinish::Jumper) : M.Choose(I, C);
    L.Finish = Finish;
    bool Dunk = Finish == EFinish::Auto || Finish == EFinish::Power, Lay = Finish == EFinish::Lay,
         Fade = Finish == EFinish::Fade;
    const auto Mid=Lay && MovingLay ? M.MidRangeDrive(I,C) : EMidDrive::None;
    const FName Gather = Mid!=EMidDrive::None ? FMatch::DriveProfile(Mid) :
        Lay && MovingLay ? GatherClip(M, I, T.Shot.FinishHoldS) : NAME_None;
    float Delay = Step ? .2f + 1 / T.Decision.Hz : Lay && MovingLay ? M.LayTiming.Span(M.MoveTiming(Gather).LayTime) : 0;
    if (Mid!=EMidDrive::None) Delay+=M.LeadSeconds(I,Mid,R);
    // Left Margin grants a shorter perfect window target on the next jumper.
    bool Quick = Step || (Finish == EFinish::Jumper && P.ReadTimer > 0);
    if (Hook && Time < .55f + T.Decision.ReleaseMarginS)
        return L;
    FMatch Trial = M;
    Trial.A[I].Step = Step ? .8f : 0;
    Trial.A[I].Hook = Hook;
    Trial.A[I].FloatShot = Float;
    Trial.A[I].ReadTimer = Step ? D.SignatureValue : Quick ? P.ReadTimer : 0;
    Trial.A[I].Finish = Finish;
    if (!C.Special && !Dunk && !Lay)
        Trial.PrepareJumper(I);
    V2 Drift{};
    if (!C.Special && Finish==EFinish::Jumper)
    {
        Delay+=JumperPlant(M,I,Drift);
        if (M.Bound(P.P+Drift)!=P.P+Drift) return L;
        if (!Drift.IsNearlyZero()) R=Gap(P.P+Drift,Hoop);
    }
    const float Latest = Time - T.Decision.ReleaseMarginS - Delay;
    const float Target = Dunk || Lay ? T.Shot.FinishHoldS :
        ShotOpenness::Windows(Trial,I,{},R,P.P.Y+Drift.Y).TargetS;
    const bool Jumper = !C.Special && Finish == EFinish::Jumper;
    const bool Catch = Jumper && CatchGather(M,I);
    const auto &Pick=M.Audit.Trio;
    const bool OffScreen=Jumper && Pick.Id==M.Id && Pick.Cutter==I &&
        M.Live<Pick.CoverUntil && P.Caught<.8f;
    const bool AssignedCloseout = Catch || (Jumper && WideMidrange());
    if (Catch && Latest >= Target) Hold = 0;
    L.Hold = Seal ? M.PostRules.HookS : Hook ? .55f : Val ? 0 : FMath::Min(Latest, Hold > 0 ? Hold : Target);
    Trial.A[I].ReadTimer = Quick ? L.Hold : 0;
    if (!Val && L.Hold+.0001f < T.ReadTime)
        return L;
    // The button grades at release input, but a step-back stays in the
    // gather until the authored release. Price the whole defensive window.
    const bool Hop = Finish == EFinish::StepBack;
    const auto* Profile = Hop ? M.StepBackProfile(I, C.Move) : nullptr;
    if (Hop && !Profile) return L;
    L.Release = Hop ? Profile->ShotReleaseS : Delay + L.Hold;
    if (Hop && (L.Release + T.Decision.ReleaseMarginS > Time || L.Hold > L.Release))
        return L;
    L.Cmd = C;
    L.Floor = Gate(M, Time);
    V2 Launch = P.P;
    V2 Change = Hop ? M.StepBackTarget(I, *Profile) - P.P
                : Step ? Unit(-Across(P.Face)-P.Face)*.8
                : Finish==EFinish::Jumper ? Drift
                : Fade
                    ? Unit(C.Move) * T.FadeTravel * FMath::Clamp((L.Hold - T.ReadTime) / T.FadeTime, 0.f, 1.f)
                : Mid!=EMidDrive::None ? Unit(Hoop - P.P) * (R-.6f)
                : Lay && MovingLay ? Unit(Hoop - P.P) * (Gather=="OB_Euro_Step" ?
                      FMath::Clamp(R-.6f,0.f,M.DunkLimits.EuroTravelM) : LayTravel(M,I,P.Velocity,R,Delay))
                      : V2::ZeroVector;
    // A finisher turning a pop into a drive carries her existing velocity
    // through the ordinary power gather. The press probe does not move her.
    // Predict the takeoff for the same block/track pricing as other looks.
    if (Finish==EFinish::Power && !C.Special && !P.Hold && M.Audit.Set.PopCatch(M.Id,I) &&
        (!M.DunkLimits.Enabled || R<=T.DunkRadius))
    {
        const float Tick = 1.f / T.Verification.SimulationHz;
        const V2 Stride = P.Velocity * Tick;
        for (float HeldS=UE_SMALL_NUMBER; HeldS<T.ReadTime; HeldS+=Tick)
        {
            const V2 To = Hoop - (P.P + Change);
            if ((To | Stride)<=0 || To.Size()<=.65 + Stride.Size()) break;
            Change += Stride;
        }
    }
    if (Finish==EFinish::StepBack)
    {
        Trial.A[I].MoveClip=Profile->Clip;
        Trial.A[I].Lean=Unit(Hoop-P.P);
    }
    Trial.ShotSocketOffset=Trial.ReleaseOffset(I,Finish);
    if (!C.Move.IsNearlyZero())
        for (int J : M.RivalOrder(I))
            if (Front(M, M.A[J], P.P,
                      P.P + C.Move * M.Speed(I,C.Turbo) / T.Verification.SimulationHz, 0))
                return L;
    if (!Change.IsNearlyZero())
    {
        for (int J : M.RivalOrder(I))
            if (Front(M, M.A[J], P.P, P.P + Change, L.Release))
                return L;
        Trial.Sweep(I, Change, FMath::Max(L.Release, 1 / T.Verification.SimulationHz));
        if (Trial.A[I].Stun)
            return L;
        Launch = Trial.A[I].P;
        if (!Drift.IsNearlyZero()) R=Gap(Launch,Hoop);
    }
    int TiredProtector=0;
    if (Hop && P.StepBackCard)
    {
        const float AfterLand = L.Release - Profile->LandS;
        Trial.A[I].StepBonusS = AfterLand >= 0 ? P.CardWindowS - AfterLand : 0;
    }
    auto Grade = Trial.Grade(I, Launch, Finish, L.Hold, R, Comet, false);
    Trial.Phase = Dunk ? EPlay::Dunk : EPlay::Shot;
    Trial.DunkIndex = -1;
    Trial.Sky = Val;
    Trial.OopFinish = false;
    const int PaidTrack = Dunk && C.SigHeld ? M.SigLongDunk(I) : -1;
    const float BaseCost = Finish == EFinish::Power ? (Val ? M.SignatureTurboCost(I) : T.DunkCost) : 0.f;
    const float Cost = P.Hot ? 0.f : BaseCost + (Dunk && C.SigHeld ? M.SigSlots(I).Cost : 0.f);
    if (Cost > 0) Trial.A[I].Fuel = FMath::Max(0.f, P.Fuel - Cost);
    Trial.Origin = Launch;
    Trial.Goal = Hoop;
    Trial.Distance = Gap(Launch, Hoop);
    Trial.Scoop = Lay;
    Trial.Fading = Fade;
    Trial.Bank = Grade.Bank;
    Trial.Floater = Float;
    Trial.HookFlight = Hook && Lay;
    Trial.Duration = Dunk ? T.DunkTime : Trial.ShotFlightS(Lay,Float,Hook);
    Trial.Elapsed = 0;
    const double CloseDepth=Jumper ? GatherGap(M,I,Launch) : T.Defense.CloseoutGapM;
    const V2 Close=Launch+(Hoop-Launch).GetClampedToMaxSize(CloseDepth);
    for (int J : M.RivalOrder(I))
    {
        auto &Q = Trial.A[J];
        for (float Left = L.Release; Left > UE_SMALL_NUMBER;)
        {
            float Dt = FMath::Min(Left, 1 / T.Verification.SimulationHz);
            // Once the gather is visible, model a legal closeout instead of
            // extrapolating a defender past the release point at full speed.
            bool React = L.Release - Left >= T.Decision.PerceptionS + (C.Special ? 0 : T.ReadTime) && !Dunk;
            // Guard uses ClosesOnGather on the dribble too. Keep real
            // momentum, help recovery and every block check for all three.
            // The old chaser can still contest after a switch. Defenders
            // already tracking the cut need not wait for a second shot tell.
            const bool Tracking=OffScreen && (Q.Mark==I || J==Pick.Chaser ||
                (Q.Velocity|Unit(Launch-Q.P))>1.5) && Gap(Q.P,Launch)<M.T.Defense.CloseoutDistanceM;
            const bool Seeing=!Jumper || Trial.CanSeeShooter(Q);
            if (Tracking && Seeing && Q.Free() && !Q.Down && !Q.Stun)
                React=true;
            else if (AssignedCloseout && (M.LocalTeams ? M.Cpu[J] : J != M.Selected) &&
                J != M.Audit.Help.Closeout && !ClosesOnGather(M,Q,I,Launch))
                React = false;
            // The feet and eyes share a reaction clock. Keep the observed
            // stride until the defender can read the stop, then pay real yaw.
            if (React || Seeing) Trial.Turn(Q, Launch, Dt, J);
            Project(Trial, J, Q, Dt, React ? &Close : nullptr);
            if (React && Q.Free() && J != Trial.Selected && Gap(Q.P, Launch) <= T.HandRange)
                Q.Palm = T.PalmTime;
            Left -= Dt;
        }
        if ((Dunk || Lay) && LineGap(Q.P,Launch,Hoop)<=T.HandRange)
            TiredProtector=FMath::Max(TiredProtector,M.HeavyLegs(J));
        if (Gap(Q.P, Launch) > T.RoofZone + T.Reach + M.AirSpeed(Q) * (T.BlockEnd+M.OrdinaryPad()) && !Dunk)
            continue;
        if (M.BlockedAttempt && (Dunk || Lay) && !(Dunk && PosterThreat(Trial, J)))
        {
            // A recently airborne helper may land and jump again before
            // contact. The ordinary block sweep only follows her first jump.
            const auto &Seen = M.A[J];
            const float Recovery = Seen.Air ? M.AirTime(Seen) - Seen.Air + M.BlockRecovery(Seen) : Seen.Lock;
            const float Window = L.Release + (Dunk ? Trial.Duration : Trial.Duration * .35f);
            const float Run = Window - Recovery - Trial.OrdinaryOpen(Q);
            if (Run > 0 && LineGap(Q.P, Launch, Dunk ? Hoop : Launch) <
                Trial.OrdinaryReach(J) + Run * M.Speed(J))
                L.Risk = FMath::Max(L.Risk, T.Shot.BlockRisk);
        }
        float Start = 0;
        V2 Dir;
        FPlanRead Test(Trial, I);
        float Reaction = FMath::Max(0.f, T.Decision.PerceptionS + (C.Special ? 0 : T.ReadTime) - L.Release);
        if (!Q.Air)
            Trial.Elapsed = Reaction;
        const bool Stop = Test.Block(J, false, Start, Dir) || Test.Block(J, true, Start, Dir);
        const float BaseRisk = Stop ? (Q.Air ? 1.f : T.Shot.BlockRisk) : 0.f;
        Trial.Elapsed = 0;
        // Ordinary and Skywire flights already get a swept block test.
        // Extra recovery reads belong to the longer authored gathers.
        const float Risk = Dunk && !Val && L.Risk < 1.f ?
            DunkExposure(Trial, J, Reaction, BaseRisk, PaidTrack) : BaseRisk;
        L.Risk = FMath::Max(L.Risk, Risk);
    }
    if (Finish==EFinish::Power && !C.Special && M.Audit.Set.Forced>=0 && M.Audit.Set.PopCatch(M.Id,I))
    {
        const auto Space = ShotOpenness::Read(Trial,I,Launch,Finish);
        COURT_REPORT(TEXT("AWAY_PROJECT live=%.3f actor=%d at=%.3f,%.3f delay=%.3f defender=%d gap=%.3f team=%.3f handUp=%d earned=%d"),
            M.Live,I,Launch.X,Launch.Y,L.Release,Space.Defender,Space.GapM,Space.Team,int(Space.HandUp),int(Space.Earned));
    }
    bool Contest, WideOpen=false;
    if (!Dunk && (!Lay || M.TeamSize==3))
    {
        // The block simulation needed an airborne ball. Read the projected
        // defense at release, while containment can still be established.
        Trial.Phase = EPlay::Carry;
        // The helper can recover during the gather after the pass.
        if (!C.Special && Finish == EFinish::Jumper && M.IsTeammate(I,M.Passer) &&
            P.Caught <= T.Pass.ReturnLockS)
            Trial.Live += L.Release;
        const auto Open = ShotOpenness::Read(Trial, I, Launch, Finish);
        WideOpen = Open.WideOpen;
        Contest = Open.Band == ShotOpenness::EBand::Contested;
        Grade = Lay ? Trial.Grade(I, Launch, Finish, L.Hold, R, Comet, Contest, &Open)
                    : ExpectedJumper(Trial, I, Launch, Finish, Open, L.Hold, Hop ? L.Release : Latest, Comet);
    }
    else
    {
        Contest = Trial.ShotContested(I, Launch, !Lay);
        if (Contest)
            Grade = Trial.Grade(I, Launch, Finish, L.Hold, R, Comet, true);
    }
    if (Dunk && !C.Special && !M.Open(I))
    {
        const float Incoming = HelpRisk(L.Release + Trial.Duration);
        L.Risk = FMath::Max(L.Risk,Incoming);
        Contest |= Incoming > 0;
    }
    L.Range = Gap(Launch, Hoop);
    L.Points = Grade.Points;
    L.Probability = (Grade.Pct / T.Decision.RatingScale) * (1 - L.Risk);
    const float Loss = Lay && MovingLay && M.MoveTiming(Gather).FumbleS > 0 ?
        M.HandleLossPct(I) / T.Decision.RatingScale : 0.f;
    L.Probability *= 1 - Loss;
    L.EV = L.Points * L.Probability;
    const bool Late = Time < T.Shot.DesperationBelowS;
    L.Contested = Contest;
    // OpenThree authorizes immediate releases in sets, triple threat and
    // kick-outs. Reject a poor fit here, before any of those shortcuts.
    // Keep the actual grade for the final emergency press in Attack.
    bool Pocket = false;
    if (L.Points == T.Outside)
    {
        const bool TooDeep = !C.Special && L.Range > T.Shot.OrdinaryThreeMaxM;
        const bool LowOdds = L.Probability < (Late ? T.Shot.LateMinThreeP : T.Shot.MinThreeP);
        // Slashers and midrange specialists prefer a step inside with
        // time to attack. Keep emergency and comeback threes available.
        const auto& Style=FHeroStyle::Get(D.Id);
        // Give slashers a chance to attack before settling for a pull-up
        // three. Keep wide-open catches and special moves available.
        const bool AttackFirst = M.TeamSize==3 && !(Catch && WideOpen) && !C.Special &&
            FPlayerTendency::Read(M,I).Attack()==FPlayerTendency::EAttack::Slasher;
        // Pass-first creators probe before a self-created three. Leave
        // clean catches, designated shooters and late-clock decisions alone.
        const bool Probe = !Catch && !C.Special && Style.Feed>Style.Arc &&
            Style.Feed>Style.Drive && D.ArcShot()<85;
        // One preference per possession, shared by the catch and later reads.
        // Only waive the midrange preference, never range or shot safety.
        const uint32 Key=HashCombineFast(uint32(M.Audit.Seed)^0x41524333u,uint32(M.Id)*8u+uint32(I));
        const bool TakeThree=M.TeamSize==3 && Style.Release==FHeroStyle::Midrange &&
            D.MidShot()>D.ArcShot() && Catch && !Contest && !L.Risk &&
            ShotOpenness::Read(M,I,P.P,EFinish::Jumper).WideOpen &&
            FRandomStream(int32(Key)).FRand()<.25f;
        const bool SeekTwo=!TakeThree && !M.HumanControlled(I) && !Late && !LastTrip(M) && !ChasingMultipleScores(M) &&
            Time>T.Shot.BestLookByS && (AttackFirst || Probe || Style.Arc<.65f ||
                (Style.Spot==FHeroStyle::Elbow && L.Range>M.ThreeLine()+.35f));
        if (TooDeep || SeekTwo || !HasThreeRange(M, I) || (M.TeamSize == 3 && LowOdds))
        {
            L.Hopeless = true;
            return L;
        }
        // Only a proven 3v3 shooter can take a clean catch below the
        // time-based EV floor. The probability minimum still applies.
        L.OpenThree = !C.Special && Finish == EFinish::Jumper && !Contest &&
            (M.TeamSize != 3 || D.ArcShot() >= T.Defense.ShooterRange || L.EV >= L.Floor);
        Pocket = L.OpenThree && !L.Risk && M.IsTeammate(I,M.Passer) &&
            P.Caught <= T.Pass.ReturnLockS && L.Release + T.Decision.ReleaseMarginS <= Time;
        L.Hopeless = LowOdds && !Pocket;
    }
    if (L.Hopeless || (!Pocket && L.EV < L.Floor) || !L.EV)
        return L;
    const auto &B = T.Drive;
    // Keep the make probability and gate in actual points. Weight the
    // advantage over the alternative finish only when ranking legal plays.
    const float Advantage = ((L.Points==T.Outside ? D.ArcShot() : D.MidShot()) - D.InsideShot()) / T.Decision.RatingScale;
    // An uncontested dunk already has the game's maximum make chance,
    // regardless of the runner's Power. No rating can add a fourth point
    // to a three or turn a fadeaway into a better guaranteed two.
    const float Fit = Dunk ? B.PowerWeight * D.Power * L.Risk / T.Decision.RatingScale :
                      (Lay || L.Range <= T.Close) ? -B.FinishWeight * Advantage : B.RangeWeight * Advantage;
    const float Ceiling = float(L.Points);
    const float Weighted = FMath::Min(Ceiling, L.EV * (1 + Fit));
    L.Utility = Weighted - Loss * B.MoveLossCost -
                B.TurboWeight * Cost / M.TurboCapacity(I) + (Lay || Dunk ? T.Shot.FinishPreference : 0) +
                (!Contest && !L.Risk ? T.Shot.OpenPreference : 0) + TiredProtector*M.Legs.DriveBonus;
    // Prefer a clean three over a comparable two without changing make odds.
    if (L.OpenThree && !L.Risk && M.Score[1-M.Team]-M.Score[M.Team]>=6 && ChasingMultipleScores(M))
        L.Utility += T.Shot.OpenPreference;
    return L;
}

// Price the same natural gather for the passer and receiver. A closing
// hand changes the shot decision, never the centre of the timing roll.
FLook FPlanRead::CatchJumper() const
{
    FCommands Press;
    Press.Shoot = true;
    return Look(Press);
}

FLook FPlanRead::BestShot(bool Signature) const
{
    if (Signature && M.TeamSize == 3) return {};
    FLook Best;
    if (!Signature && Gap(P.P, Hoop) > T.Shot.OrdinaryThreeMaxM)
        return Best;
    const float Time = Deadline(M);
    const bool TiedHorn = LastTrip(M) && M.Owner == I && Time <= T.Shot.DesperationBelowS &&
        M.Score[M.Team] == M.Score[1 - M.Team];
    const bool DownTwo = LastTrip(M) && M.Owner == I && Time <= T.Shot.BestLookByS &&
        M.Score[1 - M.Team] - M.Score[M.Team] == T.Inside;
    // A rushed release may fall below the EV floor strictly under two
    // seconds. Price all actual inputs, including the short gather, with
    // the same range, post-stop probability and deadline requirements.
    const bool LastChance = M.Owner == I && Time < T.Shot.DesperationBelowS;
    const bool NeedThree = LastChance && LastTrip(M) && M.Score[1 - M.Team] - M.Score[M.Team] == T.Outside;
    const auto Bias = FPlayerTendency::Read(M,I);
    auto Price = [&](FCommands Cmd, float Hold = 0.f) {
        auto L = Look(Cmd, Hold);
        L.Utility *= Bias.ShotScale(L,T);
        if (DownTwo || TiedHorn || LastChance)
        {
            // At exactly two seconds the floor still holds. A shorter
            // clock never waives the range or probability check.
            if (L.Hopeless || L.EV <= 0 || L.Release + T.Decision.ReleaseMarginS > Time ||
                (Time >= T.Shot.DesperationBelowS && L.EV < L.Floor))
                L.Utility = -1; // Retain the block forecast for a quicker release.
            else if (L.Utility <= 0)
                L.Utility = L.EV;
        }
        return L;
    };
    V2 Dir = Unit(Hoop - P.P);
    for (int K = 0; K < (Signature ? 1 : 4); ++K)
    {
        FCommands C;
        C.Move = (Signature && D.SkillKit() == "val_kovacs") || K == 1 || K == 2 ? Dir
                 : K == 3 ? -Dir : V2::ZeroVector;
        C.Turbo = K == 2 || (Signature && D.SkillKit() == "val_kovacs");
        C.Special = Signature;
        C.Shoot = !Signature;
        auto L = Price(C);
        if (K == 2 && SignatureDunk(C))
        {
            const auto Paid = Price(C);
            if (Paid.Utility > L.Utility || (Paid.Utility > 0 && !Paid.Risk && Paid.EV >= L.EV))
                L = Paid;
            else
                C.SigHeld = false;
        }
        const auto W = L.Risk ? ShotOpenness::Windows(M, I, ShotOpenness::Read(M, I, P.P, L.Finish))
                              : ShotOpenness::FWindows{};
        if (!Signature && K == 0 && L.Hold >= W.TargetS && (L.Range > M.ThreeLine() || (M.CornerThreeM > 0 && L.Points == T.Outside)) && L.Risk)
        {
            // A quick three can clear the block lane before the first help
            // rotation. Price the timing penalty and contest at that release.
            auto Quick = Price(C, T.ReadTime);
            if (Quick.Utility > 0 && !Quick.Risk && Quick.Points == T.Outside)
                L = Quick;
        }
        if (L.Risk && L.Hold >= W.TargetS)
        {
            // A faster release is worthwhile only if the actual timing penalty
            // costs less than the block it avoids.
            for (float Earlier : {W.TargetS - W.GreenS + 1 / T.Verification.SimulationHz, W.TargetS - W.GoodS + 1 / T.Verification.SimulationHz, T.ReadTime})
            {
                auto Fast = Price(C, Earlier);
                if (Fast.Utility > L.Utility)
                    L = Fast;
                if (!L.Risk)
                    break;
            }
        }
        if ((DownTwo || NeedThree) && L.Utility > 0 && Best.Utility > 0 && L.Points != Best.Points)
        {
            if (L.Points > Best.Points)
                Best = L;
        }
        else if (!Transition(M) && !LastTrip(M) && L.Utility > 0 && Best.Utility > 0 &&
            ((L.OpenThree && !L.Risk && Best.Contested && Best.Points == T.Inside) ||
             (Best.OpenThree && !Best.Risk && L.Contested && L.Points == T.Inside)))
        {
            // Compare priced shots before rating fit or a finish preference
            // can invert the ranking. Those ratings are already in Grade.
            if (L.OpenThree ? BeatsContestedTwo(L.EV,Best,T.Inside) :
                !BeatsContestedTwo(Best.EV,L,T.Inside))
                Best = L;
        }
        else if (L.Utility > Best.Utility || (L.Utility == Best.Utility && L.Release < Best.Release))
            Best = L;
    }
    // A scorer may lean away from a closeout instead of stepping back
    // behind the arc. The ordinary picker and release forecast decide.
    if (!Signature && (Bias.Style == FPlayerTendency::Scorer ||
        (Bias.Hero && Bias.Hero->Release == FHeroStyle::Midrange)) &&
        (Best.Utility <= 0 || Best.Contested) && !P.DeadDribble &&
        Gap(P.P,Hoop) > T.DunkRadius && Gap(P.P,Hoop) < M.ThreeLine() && !M.Breakaway(I))
    {
        FCommands Lean;
        Lean.Stance = Lean.Shoot = true;
        Lean.Move = -Dir;
        const auto Fade = Price(Lean);
        if (Fade.Finish == EFinish::Fade && Fade.Points == T.Inside && !Fade.Contested &&
            !Fade.Risk && Fade.Utility > 0 && Fade.Utility > Best.Utility)
            Best = Fade;
    }
    // A strong stationary catch with the mark sealed on the back shoulder
    // can become a hook. Never exchange a clean dunk or an open drive for it.
    if (!Signature && !P.DeadDribble && Gap(P.P,Hoop) <= M.PostRules.HookM &&
        !M.Open(I) && !M.Breakaway(I) && (P.Post.Active ||
        (M.IsTeammate(I,M.Passer) && P.Caught <= T.Partner.CutS &&
         P.Velocity.Size() <= M.PostRules.MaxMps)))
    {
        const int J = ClosestRival(M,I,P.P);
        if (P.Post.Active || (D.Power >= M.Data[J].Power &&
            Gap(P.P,M.A[J].P) <= M.PostRules.MarkM && ((M.A[J].P-P.P) | (Hoop-P.P)) <= 0))
        {
            FCommands Hook;
            Hook.Post = Hook.Shoot = true;
            const auto Close = Price(Hook);
            if (Close.Utility > 0 && !Close.Risk && Close.EV >= Best.EV && (!(DownTwo || NeedThree) || Close.Points >= Best.Points))
                Best = Close;
        }
    }
    return Best;
}
} // namespace HoopsAI

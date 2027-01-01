#include "Match.h"
#include "SpinSupport.h"
#include "SpinPickup.h"
#include "FirstStep.h"
#include "AITurbo.h"
#include "LooseRace.h"
#include "AICourt.h"
#include "PassBoundary.h"
#include "DunkFlight.h"
#include "LightsOut.h"
#include "AIJumpPass.h"
#include "AITendencies.h"
#include "AIScreens.h"
#include "FrameMods.h"
#include "ShotOpenness.h"
#include "DoubleCrossTiming.h"
#include "QuickDrive.h"
#include "LatePress.h"
#include "DribbleRead.h"
#include "Misc/ScopeExit.h"
#include "PosterPair.h"
#include "TrioSkills.h"
#include "CourtReport.h"
#include "Misc/ScopeExit.h"

namespace JumpShots
{
struct FJumpTrack
{
    float Dip, Takeoff, Apex, Release, Land, Ready;
    TConstArrayView<float> Lift;
    FVector Guard, Forward;

    float Height(float Age) const
    {
        const float Frame=FMath::Clamp(Age/Ready,0.f,1.f)*(Lift.Num()-1);
        const int K=FMath::FloorToInt(Frame);
        return FMath::Lerp(Lift[K],Lift[FMath::Min(K+1,Lift.Num()-1)],Frame-K);
    }
};
#include "JumpShotTracks.inl"

const FJumpTrack& Track(const FMatch& M,int I,EFinish Finish)
{
    if (Finish==EFinish::Fade) return OB_Fadeaway;
    const auto& P=M.A[I];
    if (P.CatchJumper) return OB_Catch_Shoot;
    return M.BeyondThree(P.PressD, P.P.Y) ? OB_Three : OB_Pull_Up;
}

static bool MovingFade(const FHooper& P)
{
    return P.Hold && P.Finish==EFinish::Fade &&
        (P.ScoreStyle==EScoreStyle::OneLegFade || P.PostTurnS>0);
}

struct FLift { float Height, Speed; };

static FLift FadeLift(const FMatch& M,int I)
{
    const auto& P=M.A[I];
    const auto& Jump=OB_Fadeaway;
    const float Peak=Jump.Height(Jump.Release)+P.FadePickup.ExtraLiftM;
    const float Target=M.ShotTarget(I);
    const float Late=P.Hold-Target;
    if (Late>=0)
    {
        // Run the same parabola before and after the button edge. The lock
        // still starts at release, so a late shooter gets no earlier board.
        const float G=2*Peak/FMath::Square(Jump.Land-Jump.Release);
        const float Fall=FMath::Min(Late,Jump.Land-Jump.Release);
        return {FMath::Max(0.f,Peak-.5f*G*Fall*Fall),-G*Fall};
    }

    // A post which cannot reach its key before the horn already has a
    // shorter release. Advancing that rise changes the defender's block
    // window. Keep its original sample and measure its local tangent.
    if (P.PostTurnS>0 && P.Hold+FMath::Min(M.Clock,M.Time)+.0001f<Target)
    {
        const float Age=Jump.Release*P.GatherProgress(Target);
        const float H=Jump.Height(Age);
        if (H<=0) return {0,0};
        const float Frame=Jump.Ready/(Jump.Lift.Num()-1);
        const float Rate=Jump.Release/(Target-P.PostTurnS);
        return {H,Rate*(Jump.Height(Age+Frame)-Jump.Height(Age-Frame))/(2*Frame)};
    }

    // The pivot is grounded. Integrate a triangular velocity profile:
    // four frames of extension at 60 Hz, then brake to zero at the socket.
    float RiseTarget=Target;
    float Age=P.Hold, Rate=1;
    // A midrange shooter can cross the arc during the sweep. Use the same
    // rise on either side until travel ends, then stretch only the tail.
    const float End=P.PostTurnS+M.T.ReadTime+M.T.FadeTime;
    constexpr float MidrangeLead=4.f/60;
    if (M.Data[I].Style.Release==FHeroStyle::Midrange && M.T.Perfect-2*MidrangeLead>=End-P.PostTurnS)
    {
        RiseTarget=P.PostTurnS+M.T.Perfect-MidrangeLead;
        const float U=FMath::Clamp((Age-End)/(Target-End),0.f,1.f);
        const float Extra=Target-RiseTarget;
        Age-=Extra*U*U;
        Rate-=2*Extra*U/(Target-End);
    }
    const float Span=FMath::Clamp(RiseTarget-P.PostTurnS-16.f/60,.30f,.40f);
    const float Push=4.f/60;
    const float TopSpeed=2*Peak/Span;
    const float Left=RiseTarget-Age;
    const float T=FMath::Max(0.f,Span-Left);
    if (T<Push) return {.5f*TopSpeed*T*T/Push,Rate*TopSpeed*T/Push};
    const float Speed=TopSpeed*Left/(Span-Push);
    return {Peak-.5f*Speed*Left,Rate*Speed};
}
}

FVector FMatch::ReleaseOffset(int I,EFinish Finish) const
{
    const auto& P=A[I];
    if (Finish==EFinish::Lay && P.Post.Hook && SeatRules[I].HookFlight.Rise>0)
        return FVector(0,0,Height(I));
    FVector Socket;
    V2 Forward=P.Face;
    if (const auto* Step=T.StepBacks.Find(P.MoveClip); Step && !P.CrossAge && Finish!=EFinish::Lay)
    {
        Socket=P.ForwardRig ? Step->ForwardSocket : Step->GuardSocket;
        Forward=P.Lean;
    }
    else
    {
        if (Finish!=EFinish::Jumper && Finish!=EFinish::Fade) return {};
        const auto& Track=JumpShots::Track(*this,I,Finish);
        Socket=P.ForwardRig ? Track.Forward : Track.Guard;
        if (Finish==EFinish::Fade && JumpShots::MovingFade(P) &&
            (P.Hold+(P.FadePickup.ExtraLiftM>0 ? .0001f : 0.f)>=ShotTarget(I) || (P.PostTurnS>0 && P.JumperButtonS &&
                P.Hold+FMath::Min(Clock,Time)<=ShotTarget(I)+UE_KINDA_SMALL_NUMBER)))
            Socket.Z+=JumpShots::FadeLift(*this,I).Height-Track.Height(Track.Release);
    }
    return FVector(Forward*Socket.Y+V2(-Forward.Y,Forward.X)*Socket.X,Socket.Z-T.Hand);
}

float FMatch::JumperApex(int I) const
{
    // Every jumper take releases from the same socket height for a rig; the arc does the rest.
    const auto& Track=JumpShots::OB_Pull_Up;
    return ArcApex((A[I].ForwardRig ? Track.Forward : Track.Guard).Z,0);
}

static float Dist(V2 A, V2 B)
{
    return (A - B).Size();
}
bool FMatch::Facing(const FHooper &Player, V2 Point) const
{
    return (Player.Face | (Point - Player.P).GetSafeNormal()) >= T.Cone;
}
static FString PaceProfile()
{
    FString Section;
    GConfig->GetString(TEXT("Match"),TEXT("PaceProfile"),Section,GGameIni);
    return Section;
}

float FMatch::RegulationSeconds(float Fallback)
{
    GConfig->GetFloat(TEXT("Match"),TEXT("RegulationS"),Fallback,GGameIni);
    const FString Profile=PaceProfile();
    if (!Profile.IsEmpty()) GConfig->GetFloat(*Profile,TEXT("RegulationS"),Fallback,GGameIni);
    return Fallback;
}

void FMatch::Load(const FName *Lineup)
{
    auto *Rules = RimBridge::GRules.get();
    auto *Roster = RimBridge::GRosterTable.get();
    check(Rules && Roster);
    T = *Rules;
    T.Perfect=JumpShots::OB_Pull_Up.Release;
    T.DunkRadius=PowerDunks::PowerRadius(T.DunkRadius);
    SkillAirS=T.Jump;
    SkillSpeedMps=T.JumpSpeed;
    const FString Profile=PaceProfile();
    if (!Profile.IsEmpty())
    {
        GConfig->GetFloat(*Profile,TEXT("PossessionS"),T.Possession,GGameIni);
        GConfig->GetFloat(*Profile,TEXT("OffensiveBoardS"),T.SecondChance,GGameIni);
        GConfig->GetFloat(*Profile,TEXT("Sprint"),T.Sprint,GGameIni);
        GConfig->GetFloat(*Profile,TEXT("JumperFlightS"),T.ShotTime,GGameIni);
        GConfig->GetFloat(*Profile,TEXT("LayFlightS"),T.LayFlight,GGameIni);
        GConfig->GetInt(*Profile,TEXT("MaxPace"),MaxPace,GGameIni);
        T.SharedReference.ClockPossessionS=T.Possession;
        T.SharedReference.ClockOffensiveBoardS=T.SecondChance;
        T.SharedReference.MovementSprint=T.Sprint;
    }
    auto Movement=[&Profile](const TCHAR* Key,float& Value,float Minimum,float Maximum) {
        GConfig->GetFloat(TEXT("OrdinaryMovement"),Key,Value,GGameIni);
        if (!Profile.IsEmpty()) GConfig->GetFloat(*Profile,Key,Value,GGameIni);
        Value=FMath::Clamp(Value,Minimum,Maximum);
    };
    Movement(TEXT("OnBallSpeedScale"),OnBallSpeedScale,.1f,2.f);
    Movement(TEXT("OffBallSpeedScale"),OffBallSpeedScale,.1f,2.f);
    Movement(TEXT("RunAccelMps2"),T.SharedReference.MovementAccelMps2,1,500);
    Movement(TEXT("SlowMps2"),SlowMps2,1,500);
    Movement(TEXT("BrakeMps2"),BrakeMps2,1,500);
    Movement(TEXT("DampingPerS"),T.SharedReference.MovementDampingPerS,1,100);
    Movement(TEXT("AirTimeS"),T.Jump,T.BlockEnd,1);
    Movement(TEXT("TakeoffSpeedMps"),T.JumpSpeed,0,8);
    Movement(TEXT("BlockReactionS"),BlockReactionS,0,1);
    UE_LOG(LogTemp, Display, TEXT("QuickMatch AI schema=%d rate=%.0fHz perceive=%.3fs"), T.Schema, T.Decision.Hz, T.Decision.PerceptionS);
    SwipeStart = .1f;
    auto& Base=T.DefaultTiming;
    Base.DurationS=T.DurationS;
    Base.BreakResolveS=T.BreakResolveS;
    Base.FirstExposureSStart=T.FirstExposureSStart;
    Base.FirstExposureSEnd=T.FirstExposureSEnd;
    Base.RepeatExposureSStart=T.RepeatExposureSStart;
    Base.RepeatExposureSEnd=T.RepeatExposureSEnd;
    Base.LayTime=T.LayTime;
    AddSigTimings(); // Before scaling, like every authored handle.
    T.InitializeMoveTiming();
    DoubleCrossTiming::Install(T);
    QuickDrive::Install(T);
    PostRules.Load();
    auto ReadThrow=[&](const TCHAR* Key,float& Value,float Max)
    {
        GConfig->GetFloat(TEXT("PassFacing"),Key,Value,GGameIni);
        Value=FMath::Clamp(Value,0.f,Max);
    };
    ReadThrow(TEXT("SecureS"),PassFacing.SecureS,.1f);
    ReadThrow(TEXT("BlendS"),PassFacing.BlendS,.1f);
    ReadThrow(TEXT("WrapS"),PassFacing.WrapS,PassFacing.BlendS);
    ReadThrow(TEXT("WrapDeg"),PassFacing.WrapDeg,180.f);
    ReadThrow(TEXT("ToleranceDeg"),PassFacing.ToleranceDeg,45.f);
    ReadThrow(TEXT("ChestDeg"),PassFacing.ChestDeg,65.f);
    ReadThrow(TEXT("HipLagDeg"),PassFacing.HipLagDeg,60.f);
    const TArray<FName> Exhibition=Roster->GetRowNames();
    // Exhibition keeps the base roster and showcases passives. Explicit tiers
    // replay the progression rules from the same immutable data table.
    int32 Level=-1;
    FParse::Value(FCommandLine::Get(),TEXT("-tier="),Level);
    Passives=Level<0 || Level>=2;
    for (int i = 0; i<PlayerCount(); i++)
    {
        auto& Row=Data[i];
        Row=*Roster->FindRow(Lineup ? Lineup[i] : Exhibition[i]);
        // Keep the resolved measurement intact for legacy row readers.
        Row.HeightInches=Row.CourtInches();
        A[i].StrongLeft=Row.LeftHanded;
        A[i].ForwardRig=Row.ForwardRig;
        A[i].VerticalM=Row.VerticalBonusM();
        if(Level>=1)
        {
            auto Raise=[&](FName Stat,int32& Rating)
            {
                if(Stat==Row.Tier1StatA || Stat==Row.Tier1StatB)
                    Rating=FMath::Min(100,Rating+FMath::RoundToInt(Row.Tier1Gain));
            };
            Raise("Pace",Row.Pace); Raise("Handle",Row.Handle);
            Raise("Finish",Row.Finish); Raise("Range",Row.Range);
            Raise("Steal",Row.Steal); Raise("Block",Row.Block); Raise("Power",Row.Power);
        }
        // Frame tuning: a forward's effective Handle, read everywhere Handle is read (FrameMods.h).
        Row.Handle=EffectiveHandle(Row.Handle,Row.AppliesHandlePenalty(A[i].ForwardRig));
    }
}
void FMatch::ApplyCourt(const FString& ArenaName)
{
    if (ArenaName.IsEmpty()) return;
    float Scale = 1.f;
    if (!GConfig->GetFloat(*(TEXT("Arena.") + ArenaName), TEXT("CourtScale"), Scale, GGameIni)) return;
    if (!FMath::IsFinite(Scale) || Scale < .7f || Scale > 1.f) return;
    CourtScale = Scale;
    T.Length *= Scale;
    T.Width *= Scale;
    T.RimInset *= Scale;
    const FString Section = TEXT("Arena.") + ArenaName;
    GConfig->GetFloat(*Section, TEXT("ThreeRadiusM"), ThreeRadiusM, GGameIni);
    GConfig->GetFloat(*Section, TEXT("CornerThreeM"), CornerThreeM, GGameIni);
    COURT_REPORT(TEXT("COURT dimensions %.3f x %.3f inset=%.3f arc=%.3f height=%.3f falloff=%.3f"),
                 T.Length, T.Width, T.RimInset, ThreeLine(), T.RimHeight, T.Arc);
}

void FMatch::Start(int Side, int Seed, const FName *Lineup, int MatchLength, bool ForceAI, const FString& ArenaName, int JoinedSides)
{
    *this = FMatch{};
    Load(Lineup);
    // The full-court 3v3 layout keeps the 24 m length and uses FIBA width
    // and scoring lines. Keep T.Arc as the authored reference for abilities.
    if (ArenaName.IsEmpty())
    {
        T.Width = 15.f;
        ThreeRadiusM = 6.75f;
        CornerThreeM = 6.60f;
    }
    ApplyCourt(ArenaName);
    Legs.Load();
    DefenseRules.Load();
    ThreatRules.Load();
    ThreatRolls.Initialize(Seed ^ 0x54485254);
    BowlRules.Load();
    AlleyRules.Load();
    LayTiming.Load();
    LayRolls.Initialize(Seed ^ 0x4c415955);
    DunkLimits.Load(T.DunkRadius);
    SetDunkLimits(DunkLimits.Enabled);
    CatchRolls.Initialize(Seed ^ 0x4F4F50);
    GConfig->GetFloat(TEXT("Match"),TEXT("LegendaryFreezeS"),LegendaryDurationS,GGameIni);
    GConfig->GetFloat(TEXT("Match"),TEXT("LegendaryBufferS"),LegendaryBufferS,GGameIni);
    LegendaryDurationS=FMath::Max(0.f,LegendaryDurationS);
    LegendaryBufferS=FMath::Clamp(LegendaryBufferS,0.f,LegendaryDurationS);
    GConfig->GetFloat(TEXT("Basket"),TEXT("Restitution"),Restitution,GGameIni);
    GConfig->GetFloat(TEXT("Basket"),TEXT("PosterMarginPct"),PosterMarginPct,GGameIni);
    GConfig->GetFloat(TEXT("Basket"),TEXT("PosterReachM"),PosterReachM,GGameIni);
    Human = ForceAI ? -1 : Side;
    Selected = Human < 0 ? -1 : First(Human);
    Audit.Seed=Seed;
    Rand.Initialize(Seed);
    DunkRolls.Initialize(Seed);
    LayVisualRolls.Initialize(Seed ^ 0x4c415956);
    PassRolls.Initialize(Seed ^ 0x615321);
    HandleRolls.Initialize(Seed);
    BiteRolls.Initialize(Seed ^ 0x42495445);
    ReadRolls.Initialize(Seed ^ 0x52454144);
    FString Test;
    Basics = (FParse::Value(FCommandLine::Get(), TEXT("-autotest="), Test) && Test == "basics");
    Basics &= !ForceAI;
    Opening = Basics ? 0 : Rand.RandRange(0, 1);
    T.Regulation=RegulationSeconds(T.Regulation);
    GConfig->GetFloat(TEXT("Match"),TEXT("OvertimeS"),OvertimeSeconds,GGameIni);
    if (!(OvertimeSeconds>0)) OvertimeSeconds=60.f;
    Time = MatchLength > 0 ? float(MatchLength) : T.Regulation;
    // Leave time for the first floor bounce before collection.
    const bool ShortGame=Time<=60;
    GConfig->GetFloat(TEXT("Basket"),ShortGame ? TEXT("ShortResetS") : TEXT("ResetS"),ResetS,GGameIni);
    GConfig->GetFloat(TEXT("Basket"),TEXT("PickupS"),PickupS,GGameIni);
    ResetS=FMath::Clamp(ResetS,.60f,1.4f);
    PickupS=FMath::Clamp(PickupS,.05f,.3f);
    if(ForceAI) T.Verification.LengthS=FMath::RoundToInt(Time);
    for (int I:Players())
    {
        auto& P=A[I];
        P.TurboLimit = T.MaxTurbo;
        P.SprintRecovery = false;
        P.Fuel = P.TurboLimit;
        P.Meter = T.Ability.MeterStart; // Reads as zero without an Ultimate (Charge).
    }
    // The tip has no possession id until the catch. Local devices are
    // routed after Start, so respect the lobby on this first inbound.
    if (!(JoinedSides & (1 << Opening)))
        Initiator = HoopsAI::PreferredInitiator(*this, Opening, 1);
    Restart(Opening);
    // The first pass retains the authored introduction. Return possession faster
    // after scores, turnovers and out-of-bounds calls.
    if (!Basics)
    {
        GConfig->GetFloat(TEXT("Basket"),ShortGame ? TEXT("ShortPassS") : TEXT("ReturnPassS"),T.Inbound,GGameIni);
        T.Inbound=FMath::Clamp(T.Inbound,.25f,1.f);
    }
    Event(TEXT("TIPOFF"), Owner);
}
V2 FMatch::Bound(V2 P) const
{
    return V2(FMath::Clamp(P.X, -T.Length * .5, T.Length * .5),
              FMath::Clamp(P.Y, -T.Width * .5, T.Width * .5));
}
V2 FMatch::OrbitalSpot() const
{
    const double Radius=Data[Caller].UltimateArcM;
    const V2 Away=Origin-Goal;
    if(Away.Size()>=Radius) return Origin;
    const V2 Radial=Away.IsNearlyZero()?V2(Team?1:-1,0):Away.GetSafeNormal();
    const V2 Target=Goal+Radial*Radius;
    if(Target.Equals(Bound(Target))) return Target;
    // Both sidelines are farther away than the arc. Intersect the baseline.
    const double X=Bound(Target).X;
    const double Y=FMath::Sqrt(FMath::Max(0.,Radius*Radius-FMath::Square(X-Goal.X)));
    return V2(X, (Away.Y==0 ? (Team?-1:1) : FMath::Sign(Away.Y))*Y);
}
float FMatch::Height(int I) const
{
    const auto& P=A[I];
    if (Phase==EPlay::Shot && Ultimate && I==Owner && IsPlayer(Caller) && Data[Caller].UltimatePrimary=="ApexThree")
        return OrbitalLift(Elapsed);
    if (P.JumpPassAge>=0) return P.JumpPassHeight(P.JumpPassAge,AlleyRules.GravityMps2);
    if (P.Stun>AlleyRules.StumbleS && P.Pose=="Charge_Stumble")
    {
        const float Fall=FMath::Sqrt(2*P.AlleyLift/AlleyRules.GravityMps2);
        const float Age=FMath::Max(0.f,Fall+AlleyRules.StumbleS-P.Stun);
        return FMath::Max(0.f,P.AlleyLift-.5f*AlleyRules.GravityMps2*Age*Age);
    }
    if (Phase==EPlay::Dunk && I==Owner)
    {
        const auto Flight=DunkFlight::Path(*this);
        if (Elapsed>=Flight.Takeoff) return float(Flight.Lift(Elapsed));
    }
    if (!P.FinishClip.IsNone()) return P.FinishLift;
    // Keep a single arc across the hook release. Grounded post hooks stay down.
    const bool HookGather=P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook;
    if (HookGather || (P.Pose=="Hook_Left" && P.PostReleaseLift>0 && P.PoseTime>0 && !P.Air))
    {
        const auto& Flight=SeatRules[I].HookFlight;
        if (Flight.Rise>0)
        {
            const float Age=HookGather ? P.Post.Age : Flight.Span()-P.PoseTime;
            const float Air=(Age-Flight.Plant)/Flight.Rise-1;
            return Flight.PeakM*FMath::Max(0.f,1.f-Air*Air);
        }
        const float Span=PostRules.HookS+PostRules.FollowS;
        const float Age=HookGather ? P.Post.Age : Span-P.PoseTime;
        const float Air=(Age/Span-.61f)/.235f;
        return .25f*FMath::Max(0.f,1.f-Air*Air);
    }
    // MoveClip can outlive the shot. Only the jumper follow-through owns
    // its recovery clock. A reaction pose or new jump has its own height.
    if (const auto* D=T.StepBacks.Find(P.MoveClip);
        D && (P.CrossAge || P.Hold || (P.Pose=="Jumper" && P.PoseTime && !P.Air)))
    {
        if (P.Hold && P.SupportS>0)
        {
            // Rejoin at the planted interval. The shooting jump never moves.
            const float hop=P.Hold-P.SupportS;
            if (hop<D->LandS)
                return D->Sample(hop).Z;
        }
        return D->Sample(P.CrossAge ? P.CrossAge : P.Hold ? P.Hold : D->DurationS-P.PoseTime).Z;
    }
    if ((P.Hold && (P.Finish==EFinish::Jumper || P.Finish==EFinish::Fade)) ||
        (!P.Hold && P.PoseTime && (P.Pose=="Jumper" || P.Pose=="Fadeaway") && !P.Air))
    {
        const auto& Track=JumpShots::Track(*this,I,P.Finish);
        if (JumpShots::MovingFade(P)) return JumpShots::FadeLift(*this,I).Height;
        if (!P.Hold && P.Pose=="Fadeaway" && P.PostReleaseLift>=0)
        {
            // Continue the rise from the release sample. Use at least the authored
            // fall acceleration and land within the existing recovery lock.
            const float Span=Track.Land-Track.Release;
            const float Age=FMath::Max(0.f,Track.Ready-Track.Release-P.PoseTime);
            if (Age>=Span) return 0;
            const float Peak=Track.Height(Track.Release);
            float HalfGravity=FMath::Max(Peak,P.PostReleaseLift+P.PostReleaseSpeed*Span)/(Span*Span);
            // A rushed release can still be extending. Preserve its tangent
            // and constrain both the remaining rise and the landing time.
            if (P.PostReleaseSpeed>0 && Peak>P.PostReleaseLift)
                HalfGravity=FMath::Max(HalfGravity,FMath::Square(P.PostReleaseSpeed)/(4*(Peak-P.PostReleaseLift)));
            return FMath::Max(0.f,P.PostReleaseLift+Age*(P.PostReleaseSpeed-HalfGravity*Age));
        }
        const float Age=P.Hold ? Track.Release*P.GatherProgress(ShotTarget(I)) : Track.Ready-P.PoseTime;
        // The early preparation bounce is not a takeoff for a neutral set
        // shot. Preserve moving plants, catch entries and the full jump.
        if (P.Hold && Age<Track.Dip && P.Finish==EFinish::Jumper &&
            P.ScoreStyle==EScoreStyle::Ordinary && !P.PostTurnS && !P.Post.Active &&
            !P.CatchJumper && !Ultimate && P.Lean.IsNearlyZero() && P.Velocity.IsNearlyZero() &&
            FMath::Abs(V2::Distance(P.P,Rim(Team))-P.PressD)<UE_KINDA_SMALL_NUMBER)
            return 0;
        return Track.Height(Age);
    }
    if (A[I].Lay)
    {
        const auto& Profile=MoveTiming(A[I].MoveClip);
        const double Extra=SpinSupport::Extra(P,Profile);
        if (Extra>0)
        {
            const double End=Profile.LaneOpenS/P.GroundRate+Extra;
            const double Rise=FMath::Clamp((P.LayElapsed-End)/(P.LaySpan-End),0.,1.);
            return FHooper::LayPeakM*FMath::Sin(Rise*HALF_PI);
        }
        const float Lift=A[I].Lay-Profile.LaneOpenS;
        if (Lift>0)
            return FHooper::LayPeakM * FMath::Sin(Lift * HALF_PI / (Profile.LayTime-Profile.LaneOpenS));
    }
    if (P.LayReleaseLift>0 && P.PoseTime>0 && P.LayFollowSpan>0 && !P.Air &&
        (P.Pose=="Layup_L" || P.Pose=="Layup_R" || P.Pose=="Putback"))
    {
        const float Age=P.LayFollowSpan-P.PoseTime;
        const float Land=FHooper::LayLandingS(P.LayFollowSpan);
        return P.LayReleaseLift*(1.f-FMath::SmoothStep(0.f,Land,Age));
    }
    if (Phase == EPlay::Dunk && I == Owner)
    {
        if (!Ultimate && DunkTrack()) return DunkTrack()->Root(P.ForwardRig,Elapsed).Z;
        return 0;
    }
    return AirHeight(A[I]);
}
void FMatch::Event(FString Msg, int I, bool Impact)
{
    if (AlleyProbe!=EAlleyProbe::Off) return;
    if (Msg==TEXT("BLOCK!")) ++BoxScore[I].Blocks;
    if (Msg==TEXT("STEAL") || Msg==TEXT("INTERCEPT") || Msg==TEXT("SWIPE"))
    {
        ++BoxScore[I].Steals;
        Action={EActionBanner::Stolen,I,-1,Live};
    }
    else if (Msg==TEXT("PASS TIP"))
        Action={EActionBanner::Tipped,I,-1,Live};
    Message = Msg;
    Actor = I;
    Notice = T.Notice;
    if (Impact)
    {
        Shake = T.Shake;
        Flash = T.Flash;
    }
    COURT_REPORT(TEXT("T3 %.2f id=%d owner=%d %s %s [%d-%d]"), Live, Id, Owner,
           *Data[I].Id.ToString(), *Msg, Score[0], Score[1]);
}
// A host can skip the opening throw by awarding possession or re-dealing
// the inbound. Finish the server's entry before testing court eligibility.
static void FinishOpeningEntry(FMatch& M)
{
    if (M.Phase!=EPlay::Inbound || M.Resetting || M.Basics || !M.IsPlayer(M.Owner) ||
        !M.OffCourt(M.Owner) || M.A[M.Owner].P!=M.Origin) return;
    M.A[M.Owner].P=M.A[M.Owner].Prev=M.Rim(1-M.Team);
    M.A[M.Owner].Velocity={};
}

void FMatch::Restart(int Side, bool Out, bool AfterMake, bool DeadBall)
{
    FinishOpeningEntry(*this);
    Stroke={}; Split={}; FreeBeat={}; PalmOwner=-1;
    Spill={};
    Alley={};
    ClearLegendary();
    Samples.Reset();
    NextRead=Live;
    Transition=-1;
    Takeaway=-100; // A retained out-of-bounds inbound also ends the live break.
    Audit.Tracking=false;
    for(auto& Plan:MakeArrayView(Plans,PlayerCount())) Plan={};
    BoundaryReset=false;
    Resetting=(AfterMake || DeadBall || Out) && !Basics;
    if (!AfterMake) for (auto& Q:ActiveAthletes()) Q.FinishClip=NAME_None;
    ScoredReset=AfterMake;
    ScoreRunout=AfterMake && IsPlayer(Owner) && Runout[Owner].Kind==FRunout::Finish;
    BackcourtLeft=-1;
    MadeBackcourt=MadePossession=AfterMake;
    ResetAge=0;
    InboundRead={};
    FallSpeed=-2.0f;
    RollSpeed=.64f;
    ClearGlass();
    bool Flip = Team != Side || !Id;
    if (Out && !Flip)
    {
        // A deflection out gives the offense a new clock without changing
        // possession. Keep play history and statistics. Retire the old routes.
        HoopsAI::FSetCall Fresh;
        for (int K=0; K<2; ++K)
        {
            Fresh.Previous[K]=Audit.Set.Previous[K];
            Fresh.FreelanceBalance[K]=Audit.Set.FreelanceBalance[K];
        }
        Fresh.Forced=Audit.Set.Forced;
        Audit.Set=Fresh;
        Audit.Trio={};
        Audit.Help={};
        Audit.JumpRead={};
        Audit.KickId=Audit.KickFrom=Audit.KickTo=Audit.RimCutter=-1;
        Audit.KickAt=-100;
        ScreenWait[Side]=0;
        for (int I:Players())
        {
            Audit.Picks[I]={};
            A[I].ScreenWindow={};
            if (TeamOf(I)==Side) A[I].Cool=0;
        }
    }
    RejectTime = 0;
    if (Id && Team != Side)
        Change(Side);
    Team = Side;
    Ultimate = Bank = false;
    Passer = -1;
    Attempt = 0;
    PassReceiver=First(Side);
    Owner=PassReceiver+1;
    if (TeamOf(Initiator)==Side)
    {
        // If the preferred handler is unavailable, use the best eligible handle.
        int Best=INDEX_NONE;
        for (int J:TeamPlayers(Side))
        {
            if (!CanReceive(J)) continue;
            if (J==Initiator) { Best=J; break; }
            if (Best<0 || Data[J].Handle>Data[Best].Handle) Best=J;
        }
        if (Best>=0) PassReceiver=Best;
    }
    InboundRead.Fixed=IsPlayer(NextReceiver) && TeamOf(NextReceiver)==Side;
    if (InboundRead.Fixed) PassReceiver=NextReceiver;
    if (Owner==PassReceiver) Owner=Teammates(PassReceiver)[0];
    NextReceiver = -1;
    FollowReceiver(PassReceiver);
    Last = Owner;
    Phase = EPlay::Inbound;
    Elapsed = 0;
    Duration = T.Inbound / Data[Owner].Ratings().PassSpeed();
    Clock = T.Possession;
    RimHit = BlockedAttempt = false;
    double S = Side ? -1 : 1;
    V2 Own = Rim(1 - Side);
    for (int i = 0; i<PlayerCount(); i++)
    {
        auto &P = A[i];
        P.Cancel();
        P.JumpPassAge=-1;
        P.LastCross = -100;
        P.Route = ERoute::Space;
        P.RouteTime = 0;
        P.Contact = -1;
        P.Cut = P.Stun = 0;
        P.SprintCommit=0;
        P.Bowl={};
        if (!Resetting) P.Air=P.BlockPeakS=0;
        if (!P.Air) P.NormalJump=false;
        P.Hold = P.Help = P.Palm = P.Plant = P.Stance = 0;

        if (!Resetting) Runout[i]={};
        // The make changes possession, not a grounded player's momentum.
        // Keep the actual stride into the inbound motor. A committed finish
        // or closeout carries its own landing velocity across this handoff.
        if (!Resetting || !AfterMake || Runout[i].Kind!=FRunout::None ||
            P.Air || P.Down || P.Landing || !P.FinishClip.IsNone())
            P.Velocity=Runout[i].Travel;
        const int Lane=i%TeamSize;
        Formation[i]=TeamOf(i)==Side ? Own+V2(4*S,(i==PassReceiver ? -2 : 2)*S)
            : Lane==2 ? V2(S,4.5*S) : V2((Lane ? 3 : -1)*S,(Lane ? 2 : -2)*S);
        if (!Resetting)
        {
            P.P=Formation[i];
            P.Face = V2(TeamOf(i) ? -1 : 1, 0);
        }
        else
        {
            P.Lock=P.Stun=P.Whiff=P.Call=P.Retreat=0;
            if(P.Pose!="React_Wave" && Runout[i].Kind!=FRunout::Finish) P.PoseTime=0;
            P.Sprinting=P.Brace=false;
        }
    }
    Origin = Out ? Bound(Ball) : Own;
    if (Out && FMath::Abs(Ball.X)<T.Length*.5)
        Origin.Y=(Ball.Y>0 ? 1 : -1)*T.Width*.5;
    // Keep both feet behind the line, offset from the basket support.
    V2 ThrowAt=Origin;
    if (Out && FMath::Abs(Origin.Y)>=T.Width*.5)
        ThrowAt.Y+=FMath::Sign(Origin.Y)*.60;
    else
    {
        ThrowAt.X=(Out ? FMath::Sign(Origin.X) : -S)*(T.Length*.5+.60);
        if (FMath::Abs(ThrowAt.Y)<1.4) ThrowAt.Y=ThrowAt.Y<0 ? -1.4 : 1.4;
    }
    if (Resetting)
    {
        Formation[Owner]=ThrowAt;
        if(Out) Formation[PassReceiver]=Origin*.6;
        Goal=Formation[PassReceiver];
        if (Out) SetBoundaryDefense();
        return;
    }
    if (!Basics) Origin=ThrowAt;
    A[Owner].P = Origin;
    if (Out)
        A[PassReceiver].P = Origin * .6;
    Goal = A[PassReceiver].P;
    Ball = Origin;
    if (Flip)
        Matchups(PassReceiver);
    Z = T.InboundHeight;
}
void FMatch::Gain(int I)
{
    FinishOpeningEntry(*this);
    if (Phase==EPlay::Inbound && Resetting && Owner!=I && OffCourt(Owner))
    {
        Runout[Owner].Kind=FRunout::Return;
        Runout[Owner].Travel=A[Owner].Velocity;
    }
    Stroke={};
    Runout[I]={};
    Trap={};
    Containment={};
    GatheringLoose=Phase==EPlay::Loose;
    TipEscapeUntil=-1;
    // A passer recovering her own deflected pass needs a new angle.
    // Remember a short lateral dribble, not a fresh decision to throw
    // through the same hand. Bobbled catches and stripped dribbles differ.
    if (GatheringLoose && Spill.Active() && !Spill.Stripped && Spill.Passer==I &&
        IsPlayer(Last) && TeamOf(Last)!=TeamOf(I))
    {
        const V2 Away=(A[I].P-A[Last].P).GetSafeNormal();
        const V2 Side(-Away.Y,Away.X);
        auto Option=[&](double Sign) {
            return HoopsAI::CourtTarget(*this,A[I].P+Away*.48+Side*(Sign*1.55));
        };
        auto Space=[&](V2 Point) {
            double Room=V2::Distance(Point,A[I].P);
            for (int J:Players()) if (J!=I) Room=FMath::Min(Room,V2::Distance(Point,A[J].P));
            // Prefer the side that opens the original passing lane. Simply
            // backing up can leave the same defender between both players.
            if (IsTeammate(I,PassReceiver))
                Room+=FMath::Min(1.5,double(FMath::PointDistToSegment(
                    FVector(A[Last].P,0),FVector(Point,0),FVector(A[PassReceiver].P,0))));
            return Room;
        };
        const V2 Left=Option(-1),Right=Option(1);
        TipEscapeTarget=Space(Left)>Space(Right)?Left:Right;
        TipEscapeUntil=Live+.46;
    }
    const bool BoardCatch=GatheringLoose && ReboundAvailable && A[I].BoardCarry;
    if (GatheringLoose && ReboundAvailable)
    {
        ++BoxScore[I].Rebounds;
        if (TeamOf(I)==Team) ++SeatEvents[I].OffensiveBoards;
    }
    ReboundAvailable=false;
    if (GatheringLoose && Spill.FailedPickup && TeamOf(I)!=TeamOf(Last)) ++A[Last].Turnovers;
    else if (Spill.Active() && TeamOf(I)!=TeamOf(Spill.Passer)) ++A[Spill.Passer].Turnovers;
    Spill={};
    const bool WasAlley=Alley.Valid();
    Alley={};
    for (auto& Q:ActiveAthletes()) Q.FinishClip=NAME_None;
    DunkActor=DunkIndex=-1;
    DunkEntrySpeed=0;
    DunkRunRate=1;
    for (auto& Gesture : MakeArrayView(Gestures,PlayerCount())) Gesture={};
    ClearGlass();
    Audit.BreakOwner=Audit.UnsafeOwner=-1;
    if(Audit.InFlight>=0)
    {
        if(Audit.InFlight==I) ++Audit.Made; else ++Audit.Failed;
        Audit.InFlight=-1;
    }
    if (Team != TeamOf(I) || !Id)
        Matchups(I);
    A[Owner].LastCross = -100;
    Resetting=false;
    if(Id && Team!=TeamOf(I) && Phase!=EPlay::Inbound) Transition=Live;
    // A secured rejection can transfer directly from shot/dunk without a
    // loose-ball frame. A deflection alone never reaches Gain.
    if (Team!=TeamOf(I)) MadeBackcourt=MadePossession=false;
    const bool DefensiveGain=Team!=TeamOf(I) &&
        (Phase==EPlay::Pass || Phase==EPlay::Carry || Phase==EPlay::Tell ||
         Phase==EPlay::Shot || Phase==EPlay::Dunk || (Phase==EPlay::Loose && (RimHit || BlockedAttempt)));
    InboundHandler=Phase==EPlay::Inbound ? I : -1;
    // Restart already assigned Team on a dead ball. For live recoveries
    // compare sides before Change, including an uncredited loose-ball pickup.
    PossessionReceiver=(InboundHandler==I || TeamOf(I)!=Team) ? I : INDEX_NONE;
    CatchBoundaryUntil=PossessionReceiver==I ? Live+LiveResidual+.65 : -1;
    if(Phase==EPlay::Inbound) ControlAt=Live;
    const bool FreshControl=Phase==EPlay::Inbound || Team!=TeamOf(I) || !Id || RimHit || BlockedAttempt;
    bool Catch = Phase == EPlay::Pass && Team == TeamOf(I);
    Passer = Catch ? Owner : -1;
    if (EarnedSpecials())
    {
        if (Phase==EPlay::Loose && (RimHit || BlockedAttempt)) SecureMiss(I);
    }
    else if (Phase == EPlay::Loose && Team != TeamOf(I) && (RimHit || BlockedAttempt))
        Award(I, Board, T.BoardAward);
    if (!Id || Team != TeamOf(I))
        Change(TeamOf(I));
    if (Team != TeamOf(I))
    {
        Clock = T.Possession;
    }
    else if (RimHit)
        Clock = T.SecondChance;
    RimHit = BlockedAttempt = false;
    A[Owner].Cancel();
    A[I].Cancel();
    A[I].JumpPassAge=-1;
    A[I].Exposed = Catch && !A[I].Shield ? T.Exposure : 0;
    Ultimate = Bank = false;
    Attempt = 0;
    Owner = Last = I;
    Team = TeamOf(I);
    Phase = EPlay::Carry;
    if (InFrontcourt(A[I].P)) BackcourtLeft=-1;
    else if (FreshControl) BackcourtLeft=AdvanceLimitS;
    if(DefensiveGain)
    {
        Takeaway=Live;
        // A live stop is the normal chance, so a charged teammate's fallback clock starts over.
        for (int J:Players())
            if (TeamOf(J)==Team && UltimateWaitAt[J]>=0) UltimateWaitAt[J]=Live;
    }
    if (A[I].Air)
    {
        if (!BoardCatch) { A[I].Stride={}; A[I].BoardCarry=false; }
    }
    Split={}; FreeBeat={}; PalmOwner=-1;
    Dribbling=false;
    HandleBeat={};
    ShieldBounce={};
    CarryTurn={};
    A[I].DeadDribble=false;
    A[I].StepBonusS=0;
    A[I].Caught = 0;
    ThreatState={};
    if (Catch && IsTeammate(I,Passer) && !OopFinish && !WasAlley)
        ThreatState.Move=TripleThreat::EMove::Catch;
    CatchPumpPlanted=false;
    CatchDribbleAvailable=ThreatState.Move==TripleThreat::EMove::Catch;
    FollowReceiver(I);
    if (ProtectCatch(I))
        A[I].Velocity=HoopsAI::CourtVelocity(*this,I,A[I].Velocity,1.f/T.Verification.SimulationHz);
    // Keep the contact point on the catch frame, then draw it into the hand.
    if (!GatheringLoose)
    {
        Ball = A[I].P;
        Z = 1;
    }
    TrioSkills::OnBasketballEvent(*this,{TrioSkills::EEvent::Gain,I,I,Team,Id});
}
void FMatch::Break(int I)
{
    if (!A[I].Hot)
        A[I].Chain = 0;
}
// Called exactly on the positive-to-zero crossing, before any fresh input.
bool FMatch::ContinueAtHorn()
{
    if (StopLeft>0) return true;
    if (Phase==EPlay::Dunk) return true;
    if (Phase==EPlay::Tell) return Caller==Owner && UltimateDunks(Data[Caller].UltimatePrimary);
    if (Phase==EPlay::Carry) return A[Owner].Hold && A[Owner].Committed && LaunchGather(Owner);
    if (Phase!=EPlay::Shot) return false;
    if (!Ultimate) return true;
    // These two cinematics enter Shot before the ball leaves the hand.
    const auto& D=Data[Caller];
    if (D.UltimatePrimary=="ApexThree")
        return Elapsed>=Duration-D.UltimateFlightS+D.UltimateApexReleaseS;
    if (D.UltimatePrimary=="DoubleSpinFade")
        return Elapsed+D.UltimateTellS>=D.UltimateTiming.BallRelease;
    return true;
}

void FMatch::Basket()
{
    if (Phase==EPlay::Final || (Time<=0 && !HornAttempt)) return;
    Alley={};
    if(Harness) Audit.FieldGoal(*this,true);
    Action.Basket(Owner, Points, Phase == EPlay::Dunk, PosterLocked, Live);
    BoxScore[Owner].Shot(true,Points==3);
    if (Phase==EPlay::Shot && !Scoop) ++SeatEvents[Owner].JumpMakes;
    BoxScore[Owner].Points+=Points;
    if (Phase==EPlay::Dunk) ++BoxScore[Owner].Dunks;
    Score[Team] += Points;
    if (HornAttempt)
    {
        HornAttempt=false;
    }
    if (Ultimate) OnUltimateResolved.Broadcast(Caller);
    if (Passives && Live-ControlAt<=4)
        for (int J:Teammates(Owner))
            if (Data[J].SkillKit()=="Skill_Riptide_Outlet" && !A[J].Passive && !A[J].TurboExhausted())
            {
                A[J].Passive=true;
                A[J].Fuel=FMath::Min(TurboCapacity(J),A[J].Fuel+30);
            }
    if(Ultimate && (Data[Caller].UltimatePrimary=="PartnerMonsterDunk" || Data[Caller].UltimatePrimary=="VerticalMonsterDunk"))
    {
        BrokenEnd=Team; Repair=1.8f; CrewTime=Data[Caller].BreakResetWallS;
        int Mask=0;
        for(int J=0;J<PlayerCount();++J)
            if(J!=Owner && V2::Distance(A[J].P,Rim(Team))<=Data[Caller].BreakRadiusM) Mask|=1<<J;
        Knock(Mask,Data[Caller].BreakHoldWallS+Data[Caller].BreakGetUpS);
    }
    else if (Phase==EPlay::Dunk && (Ultimate || A[Owner].Hot ||
        (PosterLocked && PosterMonster) || (A[Owner].Finish==EFinish::Power && Distance>=5)))
    {
        // Reuse the break rig without applying an Ultimate's area knockdown.
        BrokenEnd=Team;
        Repair=1.8f;
    }
    if (EarnedSpecials() && Harness)
        COURT_REPORT(TEXT("PACE SCORE id=%d source=%s points=%d any=%d actor=%d live=%.3f"),Id,
            Ultimate ? TEXT("ultimate") : TEXT("plain"),Points,int(Economy.Any),Owner,Live);
    if (!EarnedSpecials() || !Ultimate) Award(Owner, Make, T.MakeAward);
    if(Ultimate) TracePlay(TEXT("score"),Owner);
    if (IsTeammate(Owner,Passer))
    {
        const bool Relay=Ultimate && Caller==Passer;
        const bool Credit=EarnedSpecials() ?
            !Ultimate && A[Owner].Caught<=ChargeRules().AssistWindowS :
            A[Owner].Caught<=T.AssistTime || Relay;
        if (Harness && (Credit || Relay))
            COURT_REPORT(TEXT("TRIO ASSIST id=%d live=%.3f actor=%d scorer=%d"), Id, Live, Passer, Owner);
        if (Credit)
        {
            ++BoxScore[Passer].Assists;
            Award(Passer, Assist, T.AssistAward);
        }
    }
    if (EarnedSpecials() && !Ultimate) CreditSupport(Owner,true);
    if (Phase == EPlay::Dunk)
    {
        if (!PosterLocked) HoldFrame = Basics ? T.ImpactHold : 0;
        // A broken hoop can start its repair while the Swing is still
        // descending. Keep the full grip release and landing clock.
        const bool Extended=!Basics && !OopFinish && (SwingUltimate() || (!Ultimate && BrokenEnd<0)) &&
            (PosterLocked || A[Owner].Finish==EFinish::Power || A[Owner].Finish==EFinish::Auto);
        const auto* Track=Ultimate ? nullptr : DunkTrack();
        A[Owner].Landing=A[Owner].LandingSpan=Track ? float(Track->Land-Track->Contact) : Extended ? .68f : T.LandingBlend;
        if (Ultimate && Data[Caller].UltimatePrimary=="PivotSpinDunk")
        {
            const auto& Timing=Data[Caller].UltimateTiming;
            A[Owner].Landing=A[Owner].LandingSpan=Timing.Land-Timing.RimContact;
        }
        if (Ultimate && (Data[Caller].UltimatePrimary=="ShammgodDunk" || Data[Caller].UltimatePrimary=="UpAndUnder"))
            A[Owner].Landing=A[Owner].LandingSpan=A[Owner].FinishLand-A[Owner].FinishAge;
        A[Owner].LongLanding = A[Owner].SigMove==SigMoves::EMove::Dunk;
        if (Extended && !Track && !Alley.Valid() && DunkRunRate>1)
        {
            // A track owns its landing. For the free run, continue the
            // actual tangent at the rim, never the faster takeoff speed.
            const double Hz=T.Verification.SimulationHz;
            const double Span=FMath::Min(double(Duration),1./Hz);
            const double Rate=(1.-DunkProgress(float(1.-Span/Duration)))/Span;
            FinishRun(Owner,(Goal-Origin)*Rate);
        }
    }
    if(Ultimate && Data[Caller].UltimatePrimary=="ApexThree")
        for(int J:RivalOrder(Owner))
            if(V2::Distance(A[J].P,Rim(Team))<=Data[Caller].UltimateWaveM)
            {A[J].Pose="React_Wave"; A[J].PoseTime=Data[Caller].CinemaWaveWallS;}
    if (Runout[Owner].Kind!=FRunout::Finish)
    {
        A[Owner].Pose = "Celebrate_Score";
        A[Owner].PoseTime = T.Notice;
    }
    for (int J:Teammates(Owner)) Break(J);
    for (int i = 0; i<PlayerCount(); i++)
        if (TeamOf(i) != Team && A[i].Hot)
        {
            A[i].Sparks = T.Sparks;
            A[i].Hot = false;
            A[i].Chain = 0;
        }
    auto &P = A[Owner];
    bool Ignite = !P.Hot && ++P.Chain >= T.RailCount;
    P.Hot |= Ignite;
    if (P.Hot && !P.TurboExhausted())
        P.Fuel = P.TurboLimit;
    Event(Ignite                 ? TEXT("THIRD RAIL!")
          : Phase == EPlay::Dunk ? TEXT("SLAM  +2")
          : Points == T.Outside  ? TEXT("SPLASH  +3")
                                 : TEXT("BUCKET  +2"),
          Owner, Phase != EPlay::Dunk && Points != 3);
    if (PosterLocked)
    {
        // Rim-breaking specials already handled the whole impact circle.
        // Respect their recovery protection and never knock the same body twice.
        if (Ultimate && !A[PosterDefender].Down) Knock(1<<PosterDefender,1.4f);
        Flash=Shake=0;
#if defined(__EMSCRIPTEN__)
        // Start the illustrated poster recovery at the slam. A protected
        // defender who resisted Knock must stay on their feet.
        auto& Defender = A[PosterDefender];
        if (Defender.Down > 0)
            Defender.Fallen = Defender.Down = .55f + 4.f + .45f;
#endif
        PosterRecovery=A[PosterDefender].Down;
        PosterSlamAt=PosterElapsed;
    }
    PosterLocked=false;
    if (Time <= 0)
        Horn();
    else
        Restart(1 - Team, false, true);
}
void FMatch::Horn()
{
    HornAttempt=false;
    ClearLegendary();
    if (!Harness && Score[0] == Score[1])
    {
        ++OT;
        Time=OvertimeSeconds;
        RegulationResidual=0;
        const int Side=(OT%2) ? 1-Opening : Opening;
        Victims=0;
        Repair=CrewTime=Grace=0;
        // A new period starts in the opening formation. The last ball
        // belongs to the previous period, even when it forced overtime.
        for(auto& Q:ActiveAthletes())
        {
            Q.Fallen=Q.Down=Q.Landing=Q.Air=0;
            Q.Lock=Q.Whiff=Q.Call=Q.Retreat=Q.PoseTime=0;
            Q.Sprinting=Q.Brace=false;
        }
        Change(Side, true);
        Team = Side;
        Restart(Side);
        for(auto& Q:ActiveAthletes()) Q.Prev=Q.P;
        TrioSkills::OnBasketballEvent(*this,{TrioSkills::EEvent::Overtime,Owner,PassReceiver,Team,Id});
        Event(TEXT("OVERTIME"), Owner);
        return;
    }
    if(Audit.InFlight>=0){ ++Audit.Failed; Audit.InFlight=-1; }
    Phase = EPlay::Final;
    for (auto &P : ActiveAthletes())
    {
        P.Hot = false;
        P.Chain = 0;
        P.FadePickup={};
        // A held one-leg release can expire before the gather reaches its lift.
        if (P.ScoreStyle==EScoreStyle::OneLegFade)
        {
            P.JumperButtonS=0;
            P.ScoreStyle=EScoreStyle::Ordinary;
        }
    }
    Event(TEXT("FINAL"), Owner);
    if (Harness)
        for (int I:Players())
        {
            const auto& Line=BoxScore[I];
            COURT_REPORT(TEXT("UI BOX seed=%d side=%d actor=%d hero=%s points=%d dunks=%d steals=%d blocks=%d"),
                Audit.Seed,TeamOf(I),I,*Data[I].Id.ToString(),Line.Points,Line.Dunks,Line.Steals,Line.Blocks);
        }
}
void FMatch::BeginLoose(int Touch, bool Iron)
{
    Stroke={}; Split={}; FreeBeat={}; PalmOwner=-1;
    Spill={};
    Swat={};
    Alley={};
    if(Audit.InFlight>=0){ ++Audit.Failed; Audit.InFlight=-1; }
    // Recovering a blocked field goal earns a board, but only iron resets the offensive clock.
    const bool FieldGoal = Phase == EPlay::Shot || Phase == EPlay::Dunk;
    // A failed gather can also enter Loose. Only a rim miss or a
    // defender's rejection counts as a shot and makes a board available.
    ReboundAvailable=FieldGoal && (Iron || (IsPlayer(Touch) && TeamOf(Touch)!=Team));
    if (ReboundAvailable) BoxScore[Owner].Shot(false,Points==3);
    BlockedAttempt = FieldGoal && !Iron;
    if (BlockedAttempt && A[Owner].HookCarryS>0)
    {
        // A rejection ends the hook stride before the impact freeze.
        A[Owner].HookCarryS=0;
        A[Owner].Velocity={};
    }
    if (Harness && FieldGoal)
        Audit.FieldGoal(*this, false);
    Break(Owner);
    // Replacing the follow-through clock here would restart a runner's
    // airborne time on the rebound, cancelling the brake after landing.
    // A block can also arrive before a rushed post fade has landed.
    const auto& Shooter=A[Owner];
    const bool StepFlight=Shooter.Pose=="Jumper" && Shooter.Finish==EFinish::StepBack &&
        !Shooter.Air && T.StepBacks.Find(Shooter.MoveClip);
    const bool InFlight=(StepFlight || Shooter.LayReleaseLift>0 ||
        (Shooter.PostReleaseLift>=0 && Shooter.Pose=="Fadeaway")) && Height(Owner)>0;
    if (Runout[Owner].Kind!=FRunout::Finish && !InFlight)
    {
        A[Owner].Pose = "Frustrated_Miss";
        A[Owner].PoseTime = T.Notice;
    }
    Passer = -1;
    Last = Touch;
    RimHit = Iron;
    LooseZ = Z;
    if (!Iron)
        ClearGlass();
    else
        Reserved = INDEX_NONE; // A box-out wins position, never a guaranteed catch.
    LooseMove=NAME_None;
    Phase = EPlay::Loose;
    Elapsed = 0;
    Duration = T.BounceTime;
    Origin = Ball;
}
void FMatch::Loose(int Touch, bool Iron)
{
    BeginLoose(Touch,Iron);
    V2 Scatter=Iron ? ReboundSpot-Origin :
        V2(Team ? 1 : -1, Rand.FRandRange(-1.f, 1.f))*T.BounceRange;
    if (Iron && Scatter.Size()<.55) // Short misses and rejected dunk finishes
        Scatter=V2(Team ? 1 : -1,Rand.FRandRange(-1.f,1.f))*1.1;
    // Long caroms leave the iron flatter. Keep the pre-shot read as the
    // direction of departure, never a forced arrival or a homing target.
    const double Pop=Iron ? LooseRace::CaromPop(Scatter.Size()) : 1.6;
    LooseRace::Launch(*this,FVector(Scatter/FMath::Max(.01f,Duration),Pop));
    if (Time <= 0)
        Horn();
}
bool FMatch::TryPoster(int Defender,bool HandContact)
{
    auto& D = A[Defender];
    const auto& P = A[Owner];
    const auto* Track=DunkTrack();
    const bool OopSlam=Alley.Valid() && AlleyCaught;
    // The lane matchup was paid and resolved at release. This defender
    // follows the paired reaction at impact without a second block jump.
    const bool PairedOop=OopSlam && Alley.PosterMark==Defender && Track;
    if (Phase!=EPlay::Dunk || !MayDunk(Owner,true) || Ultimate || OopFinish || PosterLocked || TeamOf(Defender)==Team ||
        D.Down || (Alley.Valid() && !AlleyCaught)) return false;
    if (PairedOop)
    {
        if (Elapsed+UE_KINDA_SMALL_NUMBER<Track->Impact) return false;
    }
    else if (!PosterRange() || !D.NormalJump || D.RearClaw ||
        !BlockActive(D) || !(OopSlam ? P.Fuel+Data[Owner].PosterEdge(Data[Defender])>D.Fuel : PosterFuel(P.Fuel+Data[Owner].PosterEdge(Data[Defender])+(P.SigMove==SigMoves::EMove::Dunk ? SigMoves::Edges().PosterFuel : 0.f),D.Fuel))) return false;
    // A swept hand hit after the catch already proves contact. The authored
    // pairing origin is only needed when inferring contact from the marker.
    if (!PairedOop && !(OopSlam && HandContact))
    {
        if (V2::Distance(P.P,D.P)>PosterReachM) return false;
        if (Track && !(OopSlam && Track->Impact<Track->Apex))
        {
            if (Elapsed+UE_KINDA_SMALL_NUMBER<Track->Impact ||
                V2::Distance(D.P,V2(Track->World(DunkStart,DunkDir,D.ForwardRig,Track->Impact,true)))>PosterReachM)
                return false;
        }
        else if (V2::Distance(D.P,Rim(Team))>PosterReachM || V2::Distance(P.P,Rim(Team))>PosterReachM)
            return false;
    }
    PosterLocked = Made = true;
    if (AlleyProbe!=EAlleyProbe::Off) return true;
    PosterDunker = Owner;
    PosterDefender = Defender;
    PosterAge = 1.2f;
    PosterElapsed=0;
    PosterStart=FMath::Min(Elapsed,Duration-.001f);
    PosterDirection=(Goal-Origin).GetSafeNormal();
    const V2 Approach=PosterDirection*(Team?-1.:1.);
    PosterVariant=Track ? -1 : PowerDunks::Pick(FMath::RadiansToDegrees(FMath::Atan2(Approach.Y,Approach.X)),
        0,Distance,FinishHistory,DunkRolls,true,Grace>0 || Victims);
    if (PosterVariant>=0) FinishHistory.Record(PosterPair::Clip(PosterVariant,true,false),true);
    PosterSlamAt=0;
    PosterMonster = Distance>=5 || P.Hot;
    Action.Poster(Owner, Defender, Live);
    ++Posters;
    HoldFrame = 2.f/60; // The contact frame plus two frozen frames.
    Freeze = .30f;
    Flash = Shake = 0;
    const int ControlAtContact = Selected;
    Knock(1<<Defender,Track ? float(Track->End-Elapsed) : 1.4f);
    if (!D.Down)
    {
        // Recovery protection allows displacement but never a second fall or stun.
        V2 Away = (D.P-P.P).GetSafeNormal();
        if (Away.IsNearlyZero()) Away=V2(Team?-1:1,0);
        MoveBy(Defender,Away*.55,.55);
    }
    COURT_REPORT(TEXT("POSTERIZER id=%d live=%.3f dunker=%d defender=%d attack=%.2f defense=%.2f distance=%.2f monster=%d falls=%d humanDefender=%d humanDunker=%d"),
        Id,Live,Owner,Defender,P.Fuel,D.Fuel,Distance,int(PosterMonster),Falls,int(LocalTeams?!Cpu[Defender]:Defender==ControlAtContact),int(LocalTeams?!Cpu[Owner]:Owner==ControlAtContact));
    return true;
}
void FMatch::Launch(int I, int Planned, bool CuttingForLob)
{
    if (CuttingForLob ? !InsideDunkArc(A[I].P) : !InsideSeatPlant(I,A[I].P)) return;
    if (!SwingUltimate() && !MayDunk(I))
    {
        if (Phase==EPlay::Carry && Owner==I)
        {
            A[I].Finish=EFinish::Lay;
            StartLay(I,"Layup_L",false);
        }
        return;
    }
    // A long paid gather must supply its approved track. Never fall
    // through to the linear dunk when the exception pool is empty.
    if (DunkLimits.Enabled && Planned<0 && A[I].Finish==EFinish::Power &&
        V2::Distance(A[I].P,Rim(Team))>SeatRadius(I)) return;
    Alley={};
    PosterLocked=false;
    ClearGlass();
    Fading = Scoop = false;
    OopFinish = Phase == EPlay::Carry && Oop && Passer >= 0 && A[I].Caught == 0;
    if(OopFinish) ++Audit.Automatic;
    Economy.Blocker=Economy.Challenger=-1;
    A[I].Exposed = 0;
    Attempt = 0;
    Phase = EPlay::Dunk;
    Elapsed = 0;
    Duration = T.DunkTime;
    ReboundSpot = Rim(Team);
    Made = true;
    Points = Value(0, true);
    Origin = A[I].P;
    Goal = Rim(Team);
    Distance = Dist(Origin, Goal);
    DunkIndex=-1;
    DunkActor=I;
    DunkEntrySpeed=0;
    if (!OopFinish && (A[I].Finish==EFinish::Power || A[I].Finish==EFinish::Auto))
    {
        DunkDir=(Goal-Origin).GetSafeNormal();
        const V2 Axis=DunkDir*(Team?-1.:1.);
        // A paid Signature dunk plays its own track when the takeoff distance fits.
        const int SigTrack=Planned<0 && A[I].SigMove==SigMoves::EMove::Dunk ?
            PowerDunks::TrackFor(SigMoves::ClipFor(A[I].SigId,NAME_None),Distance) : -1;
        DunkIndex=LastDunk[I]=Planned>=0 ? Planned : SigTrack>=0 ? SigTrack : PowerDunks::Pick(FMath::RadiansToDegrees(FMath::Atan2(Axis.Y,Axis.X)),
            A[I].Velocity.Size(),Distance,FinishHistory,DunkRolls);
        if (const auto* Track=DunkTrack())
        {
            Duration=Track->Contact;
            DunkStart=Goal-DunkDir*Track->RimM;
            if (AlleyProbe==EAlleyProbe::Off) COURT_REPORT(TEXT("DUNK actor=%d clip=%s start=%.3f impact=%.3f rim=%.3f"),I,Track->Clip,Distance,Track->Impact,Track->Contact);
        }
    }
    const FName TakeName=DunkIndex>=0 ? PowerDunks::ClipName(DunkIndex) :
        OopFinish ? FName("Alley_Oop_Finish") : A[I].SigMove==SigMoves::EMove::Dunk ?
        FName("Dunk_Long") : FName("Dunk_Tomahawk");
    FinishHistory.Record(TakeName);
    DunkRunRate=1;
    if (!OopFinish && !DunkTrack() && Distance>UE_KINDA_SMALL_NUMBER &&
        (A[I].Velocity|(Goal-Origin))>0)
        DunkRunRate=FMath::Max(1.f,float(A[I].Velocity.Size())*Duration/Distance);
    if (!CuttingForLob && !Ultimate && SeatRules[I].PlantExtraM>0 && Distance>DunkPlantM+VerticalPlant(I))
        ++SeatEvents[I].ExtendedPlants;
    Event(TEXT("TAKEOFF"), I);
}
void FMatch::Shoot()
{
    auto &P = A[Owner];
    ClearGlass();
    Fading = P.Finish == EFinish::Fade;
    Scoop = P.Lay > 0;
    Origin = P.P;
    Goal = Rim(Team);
    Distance = Dist(Goal, Origin);
    const auto* StepShot=!Scoop && P.Finish==EFinish::StepBack ?
        T.StepBacks.Find(P.MoveClip) : nullptr;
    Economy.Blocker=-1;
    Economy.Challenger=Scoop && P.GatherDefender>=0 ? P.GatherDefender : BestContest(Owner,Origin,!Scoop && !Fading);
    Contested=Economy.Challenger>=0;
    const auto Kind=Scoop ? EFinish::Lay : Fading ? EFinish::Fade : StepShot ? EFinish::StepBack : EFinish::Jumper;
    // One openness read for the roll, the meter windows and OnRelease, taken before any state clears.
    auto Open=ShotOpenness::Read(*this,Owner,Origin,Kind);
    const float HoldAtRelease=StepShot && P.StepButtonS ? P.StepButtonS :
        (Kind==EFinish::Jumper || P.PostTurnS>0 || P.DirectionLocked || P.ScoreStyle==EScoreStyle::OneLegFade) &&
        P.JumperButtonS ? P.JumperButtonS : P.Hold;
    auto GradeAtRelease=Grade(Owner,Origin,Kind,HoldAtRelease,P.PressD,Contested,&Open);
    Open.Release=ShotOpenness::Windows(*this,Owner,Open,Distance,Origin.Y);
    Open.OffsetS=Scoop ? (P.LayButton<0 ? 0.f : P.LayButton-Open.Release.TargetS) : HoldAtRelease-Open.Release.TargetS;
    // Timed layups use the release windows and timing values for this shooter.
    const bool TimedLay=P.ShotCue()==EShotCue::Layup && P.LayButton>=0;
    const float LayTimingPct=TimedLay ? ShotOpenness::TimingPct(Open.Release,Open.OffsetS) : 0.f;
    if (TimedLay)
        GradeAtRelease.Band=LayTimingPct>0 ? FShotGrade::EBand::Perfect : LayTimingPct==0 ? FShotGrade::EBand::Good :
            Open.OffsetS<0 ? FShotGrade::EBand::Early : FShotGrade::EBand::Late;
    // A controller can release on the last displayed green tick. The
    // gather may advance or coverage may change before the ball leaves.
    if (HumanGreens(Owner) && P.GreenRelease && GradeAtRelease.Band!=FShotGrade::EBand::Untimed)
        GradeAtRelease.Band=FShotGrade::EBand::Perfect;
    const bool CatchTail=P.CatchJumper && Kind==EFinish::Jumper;
    const auto& Jump=JumpShots::Track(*this,Owner,Kind);
    ShotSocketOffset=ReleaseOffset(Owner,Kind);
    // Cancel clears style and pivot. Retain the release sample for the
    // whole recovery, including an immediate block or a shortened post.
    const auto Lift=JumpShots::MovingFade(P) ? JumpShots::FadeLift(*this,Owner) : JumpShots::FLift{-1,0};
    // A running hook uses the scoop arc. Start the block read at the
    // released ball, not the outside palm from the last gather sample.
    if (!Scoop || (P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook))
    {
        Ball=Origin+V2(ShotSocketOffset.X,ShotSocketOffset.Y);
        Z=T.Hand+ShotSocketOffset.Z;
    }
    if (StepShot)
    {
        COURT_REPORT(TEXT("STEPBACK actor=%d clip=%s live=%.3f press=%.3f release=%.3f contested=%d points=%d"),
            Owner,*P.MoveClip.ToString(),Live,P.PressD,Distance,int(Contested),GradeAtRelease.Points);
    }
    if(Data[Owner].SkillKit()=="Skill_Lantern_Drop" || Data[Owner].SkillKit()=="Skill_Fault_Line") P.Buff=0;
    Points=GradeAtRelease.Points;
    Bank=GradeAtRelease.Bank;
    ShotRating=GradeAtRelease.Rating;
    DeepPenalty=GradeAtRelease.Deep;
    Perfect=GradeAtRelease.Band==FShotGrade::EBand::Perfect;
    if (Perfect && ShotOpenness::OnGreen.IsBound()) ShotOpenness::OnGreen.Broadcast(*this,Owner);
    // Grade owns the same pre-timing layup odds used in the AI release projection.
    ChancePct=GradeAtRelease.Pct;
    if (P.ShotCue()==EShotCue::Layup)
        ChancePct=TimedLay ? FMath::Clamp(ChancePct+LayTimingPct,T.MinMake,100.f) : FMath::Max(T.MinMake,ChancePct-LayTiming.Average);
    if (P.SigMove==SigMoves::EMove::Shot && ChancePct>0)
        ChancePct=FMath::Min(ShotOpenness::MakeLimit(*this,Points,Open),ChancePct+SigMoves::Edges().ShotPct);
    // Release only, so Easy opponents still choose and time the same shots.
    if ((Fading || Open.Team>0) && ShotOpenness::Assist(*this,Owner)==ShotOpenness::EAssist::Opponent)
        ChancePct=FMath::Max(T.MinMake,ChancePct-4.5f*(Fading ? 1.f : FMath::Min(1.f,Open.Team*2)));
    // A guaranteed green applies to the live release, never the AI's assumed
    // perfect hold when comparing attempts. Keep the draw and physical blocks.
    if (Perfect && (HumanGreens(Owner) ||
        (SeatRules[Owner].GuaranteeOpenGreen && !Ultimate && Open.WideOpen)))
        ChancePct=100.f;
    COURT_REPORT(TEXT("SHOT GRADE actor=%d kind=%d band=%s c=%.2f top=%.2f defender=%d gap=%.2f open=%d earned=%s target=%.3f green=%.3f good=%.3f offset=%.3f pct=%.1f"),
        Owner,int(Kind),GradeAtRelease.TimingLabel(),Open.Team,Open.Top,Open.Defender,Open.GapM,int(Open.Band),Open.EarnedSource,
        Open.Release.TargetS,Open.Release.GreenS,Open.Release.GoodS,Open.OffsetS,ChancePct);
    if (ShotOpenness::OnRelease.IsBound())
        ShotOpenness::OnRelease.Broadcast(*this,Owner,GradeAtRelease,Open);
    if(Perfect) Award(Owner,Timing,T.PerfectAward);
    Made = (Basics ? Draw : Rand.FRand() * 100) < ChancePct;
    ReboundSpot = Goal + (Basics ? V2(Team ? Carom : -Carom, 0)
                                 : V2(Team ? 1 : -1, Rand.FRandRange(-1.f, 1.f)).GetSafeNormal() *
                                       Rand.FRandRange(.7f, T.BounceRange));
    const float GatherS=P.Hold+(P.LayElapsed>0 ? P.LayElapsed : P.Lay);
    // Both moves use the same upward gather. Capture the actual lift
    // before Cancel clears the clip so a putback lands from release too.
    const bool RunningHook=P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook;
    const float HookLift=RunningHook ? Height(Owner) : 0.f;
    const bool LayFlight=!RunningHook && (P.Finish==EFinish::Lay || P.Finish==EFinish::Putback);
    const float ReleaseLift=Scoop && LayFlight && !P.Air ? Height(Owner) : 0.f;
    const FName Released=Scoop || StepShot ? P.MoveClip : NAME_None;
    const auto Route=Scoop ? P.MidDrive : EMidDrive::None;
    // A paid approach may have accelerated since the button press. Keep
    // its actual release tangent, capped against authored root peaks.
    const double CarryCap=FMath::Max(P.RunIn.Size(),Speed(Owner,P.LeadTurbo));
    // Even a gather from rest can leave the ground with forward speed.
    // Read the last actual stride, including the fractional release tick.
    const V2 Forward=P.RunIn.IsNearlyZero() ? P.Lean : P.RunIn;
    const V2 Entry=(P.Velocity|Forward)>0 ?
        P.Velocity.GetClampedToMaxSize(CarryCap) : V2::ZeroVector;
    const bool Spin=P.ScoreStyle==EScoreStyle::SpinLayup && P.Finish==EFinish::Lay &&
        HumanControlled(Owner) && !Ultimate && !Entry.IsNearlyZero();
    const bool PostFlight=P.PostTurnS>0 && P.Committed && Fading;
    const bool FollowFade=(P.FadePickup.GripZ>0 || PostFlight) && Lift.Height>0;
    const V2 Takeoff=P.Velocity;
    P.Cancel();
    if (FollowFade)
    {
        P.Velocity=Takeoff;
        P.FadePickup.Follow=true;
    }
    P.PostReleaseLift=RunningHook ? HookLift : Lift.Height;
    P.PostReleaseSpeed=Lift.Speed;
    P.CatchJumper=CatchTail; // Keep the release tail on the same track.
    P.MidDrive=Route;
    P.MoveClip=Released;
    P.Pose = Scoop ? (P.Finish == EFinish::Putback ? "Putback" : P.Left ? "Layup_L" : "Layup_R")
                   : Fading ? "Fadeaway" : "Jumper";
    const auto& Profile=MoveTiming(Released);
    P.PoseTime = StepShot ? StepShot->DurationS-StepShot->ShotReleaseS : !Scoop ? Jump.Ready-Jump.Release : Profile.ReleaseS>0 ? Profile.ClipDurationS-Profile.ReleaseS : T.Jump;
    if (ReleaseLift>0)
    {
        P.LayReleaseLift=ReleaseLift;
        P.LayFollowSpan=P.PoseTime;
        // Retain only the earned tangent, never the charge or shot authority.
        P.SpinFollow=Spin;
        if (Spin) P.Velocity=Entry;
    }
    TickCue = Scoop ? 0.f : T.Flash;
    Elapsed = 0;
    Duration = ShotFlightS(Scoop);
    P.Lock = StepShot ? StepShot->ContactS-StepShot->ShotReleaseS : Scoop ? .18f : Jump.Land-Jump.Release;
    // The shooter cannot launch at a rebound before landing. Allow a
    // short loaded step on the ground even for an immediate second jump.
    if (ReleaseLift>0)
        P.Lock=FMath::Max(P.Lock,FHooper::LayLandingS(P.LayFollowSpan)+.30f*T.PlantTime);
    Phase = EPlay::Shot;
    if (ReleaseLift>0 && P.Finish==EFinish::Lay) FinishRun(Owner,Entry);
    CallShotBlock(GatherS);
    Event(Scoop ? TEXT("SCOOP") : Fading ? TEXT("FADEAWAY") : GradeAtRelease.TimingLabel(), Owner);
}

// A committed dunk cannot be stopped. The defender rises on the gather,
// giving ground toward the rim without turning away from the finisher.
static void RiseAgainstDunk(FMatch& M,int J,float Dt)
{
    auto& Q=M.A[J];
    const V2 Rim=M.Rim(M.Team);
    const V2 Approach=(Rim-M.A[M.Owner].P).GetSafeNormal();
    Q.Face=(M.A[M.Owner].P-Q.P).GetSafeNormal();
    const V2 Target=Rim-Approach*.33;
    const float Span=M.Duration-M.Elapsed;
    const V2 Drift=(Target-Q.P).GetClampedToMaxSize(1.55);
    M.BeginJump(J,V2::ZeroVector,Dt,false);
    M.UltimateReached|=1<<J;
    Q.RearClaw=false;
    Q.Stride=Drift/FMath::Max(.20f,Span);
    Q.Velocity=Q.Stride;
}

// Diagnostic only. Two consecutive measured post-step samples on an ordinary carry.
// Until a spin, this state has no callers outside this observation function.
bool FMatch::ApproachBall(float dt,V2 before,float beforeZ,bool was)
{
    auto& s=Stroke;
    if (Phase!=EPlay::Carry || !IsPlayer(Owner) || Split.I>=0) { s={}; return false; }
    auto& p=A[Owner];
    if (p.RetreatHeld || p.RetreatWaitS>=0 || p.ScoreStyle==EScoreStyle::BetweenRetreat ||
        p.CrossShot.Side || p.Throw.Left>0) { s={}; return false; }
    const auto& beat=DribbleBeat;
    const bool spin=p.Lay>0 && p.ScoreStyle==EScoreStyle::SpinLayup;
    if (!spin)
    {
        if (!Dribbling || !was || GatheringLoose || !HumanControlled(Owner) ||
            HandleBeat.Valid() || HandleBeat.Linked || CarryTurn.Active() ||
            p.CrossAge || p.Extra || p.Air || p.Down || p.Stun || p.DeadDribble ||
            beat.From!=beat.To || beat.Hz<=0 || dt<=0) { s={}; return false; }
        const bool ok=s.Previous==Owner && s.Last==before && s.LastZ==beforeZ && s.Side==beat.From;
        s={};
        s.Valid=ok; s.Previous=Owner; s.Last=Ball; s.LastZ=Z; s.Step=dt;
        s.Incoming=(Ball-before)/dt; s.Secant=(Z-beforeZ)/dt;
        s.Phase=beat.Phase; s.Hz=beat.Hz; s.Side=beat.From;
        return false;
    }
    if (GatheringLoose || dt<=0) { s={}; return false; }
    // A held entry already has a palm. Keep the existing lay socket
    // and gather limits, with no second grip or hidden pocket trajectory.
    if (s.Requested && s.Phase>=.36) { s={}; return false; }
    constexpr double gravity=9.81, radius=.01*CarryBounce::RadiusCm;
    const double H=CourtHeight::Metres(Data[Owner].CourtInches());
    if (!s.Requested)
    {
        if (!s.Valid || s.Previous!=Owner || s.Last!=before || s.LastZ!=beforeZ ||
            s.Phase>.64 || p.LayElapsed>dt+.00001) { s={}; return false; }
        s.Requested=true; s.I=Owner; s.Left=s.Side; s.Origin=before; s.Z0=beforeZ; s.V=s.Incoming;
        if (s.Phase>=.36)
        {
            // Existing attached palm interval, no new airborne acquisition.
            s.Caught=true; s.Grip=before; s.GripZ=beforeZ; s.GripVz=s.Secant;
            return false;
        }
        else
        {
            const double since=s.Phase/s.Hz;
            if (since<.00001) { s={}; return false; }
            // A difference spanning floor contact is not an upstroke tangent.
            s.V0=since<s.Step ? (beforeZ-radius)/since-.5*gravity*since : s.Secant-.5*gravity*s.Step;
        }
    }
    s.T+=dt;
    const V2 side=V2(-p.Face.Y,p.Face.X)*(s.Left?-1.:1.);
    if (!s.Caught)
    {
        auto h=[&](double t){return s.Z0+t*(s.V0-.5*gravity*t);};
        auto gap=[&](double t){return SpinPickup::PalmGap(s,t);};
        double a=s.T-dt,b=s.T;
        const bool meet=gap(a)>=0 && gap(b)<=0;
        if (meet) for(int j=0;j<25;++j){double mid=(a+b)/2;if(gap(mid)>0)a=mid;else b=mid;}
        const double hand=.23*PI*s.Hz*FMath::Sin(2*PI*(s.Phase+s.Hz*b-.045))
            +SpinPickup::Receive(s,b).Speed;
        const V2 contact=s.Origin+s.V*b;
        const V2 rel=contact-(p.P+(p.Prev-p.P)*((s.T-b)/dt));
        const double y=rel|side,ahead=rel|p.Face;
        const double x=ahead-H*(.10+.05*FMath::SmoothStep(.24*H,.40*H,ahead));
        const double dy=y-.102*H-.045-.045*H*FMath::SmoothStep(.245*H,.36*H,y);
        const double dz=h(b)+radius-.675*H;
        const double reach=FMath::Sqrt(x*x+dy*dy+dz*dz);
        const double vz=s.V0-gravity*b;
        const bool supported=!p.Air && !p.Landing && !p.Down && !p.Stun && !p.Sealed &&
            !p.Brace && Height(Owner)<=UE_KINDA_SMALL_NUMBER;
        if (meet && supported && vz>hand && vz-hand<5 && y>radius && x>-.10 &&
            reach<.94*.332*H && reach>.14*H)
        {
            s.ContactFraction=FMath::Clamp(1.-(s.T-b)/dt,0.,1.);
            s.Caught=true; s.Grip=contact; s.GripZ=h(b); s.GripVz=vz; s.Age=s.T-b-dt;
        }
        else
        {
            Ball=s.Origin+s.V*s.T; Z=h(s.T);
            if (!supported || s.V0-gravity*s.T<=0)
            {
                const FVector exit(s.V,s.V0-gravity*s.T);
                p.Cancel();
                // Same continuous race as a missed split. Only this path
                // uses FailedPickup. Split losses are charged via LooseMove.
                BeginLoose(Owner,false);
                Spill.FailedPickup=true;
                LooseRace::ContinueFlight(*this,exit);
                if (Time<=0) Horn();
            }
            return true;
        }
    }
    if (s.Phase<.36)
    {
        // No extrapolation from the incoming tangent once the grip is live.
        s.Last=before; s.LastZ=beforeZ; s.Step=dt;
    }
    s.Age+=dt;
    const double span=.16;
    const double u=FMath::Min(1.,s.Age/span), w=u*u*(3-2*u), tail=span*u*(1-u)*(1-u);
    const double join=FMath::SmoothStep(span,span+.22,s.Age);
    const V2 pocket=p.P+p.Face*(.16*H)+side*(.15*H);
    const V2 goal=pocket+(Ball-pocket)*join;
    const double high=.53*H+(Z-.53*H)*join;
    const V2 travel=p.Velocity*s.Age;
    Ball=s.Grip+travel+(goal-s.Grip-travel)*w+(s.V-p.Velocity)*tail;
    Z=s.GripZ+(high-s.GripZ)*w+s.GripVz*tail;
    if (join>=1) s={};
    return true;
}


void FMatch::Travel(float Dt, const FCommands* Direct)
{
    if (Phase!=EPlay::Carry || Split.I>=0 || (Stroke.I>=0 && Stroke.I!=Owner)) Stroke={};
    if(Phase!=EPlay::Carry || PalmOwner!=Owner) PalmOwner=-1;
    if(Phase!=EPlay::Carry || FreeBeat.I!=Owner) FreeBeat={};
    if (Split.I>=0 && (Owner!=Split.I || Phase!=EPlay::Carry)) Split={};
    AdvanceJumpPass(Dt);
    if (Dt<=0) return;
    if (Phase==EPlay::Inbound && Resetting)
    {
        InboundMotion(Dt,Direct);
        return;
    }
    if (RunningToDunk())
    {
        // Keep the original press point until the last bounce. Advance the
        // carrier and the ball together, never teleport to the gather.
        auto& P=A[Owner];
        // Spread the approach across whole steps so the final fractional
        // step cannot erase speed just before the plant.
        const auto& Kind=Data[Owner].UltimatePrimary;
        const bool Align=ProtectedTell() || (Kind!="PivotSpinDunk" && Kind!="UpAndUnder");
        if (Align && !DunkRunAge)
            DunkRunDuration=FMath::CeilToInt(DunkRunDuration/Dt)*Dt;
        if (DunkRunCarry && !DunkRunAge)
            DribbleBeat.Hz=DribbleBeat.RateToGather(DunkRunDuration);
        DunkRunAge=FMath::Min(DunkRunDuration,DunkRunAge+Dt);
        if (Align && DunkRunDuration-DunkRunAge<UE_KINDA_SMALL_NUMBER)
            DunkRunAge=DunkRunDuration;
        const float U=DunkRunAge/DunkRunDuration;
        P.Face=(Goal-Origin).GetSafeNormal();
        const double Gather=DunkGatherM+UltimatePlantExtra(Owner);
        V2 Target=FMath::Lerp(Origin,Goal-P.Face*Gather,double(U));
        if (DunkRunPickup)
        {
            const double Radius=V2::Distance(Target,Goal);
            P.Face=(Goal-Origin-DunkRunBend*(U*(2.-U))).GetSafeNormal();
            Target=Goal-P.Face*Radius;
        }
        else if (DunkRunRamp>0 && U<1)
        {
            // Integrate a constant change in speed, then cruise. Recompute
            // from the rounded travel time so the last step stays full.
            const double Travel=V2::Distance(Origin,Goal)-Gather;
            const double Cruise=(Travel-.5*DunkRunAlong*DunkRunRamp)/(DunkRunDuration-.5*DunkRunRamp);
            const double RampTime=FMath::Min(DunkRunAge,DunkRunRamp);
            const double Weight=RampTime*(1.-.5*RampTime/DunkRunRamp);
            const double Along=Cruise*(DunkRunAge-Weight)+DunkRunAlong*Weight;
            const double Turn=FMath::Max(0.,1.-DunkRunAge/FMath::Min(.6f,DunkRunDuration));
            Target=Origin+P.Face*Along+DunkRunBend*(DunkRunAge*Turn*Turn);
        }
        const V2 Delta=Target-P.P;
        P.Velocity=Delta/Dt;
        MoveBy(Owner,Delta,Delta.Size());
        if (DunkRunPickup)
        {
            const float Phase=DribbleBeat.Phase+Dt*DribbleBeat.Hz;
            DribbleBeat.Phase=FMath::Frac(Phase);
        }
        else if (DunkRunCarry)
        {
            DribbleBeat.AdvanceAtRate(Dt,DribbleBeat.Hz,DribbleBeat.To,P.Left);
            if (CarryTurn.Active() && CarryTurn.Received(DribbleBeat.Phase)) CarryTurn={};
        }
        else
        {
            const int Beats=FMath::Max(1,FMath::RoundToInt(DunkRunDuration*3));
            DribbleBeat.Hz=Beats/DunkRunDuration;
            DribbleBeat.Phase=FMath::Frac(.5f+U*Beats);
        }
        const double Hand=116-23*DribbleBeat.Push();
        const FVector Local=DribbleBeat.Center({36,36,Hand},{-36,36,Hand});
        Ball=Bound(P.P+(P.Face*Local.Y+V2(-P.Face.Y,P.Face.X)*Local.X)*.01);
        Z=Local.Z*.01;
        if (!RunningToDunk())
        {
            Origin=P.P;
            // The final dribble has already supplied the Swing's gather.
            // Carry its velocity into the power take instead of braking twice.
            if (Kind=="BreakawaySwing")
            {
                ReleaseUltimate();
                return;
            }
            if (Kind=="UpAndUnder") LightsOut::Launch(*this);
            if (Kind=="PivotSpinDunk" || Kind=="UpAndUnder" || !P.FinishClip.IsNone())
                P.Velocity={};
            else SetRunningTell();
        }
        return;
    }
    // A defender or a moving receiver can change the plant after the
    // button press. Check both ends of the step that crosses takeoff.
    const bool GroundedDunk=Phase==EPlay::Dunk && Elapsed<=DunkFlight::Path(*this).Takeoff;
    auto RejectPlant=[&]()
    {
        if (!GroundedDunk || (InsideDunkArc(A[Owner].P) &&
            (Elapsed<DunkFlight::Path(*this).Takeoff ||
             (Ultimate && Caller==Owner ? InsideUltimatePlant(Owner,A[Owner].P) : InsideDunkPlant(A[Owner].P))))) return false;
        if (AlleyProbe!=EAlleyProbe::Off) AlleyProbe=EAlleyProbe::Ripped;
        else
        {
            Ultimate=Made=false;
            Loose(Owner,false);
        }
        return true;
    };
    if (RejectPlant()) return;
    Elapsed = Phase==EPlay::Dunk && Alley.Valid() ? Alley.Advance(Elapsed,Dt) : Elapsed+Dt;
    float U = FMath::Min(1.f, Elapsed / Duration);
    if (Phase == EPlay::Tell)
    {
        const auto& K=Data[Owner].UltimatePrimary;
        auto& Carrier=A[Owner];
        const bool Pass=K=="BlindGlassLob" || K=="SplitLaser";
        const bool Drive=!Pass && UltimateDunks(K);
        const bool AutoDrive=Drive && !ProtectedTell() && K!="UpAndUnder";
        const bool CarryDunk=K=="ProtectedDunk";
        if ((HumanControlled(Owner) || AutoDrive || CarryDunk) && Carrier.FinishClip.IsNone() && K!="PivotSpinDunk" &&
            K!="DoubleSpinFade" && (CarryDunk || !Carrier.Velocity.IsNearlyZero()))
        {
            // Integrate the last stride through the plant. A CPU run-up
            // enters at sprint speed and loads more firmly than a stick pickup.
            const float Plant=AutoDrive ? Duration : FMath::Min(Duration,Drive ? .38f : Pass ? .28f : .18f);
            const double Left=FMath::Max(0.f,Plant-Elapsed);
            const double Ratio=Left/(Left+Dt);
            // The windmill already includes a planted stride. On a direct
            // press, blend to its entry speed instead of stopping at the
            // end of the short gather and accelerating again at launch.
            const bool Swing=K=="BreakawaySwing";
            const V2 RimAxis=(Goal-Carrier.P).GetSafeNormal();
            const double Closing=FMath::Max(0.,Carrier.Velocity|RimAxis);
            const double Pace=FMath::Min(Closing,V2::Distance(Carrier.P,Goal)/T.DunkTime);
            // Absorb the sprint early in the load, leaving space for the
            // defender. Match the flight's opening tangent as the feet plant.
            const double Launch=V2::Distance(Carrier.P,Goal)*DunkFlight::ProtectedSlope/
                FMath::Max(.01f,Data[Owner].UltimateFlightS);
            const V2 Next=CarryDunk ? FMath::Lerp(RimAxis*Launch,Carrier.Velocity,Ratio*Ratio*Ratio) :
                Swing ? FMath::Lerp(RimAxis*Pace,Carrier.Velocity,Ratio) :
                Carrier.Velocity*(AutoDrive ? Ratio*Ratio : Ratio);
            const V2 Step=AutoDrive && !Swing ? Carrier.Velocity*(Dt*(1.+Ratio+Ratio*Ratio)/3.) :
                (Carrier.Velocity+Next)*(.5*Dt);
            const V2 At=Carrier.P+Step;
            if ((Drive && InsideUltimatePlant(Owner,At) && V2::Distance(At,Goal)>=.55) ||
                (!Drive && InFrontcourt(At)))
            {
                Carrier.Velocity=Next;
                MoveBy(Owner,Step,Step.Size());
                Origin=Carrier.P;
            }
            else Carrier.Velocity={};
        }
        Z = 1.25f + U * .95f;
        Ball = Origin + A[Owner].Face * (Window(Owner) ? .8 : .4);
        // A Double Take with no Lights Out bridge (a person's press, LightsOut::Launch) holds a plain tell.
        if ((K=="UpAndUnder" && !A[Owner].FinishClip.IsNone()) || K=="DoubleSpinFade" || K=="PivotSpinDunk") AdvanceFinish(Dt);
        // A hand offset may extend past the line even when the gather is legal.
        // Keep the controlled ball in play before a counter can knock it loose.
        if (UltimateDunks(K)) Ball=Bound(Ball);
        // The receiver can keep cutting after the passer plants.
        bool Cutting=false;
        if ((K=="BlindGlassLob" || K=="SplitLaser") && IsPlayer(RelayReceiver) &&
            IsTeammate(Owner,RelayReceiver) && !InsideDunkPlant(A[RelayReceiver].P))
        {
            auto& Cutter=A[RelayReceiver];
            const V2 CutGap=UltimateCatchSpot(Cutter.P)-Cutter.P;
            const double Step=Speed(RelayReceiver,true)*Dt;
            const V2 Stride=CutGap.GetClampedToMaxSize(Step);
            MoveBy(RelayReceiver,Stride,Step);
            Cutter.Velocity=Stride/Dt;
            if (!CutGap.IsNearlyZero()) Cutter.Face=CutGap.GetSafeNormal();
            Cutting=!InsideDunkPlant(Cutter.P);
        }
        if (U >= 1 - UE_KINDA_SMALL_NUMBER && !(Cutting && Elapsed<Duration+UltimateCutWaitS))
        {
            ReleaseUltimate();
            // Pivot launches sample the first hand key inside ReleaseUltimate.
            if (Phase==EPlay::Dunk)
            {
                Ball=Bound(Ball);
                if (Ultimate && DunkFlight::Path(*this).Takeoff<=.10f)
                {
                    const int J=UltimateChallenger();
                    if (J>=0 && !A[J].Landing && V2::Distance(A[J].P,Rim(Team))<=PosterReachM+.85)
                        RiseAgainstDunk(*this,J,Dt);
                }
            }
        }
        return;
    }
    if (Phase == EPlay::Inbound)
    {
        // Opening pass has its own authored clock. Step back onto the
        // floor during flight and settle at the original tip-off spot.
        if (!Basics)
        {
            auto& Server=A[Owner];
            const V2 Path=Rim(1-Team)-Origin;
            Server.P=U>=1-UE_KINDA_SMALL_NUMBER ? Rim(1-Team) :
                Origin+Path*FMath::SmoothStep(0.f,1.f,U);
            Server.Velocity=Path*(6.*U*(1.-U)/Duration);
            if (U>=1-UE_KINDA_SMALL_NUMBER) Server.Velocity={};
        }
        Ball = FMath::Lerp(Origin, Goal, U);
        Z = T.InboundHeight + FMath::Sin(PI * U);
        if (U >= 1 - UE_KINDA_SMALL_NUMBER)
            Gain(PassReceiver);
    }
    else if (Phase == EPlay::Carry)
    {
        auto &P = A[Owner];
        if (P.CrossShot.Side)
        {
            const auto& X=P.CrossShot;
            const float U=X.Age/X.Span;
            Dribbling=true;
            DribbleBeat={FMath::Frac(.5f+U),X.Side>0,X.Side<0,1.f/X.Span};
            if (U>=.5f) P.Left=X.Side<0;
            const V2 Across(-P.Face.Y,P.Face.X);
            Ball=Bound(P.P+P.Face*.38+Across*(X.Side*.42*(2*U-1)));
            Z=.12f+FMath::Square(2*U-1);
            return;
        }
        const V2 CatchPoint=Ball;
        const float CatchZ=Z;
        const bool separate=Split.I==Owner && Split.Stage>0 && Split.Stage<6;
        const auto physicalBeat=DribbleBeat;
        const bool physicalLeft=P.Left;
        if(separate)
        {
            DribbleBeat=Split.Motor;
            Dribbling=Split.MotorDribbling;
            P.Left=Split.MotorLeft;
        }
        if (ReactionBall(Owner,Dt,Direct))
        {
            Stroke={};
            // A cutoff can take the body during flight. It cannot catch the
            // ball. Preserve the reaction motor until real contact or loss.
            HandleBeat={};
            Dribbling=false;
            if (separate && Split.Stage==5)
            {
                // A brace may already own the next held pose. Follow its
                // moving pocket from the actual catch and incoming tangent.
                Split.Vz+=Dt;
                const double u=FMath::Min(1.,double(Split.Vz)/Split.Rise);
                if (u<1)
                {
                    Split.Motor=DribbleBeat;
                    Split.MotorLeft=P.Left;
                    Split.MotorDribbling=false;
                    const double blend=u*u*(3-2*u), a=Split.Rise*u*(1-u)*(1-u);
                    Ball=Split.Contact+(Ball-Split.Contact)*blend+Split.Exit*a;
                    Z=Split.ContactZ+(Z-Split.ContactZ)*blend+Split.IncomingZ*a;
                    DribbleBeat=physicalBeat;
                    P.Left=physicalLeft;
                    return;
                }
            }
            if (separate && (Split.Stage==1 || Split.Stage==3 || Split.Stage==4))
            {
                const auto motor=DribbleBeat;
                const bool left=P.Left;
                Split.Motor=motor;
                Split.MotorDribbling=Dribbling;
                Split.MotorLeft=P.Left;
                const auto reaction=Ball;
                const auto reactionZ=Z;
                Ball=CatchPoint; Z=CatchZ;
                DribbleBeat=physicalBeat;
                P.Left=physicalLeft;
                if (StrokeStep(Dt)) return;
                Ball=reaction; Z=reactionZ;
                DribbleBeat=motor;
                P.Left=left;
            }
            Split={};
            return;
        }
        const V2 Lateral(-P.Face.Y,P.Face.X);
        const bool Resume=ShieldBounce.Carrier==Owner && P.Free() && !P.DeadDribble &&
            !P.Committed && !P.Post.Active && !P.PoseTime && P.Link.Clip.IsNone() && !ThreatState.Holding();
        ShieldBounce.Carrier=-1;
        const bool WasDribbling=Dribbling || HandleBeat.Valid() || HandleBeat.Linked || Resume;
        Dribbling=P.Free() && !P.Post.Active && !P.DeadDribble && !ThreatState.Holding()
            && !P.Committed && !P.PoseTime && P.Link.Clip.IsNone();
        // The reference sprint is 7 m/s, but slower athletes reach
        // full turbo below that. Map their own top gear onto the band
        // without speeding up a standing or partial-stick dribble.
        const float Pace=float(P.Velocity.Size());
        const float Turbo=P.Sprinting ? FMath::SmoothStep(.65f,.95f,Pace/float(Speed(Owner,true))) : 0.f;
        const float BeatSpeed=FMath::Lerp(Pace,7.f,Turbo);
        // Only the presentation clock follows the beat. CrossAge, links,
        // displacement, contact, chain windows and possession stay on sim time.
        const bool Link=!P.Link.Clip.IsNone();
        const bool Move=P.CrossAge && !Link && HandleRhythm::Find(P.MoveClip)!=INDEX_NONE;
        // Give a single its mid-apex sample. A won read can extend the
        // motor, but must never play an unrequested return or extra bounce.
        const bool Recover=HandleBeat.Study!=10 && !P.CrossAge && (Dribbling || P.Extra>0) && HandleBeat.Valid() &&
            (HandleBeat.DoubleCross() ? HandleBeat.At+UE_KINDA_SMALL_NUMBER <
                (P.StickCross==1 ? .5f : HandleRhythm::Takes[HandleBeat.Row].Last()) :
                P.Extra>0 || HandleBeat.At<HandleRhythm::Takes[HandleBeat.Row].Last());
        if (Move || Recover || Link)
        {
            if (!WasDribbling) DribbleBeat={.5f,P.Left,P.Left};
            DribbleBeat.Hz=0;
            const float Rate=CarryBounce::Rate(BeatSpeed);
            if (Link)
            {
                HandleBeat={};
                HandleBeat.Linked=true;
                HandleBeat.Hz=Rate;
            }
            else
            {
                const bool Entry=WasDribbling ? DribbleBeat.LeftWeight()>.5f :
                    P.Left!=MoveTiming(P.MoveClip).bSwitchesHand;
                // A return keeps the original stick take and simulation
                // clock. Neither a late input nor a speed change restarts it.
                const FName Visual=Move && HandleBeat.Study ? CarryStudy::Clip(HandleBeat.Study,P.Left) :
                    Move ? P.MoveClip : HandleBeat.Clip;
                const bool Stick=Visual=="OB_DoubleCross_L" || Visual=="OB_DoubleCross_R";
                const float Age=Move ? P.CrossAge : HandleBeat.LastAge;
                // Sample the final key once. A won stride can outlast the
                // clip. Tick continues the live stroke during that extra time.
                const bool SampleTake=Move || HandleBeat.Playing();
                HandleBeat.Tick(Visual,Age,DribbleBeat.Phase,Stick ? DoubleCrossTiming::Hz() : Rate,Dt,
                    Stick ? Visual=="OB_DoubleCross_L" : Entry,P.Left,T.HandleMoveTimeScale);
                if (Stick && Move)
                    HandleBeat.At=HandleRhythm::Takes[HandleBeat.Row].First()+Age*HandleBeat.Hz;
                else if (SampleTake && (T.Spin.Clockwise.Contains(Visual) || T.Spin.Counter.Contains(Visual)))
                {
                    // Unwind over the actual spin. A very late dribble used to
                    // complete the turn up to 16 ticks before steering returned.
                    const auto& Take=HandleRhythm::Takes[HandleBeat.Row];
                    const float Fraction=Move ? FMath::Clamp(Age/MoveTiming(Visual).BreakResolveS,0.f,1.f) : 1.f;
                    HandleBeat.StartBeat=Take.First();
                    HandleBeat.Lead=-Take.First();
                    HandleBeat.At=Take.EntryBeat(Take.Keys[Take.Count-1].Frame*Fraction);
                }
                else if (SampleTake && QuickDrive::Uses(Visual))
                {
                    const auto& Take=HandleRhythm::Takes[HandleBeat.Row];
                    HandleBeat.StartBeat=Take.First();
                    HandleBeat.Lead=-Take.First();
                    const float Fraction=Move ? Age/MoveTiming(Visual).DurationS : 1.f;
                    HandleBeat.At=Take.EntryBeat(Take.Keys[Take.Count-1].Frame*Fraction);
                }
                DribbleBeat.From=DribbleBeat.To=HandleBeat.Left();
                if (HumanControlled(Owner) && QuickDrive::Uses(Visual) &&
                    HandleBeat.EntryLeft==HandleBeat.ExitLeft && HandleBeat.At<1.f &&
                    (HandleBeat.At>=0 || HandleBeat.Phase()>=.5f))
                {
                    // Finish any incoming rise in its original palm. Send the
                    // setup bounce to the sell hand, then cross back at beat 1.
                    DribbleBeat.To=!HandleBeat.ExitLeft;
                    if (HandleBeat.At>=.5f) DribbleBeat.From=DribbleBeat.To;
                }
            }
            DribbleBeat.Phase=Link ? FMath::Frac(DribbleBeat.Phase+Dt*HandleBeat.Hz) : HandleBeat.Phase();
            // A ball already approaching the floor must rebound up to the
            // sending hand before it is pounded around the pivot at frame 10.
            if (Move && HandleBeat.At<0 && HandleBeat.Incoming<.20f &&
                (T.Spin.Clockwise.Contains(P.MoveClip) || T.Spin.Counter.Contains(P.MoveClip)))
            {
                const float ToFloor=1.f+HandleBeat.At/HandleBeat.Lead;
                DribbleBeat.Phase=FMath::Frac(1.f-HandleBeat.Incoming+ToFloor*(1.f+HandleBeat.Incoming));
            }
        }
        else HandleBeat={};
        if (Dribbling || Move || Recover || Link)
        {
            CatchDribbleAvailable=CatchPumpPlanted=false;
            if (!Move && !Recover && !Link)
            {
                const bool Controlled=HumanControlled(Owner);
                const float ReleasePhase=WasDribbling ? DribbleBeat.Phase : .5f;
                const auto& Defender=A[NearestOpponent(Owner)];
                const V2 Mark=Defender.P-P.P;
                const float Launch=FirstStepEnabled && P.Sprinting ? float(FirstStep::Shape(Live-P.LaunchAt)) : 0.f;
                const float Hz=CarryTurn.Active() ? 2.45f : CarryBounce::DriveRate(BeatSpeed,float(Mark.Size()),Launch);
                bool Desired,Pressure=false;
                if (Controlled)
                {
                    // Read the cut across the court even as the shoulders
                    // turn to face the direction of travel.
                    Desired=CarryBounce::TravelLeft(P.Left,Team ? -P.Velocity.Y : P.Velocity.Y,P.Velocity.X);
                }
                else
                {
                    // During a quick pressure bounce the mark can cross the
                    // handler just as the ball hits the floor. Read the side
                    // the ball will rise on as it comes out of the transfer.
                    const float Rise=.14f;
                    const float Ahead=FMath::Min(.36f,(1+Rise-ReleasePhase)/Hz);
                    const V2 Predicted=Mark+Defender.Velocity.GetClampedToMaxSize(3.)*Ahead;
                    Pressure=Mark.Size()<CarryBounce::PressureRangeM;
                    Desired=CarryBounce::ChooseLeft(P.Left,P.Velocity|Lateral,Predicted|Lateral,Mark.Size(),P.Velocity|P.Face);
                }
                // A selected through-leg move owns its receiving hand.
                // Keep it when the first acceleration still points out of the old lane.
                if (CarryTurn.Keep) Desired=CarryTurn.Left;
                if (!WasDribbling) DribbleBeat={.5f,P.Left,Desired};
                // The palm releases at .64. A later stick reversal must wait
                // for the next grip instead of redirecting an airborne ball.
                if (ReleasePhase>=.5f && (Controlled ? ReleasePhase<=.64f : ReleasePhase<.69f))
                    DribbleBeat.To=Desired;
                ShieldBounce.Speed=BeatSpeed;
                DribbleBeat.AdvanceAtRate(Dt,Hz,Desired,P.Left);
                // A stationary V is a natural pressure transfer, never a
                // forced switch into the defender. Follow the live hand clock.
                if (!CarryTurn.Active() && Pace<.25f && Pressure && DribbleBeat.From!=DribbleBeat.To)
                {
                    HandleBeat.Study=10;
                    HandleBeat.Tick(CarryStudy::Clip(10,DribbleBeat.To),0,.5f,CarryBounce::Rate(BeatSpeed),0,
                        DribbleBeat.From,DribbleBeat.To);
                    HandleBeat.At=DribbleBeat.Phase>=.5f ? DribbleBeat.Phase-1 : DribbleBeat.Phase;
                }
            }
            // Headless equivalent of the two moving palm sockets. The view
            // replaces these estimates with the evaluated bones.
            const double Height=116-23*DribbleBeat.Push();
            const FVector Local=DribbleBeat.Center({36,36,Height},{-36,36,Height});
            Ball=P.P+(P.Face*Local.Y+Lateral*Local.X)*.01;
            Z=Local.Z*.01;
        }
        else
        {
            Ball=P.P+P.Face*.36+Lateral*((P.Left?-1:1)*(Wide(Owner)?.79:.31));
            Z=1;
        }
        // Observe the ordinary stroke without changing its rate or center.
        if (Dribbling && WasDribbling && DribbleBeat.Hz>0 && Dt>0 && !P.Hold)
        {
            P.FadePickup.PalmVz=(Z-CatchZ)/Dt;
            P.FadePickup.PalmVelocity=((Ball-P.P)-(CatchPoint-P.Prev))/Dt;
        }
        if (ThreatState.Holding())
        {
            Z=1.f;
            if (ThreatState.Move==TripleThreat::EMove::Pump)
                Z+=FMath::SmoothStep(0.f,ThreatRules.PumpS,ThreatState.Age);
        }
        else if (P.Post.Hook && P.ScoreStyle==EScoreStyle::RunningHook)
        {
            // Draw the outside hand to the scoop origin during the push.
            const auto& Flight=SeatRules[Owner].HookFlight;
            const float Exit=Flight.Rise>0 ? Flight.Release : PostRules.HookS;
            const float Lift=FMath::SmoothStep(.4f*Exit,Exit,P.Post.Age);
            Ball=FMath::Lerp(Ball,P.P,Lift);
            Z=FMath::Lerp(1.f,T.Hand,Lift)+(Flight.Rise>0 ? Height(Owner) : 0.f);
        }
        else if (P.Lay)
            Z=1.4f+P.Lay/MoveTiming(P.MoveClip).LayTime*.85f;
        else if (P.Hold)
        {
            const auto* Step=P.ScoreStyle==EScoreStyle::BetweenRetreat && P.Finish==EFinish::StepBack ?
                T.StepBacks.Find(P.MoveClip) : nullptr;
            if (JumpShots::MovingFade(P))
            {
                const auto& Jump=JumpShots::OB_Fadeaway;
                const float Reach=(P.ForwardRig ? Jump.Forward : Jump.Guard).Z-Jump.Height(Jump.Release);
                const float Hands=FMath::Min(P.PostTurnS+T.ReadTime+T.FadeTime,P.Hold+FMath::Min(Clock,Time));
                const auto& Pickup=P.FadePickup;
                if (Pickup.GripZ>0)
                {
                    const float Span=FMath::Max(Dt,Hands-Pickup.ReadS+Pickup.ExtraS);
                    const float Age=Pickup.HeldS+Dt;
                    const float U=FMath::Clamp(Age/Span,0.f,1.f);
                    const float Blend=U*U*(3-2*U);
                    const FVector Socket=ReleaseOffset(Owner,P.Finish);
                    // The moving root carries the hand. Settle the remaining
                    // relative tangent over one read, with no step at contact.
                    const float V=FMath::Clamp(Age/T.ReadTime,0.f,1.f);
                    Ball=P.P+FMath::Lerp(Pickup.GripOffset,V2(Socket.X,Socket.Y),Blend)
                        +Pickup.PalmVelocity*(Age*(1-V)*(1-V));
                    Z=Height(Owner)+FMath::Lerp(Pickup.GripZ,Reach,Blend)+
                        Pickup.PalmVz*Span*U*(1-U)*(1-U);
                }
                else Z=Height(Owner)+FMath::Lerp(1.18f,Reach,FMath::SmoothStep(0.f,Hands,P.Hold));
            }
            else
            {
                const float HandAtRelease=T.Hand+float(ReleaseOffset(Owner,P.Finish).Z);
                if (Step)
                {
                    const float Reach=HandAtRelease-Step->Sample(Step->ShotReleaseS).Z;
                    Z=Height(Owner)+FMath::Lerp(1.18f,Reach,FMath::SmoothStep(Step->LandS,Step->ShotReleaseS,P.Hold));
                }
                else
                {
                    // The stock step-back raises the ball before the hop ends.
                    const float Hands=P.Finish==EFinish::StepBack ? T.Perfect : ShotTarget(Owner);
                    Z=FMath::Lerp(1.18f,HandAtRelease,P.GatherProgress(Hands));
                }
            }
        }
        else if (P.Pose=="PumpFake" && P.Lock)
            Z=1+P.Lock*2;
        if (P.Lay)
        {
            // The scoop and putback start their flight directly above the
            // shooter. Bring the carried ball up to that point during lift.
            const auto& Clip=MoveTiming(P.MoveClip);
            const float Lift=FMath::SmoothStep(Clip.LaneOpenS,Clip.LayTime,P.Lay);
            Ball=FMath::Lerp(Ball+P.Face*.22,P.P,Lift);
        }
        if (P.Air && !P.Hold) Z=1.4f+AirHeight(P);
        if (Dt>0 && P.Throw.Left>0 && IsTeammate(Owner,PassReceiver) &&
            PassBoundary::MovingPass(*this,Owner,P.Velocity))
        {
            // A quick turn can swing the dribble socket behind the throw.
            // Carry the previous grip with the stride and draw it into the
            // actual release pocket before the pass leaves the hands.
            const V2 Aim=Lead(A[PassReceiver]);
            const auto Pocket=ReadRelease(Owner,Aim,P.Throw.Overhead,false);
            const float Grip=FMath::Min(1.f,Dt/P.Throw.Left);
            V2 Hand=Pocket.Hand;
            if (Hand.Equals(P.P,.001))
            {
                // The flight starts at the body axis. Allow a radius of reach
                // but don't push past the first flight step on a slow lob
                // against the run or a very short pass.
                const V2 To=Aim-P.P;
                const double Rate=FMath::Min(double(DeliverySpeed(Owner,Aim,P.Throw.Lob,false)),
                    To.Size()/FMath::Max(Dt,T.SharedReference.PassMinFlightS));
                const double First=Dt*(Rate+(P.Velocity|To.GetSafeNormal()));
                Hand+=P.Face*FMath::Clamp(First,0.,.135);
            }
            // Gather a wrap sooner so the grip turns with the chest rather
            // than cutting across it while the passer is still running.
            const float Gather=P.Throw.Wrap ? .18f*P.Throw.Span : 0.f;
            const float Draw=Dt/FMath::Max(Dt,P.Throw.Left-Gather);
            Ball=Bound(FMath::Lerp(CatchPoint+(P.P-P.Prev),Hand,Draw));
            Z=FMath::Lerp(CatchZ,T.PassHeight+Pocket.Lift,Grip);
        }
        else if (P.Throw.Overhead && P.Throw.Left>0 && P.JumpPassAge<0)
        {
            const float Lift=FMath::SmoothStep(0.f,.8f,1.f-P.Throw.Left/P.Throw.Span);
            Ball=FMath::Lerp(Ball,P.P,Lift);
            Z=FMath::Lerp(Z,T.PassHeight+FPassRelease::OverheadLift,Lift);
        }
        if (!separate && ApproachBall(Dt,CatchPoint,CatchZ,WasDribbling))
        {
            FreeBeat={};
            PalmOwner=-1;
            return;
        }
        if(separate && Split.I==Owner)
        {
            Split.Motor=DribbleBeat;
            Split.MotorDribbling=Dribbling;
            Split.MotorLeft=P.Left;
            // A fresh, ordinary step-back can begin during receipt without
            // a buffered retreat. Keep its actual shot clock and ramp only
            // the remaining palm offset from the time of this new input.
            const bool fresh=P.Hold && P.Finish==EFinish::StepBack &&
                P.ScoreStyle!=EScoreStyle::BetweenRetreat;
            // If the shot was already held at receipt, both entry routes
            // use the same horizontal pocket from the outset.
            const bool late=fresh && P.Hold<=Split.Vz+UE_SMALL_NUMBER;
            const double grip=late ? FMath::SmoothStep(0.,.075,double(P.Hold)) : 1.;
            if(Split.Stage==5 && !P.CrossAge && !P.Extra && Split.Vz>=Split.Rise && grip>=1.)
            {
                Split.Stage=6;
                P.Left=physicalLeft;
                if (Dribbling && !P.Hold && !HandleBeat.Valid() && !HandleBeat.Linked)
                {
                    // The opposite hand just completed its actual pickup.
                    // Resume the live dribble at that palm, never mid-flight
                    // at the hidden motor's unrelated phase.
                    DribbleBeat=physicalBeat;
                    DribbleBeat.Hz=Split.Motor.Hz;
                    Ball=P.P+P.Face*.36+Lateral*(P.Left?-.36:.36);
                    Z=.01*(116-23*DribbleBeat.Push()-CarryBounce::RadiusCm);
                }
            }
            else
            {
                const auto nominal=Ball; const auto motor=DribbleBeat;
                const auto above=Z;
                Ball=CatchPoint; Z=CatchZ;
                DribbleBeat=physicalBeat;
                P.Left=physicalLeft;
                const bool receiving=Split.Stage==5;
                if(StrokeStep(Dt))
                {
                    if (receiving && fresh && Split.Stage==5)
                    {
                        const double u=FMath::Min(1.,double(Split.Vz)/Split.Rise);
                        const double blend=u*u*(3-2*u);
                        const V2 side(-P.Face.Y,P.Face.X);
                        const double palm=.01*(116-23*DribbleBeat.Push()-CarryBounce::RadiusCm);
                        Ball+=side*((P.Left?-1.:1.)*.05*(1-grip)*blend);
                        Z+=(above-1.18-Height(Owner)-(1-grip)*(1.18-palm))*blend;
                    }
                    return;
                }
                Ball=nominal; Z=above;
                DribbleBeat=motor;
            }
        }
        auto& F=FreeBeat;
        auto& Beat=DribbleBeat;
        const bool supported=HumanControlled(Owner) && Dribbling && !HandleBeat.Valid() && !HandleBeat.Linked &&
            !CarryTurn.Active() && Beat.Hz>0 && !P.CrossAge && !P.Extra &&
            !P.Down && !P.Stun && !P.Landing && !P.Air && !P.DeadDribble && !GatheringLoose;
        // Observe completed ordinary samples only. No change to the live center,
        // hand, rate or pickup tangent until an actual DirectBetween takes ownership.
        F={};
        PalmOwner=-1;
        if(supported && WasDribbling && Dt>0)
        {
            // Passive history only. Range shapes the ordinary beat, never
            // eligibility for an accepted take. FBeat attaches at .36..64.
            PalmOwner=Owner;
            PalmLeft=Beat.From;
            F.I=Owner;
            // An ordinary switch is already travelling to its other hand.
            F.Left=Beat.Phase>=.5f && Beat.Phase<=.64f ? Beat.From : Beat.To;
            F.Origin=Ball;
            F.Z0=Z;
            F.V=(Ball-CatchPoint)/Dt;
            F.Rising=Beat.Phase<.36f;
            F.V0=(Z-CatchZ)/Dt;
            if(Beat.Phase>.64f)
            {
                const double radius=.01*CarryBounce::RadiusCm;
                F.Floor=(F.V0+FMath::Sqrt(F.V0*F.V0+19.62*FMath::Max(0.,F.Z0-radius)))/9.81;
            }
        }
        // A running pickup may begin on the other side of the dribble.
        // Bound its hand travel just like a gather off a loose ball.
        const bool settle=Split.I==Owner && Split.Stage==6;
        if (GatheringLoose || P.Lay || settle)
        {
            const V2 Target=Ball;
            const float HandZ=Z;
            Ball=CatchPoint+(Target-CatchPoint).GetClampedToMaxSize(12.*Dt);
            Z=FMath::FInterpConstantTo(CatchZ,HandZ,Dt,9.f);
            if (settle && Target.Equals(Ball,.001) && FMath::Abs(Z-HandZ)<=.001f) Split={};
            if (GatheringLoose)
                GatheringLoose=!Target.Equals(Ball,.001) || FMath::Abs(Z-HandZ)>.001f;
        }
    }
    else if (Phase == EPlay::Pass)
    {
        PassFlight(U, Dt, Direct);
    }
    else if (Phase == EPlay::Shot || Phase == EPlay::Dunk)
    {
        if(!Ultimate) Glass(Dt);
        FVector OldBall(Ball, Z);
        bool Dunk = Phase == EPlay::Dunk;
        // Every ordinary and ability shot shares ShotPoint; a lifted shape only adds lift.
        auto Point=!Ultimate && !Dunk ? ShotPoint(U) : Arc(Origin,Goal,U,Dunk,Scoop,Bank);
        if (!Dunk && !Ultimate && !Made && U>.84f)
        {
            // Approach the top of the struck rim segment on the way down.
            const V2 Radial=(ReboundSpot-Goal).GetSafeNormal();
            Point+=FVector(Radial*LooseRace::RimRadius,LooseRace::ContactRadius)*FMath::SmoothStep(.84f,1.f,U);
        }
        Ball=V2(Point.X,Point.Y);
        Z=Point.Z;
        if(Ultimate)
        {
            auto& D=Data[Caller];
            // Advance the airborne athlete along the authored route. The landing
            // position must survive the score and dead-ball reset.
            if(D.UltimatePrimary=="DoubleSpinFade" || D.UltimatePrimary=="PivotSpinDunk" ||
               ((D.UltimatePrimary=="ShammgodDunk" || D.UltimatePrimary=="UpAndUnder") && !A[Owner].FinishClip.IsNone())) AdvanceFinish(Dt);
            else if(Dunk && !SwingUltimate())
            {
                const V2 StartPos=Owner==Caller?Origin:FeedSpot;
                const double Travel=D.UltimatePrimary=="ProtectedDunk" ?
                    DunkFlight::ProtectedTravel(U) : FMath::SmoothStep(0.f,1.f,U);
                const V2 TargetPos=FMath::Lerp(StartPos,Goal,Travel);
                MoveBy(Owner,TargetPos-A[Owner].P,V2::Distance(StartPos,Goal)*1.5*Dt/Duration+.001);
            }
            if(D.UltimatePrimary=="ApexThree")
            {
                float Drift=Duration-D.UltimateFlightS;
                V2 At=OrbitalSpot();
                const FVector Flight=OrbitalBall(Elapsed);
                Ball=V2(Flight);
                if(Drift>0 && Elapsed-Dt<Drift) MoveBy(Owner,(At-Origin)*(FMath::Min(Dt,Drift-Elapsed+Dt)/Drift),D.UltimateArcM*Dt/Drift+.001);
                Z=Flight.Z;
            }
            if (Dunk)
            {
                // Authored hand tracks can sweep behind the baseline even
                // with legal feet. Constrain only the carried ball, never a spill.
                Ball=Bound(Ball);
                const auto Flight=DunkFlight::Path(*this);
                if (Elapsed>=Flight.Takeoff)
                {
                    Z=Flight.Height(Elapsed);
                    // Height() supplies the airborne lift. Preserve SeekFinish's
                    // authored root for the first frame after Basket().
                }
            }
            if (Dunk)
            {
                const int Guard=UltimateChallenger();
                if (Guard>=0) UltimateReached|=1<<Guard;
            }
            UltimateReaches(Dt);
            // The counter window closed during the tell. A defender who
            // actually meets the finisher in the air loses this contact,
            // without replacing the ultimate track or adding hang time.
            if (Dunk && Made && !PosterLocked && D.UltimatePrimary!="ProtectedDunk" && Height(Owner)>.05f)
            {
                for (int J : Opponents(Owner))
                {
                    const auto& Q=A[J];
                    if (!Q.NormalJump || !Q.Air || Q.Down) continue;
                    const double Gap=V2::Distance(Q.P,A[Owner].P);
                    const bool Body=Gap<=.88 && Height(J)>.08f;
                    const bool Reach=Duration-Elapsed<=.09f && BlockActive(Q) && Gap<=PosterReachM &&
                        V2::Distance(Q.P,Rim(Team))<=PosterReachM && V2::Distance(A[Owner].P,Rim(Team))<=PosterReachM;
                    if (!Body && !Reach) continue;
                    PosterLocked=true;
                    PosterDunker=Owner;
                    PosterDefender=J;
                    PosterVariant=-1;
                    PosterAge=1.2f;
                    PosterElapsed=PosterSlamAt=0;
                    PosterStart=Elapsed;
                    PosterMonster=false;
                    Action.Poster(Owner,J,Live);
                    ++Posters;
                    break;
                }
            }
            if (Dunk && PosterLocked && PosterDefender>=0)
            {
                // Carry the shoulder contact through the slam. Keep the
                // defender on the side they challenged from, never swap sides.
                auto& Q=A[PosterDefender];
                const V2 Along=(Goal-(Owner==Caller ? Origin : FeedSpot)).GetSafeNormal();
                const V2 Across(-Along.Y,Along.X);
                const V2 Gap=Q.P-A[Owner].P;
                const double Side=Across|Gap;
                const double Out=FMath::Clamp(.62-FMath::Abs(Side),0.,1.2*Dt);
                // A chase-down hits the rear shoulder. Driving that player
                // toward the hoop would push them through the dunker's back.
                const double Depth=Along|Gap;
                const double Push=FMath::Clamp(.64-FMath::Abs(Depth),0.,5.5*Dt)*(Depth<0 ? -1. : 1.);
                const V2 Delta=Along*Push+Across*(Side<0 ? -Out : Out);
                Q.Stride=V2::ZeroVector;
                MoveBy(PosterDefender,Delta,Delta.Size());
                Q.Face=(A[Owner].P-Q.P).GetSafeNormal();
            }
        }
        const auto* Track=Dunk && !Ultimate ? DunkTrack() : nullptr;
        if (Track)
        {
            const double At=FMath::Min(double(Elapsed),Track->Contact);
            const V2 Feet(Track->World(DunkStart,DunkDir,A[Owner].ForwardRig,At));
            const V2 Authored=Feet+(Origin-DunkStart)*Track->OriginWeight(At)+DunkEntryOffset(At);
            const V2 Target=Alley.Valid() ? Alley.Root(Origin,Authored,At,Track->Takeoff) : Authored;
            if (Alley.Valid() && Alley.PosterMark>=0 && !PosterLocked && At>Alley.Reaction)
            {
                const int Mark=Alley.PosterMark;
                const V2 Meet(Track->World(DunkStart,DunkDir,A[Mark].ForwardRig,Track->Impact,true));
                const double StepS=FMath::Min(double(Dt),At-Alley.Reaction);
                const V2 Follow=(Meet-A[Mark].P)*(StepS/FMath::Max(StepS,Track->Impact-At+StepS));
                MoveBy(Mark,Follow,Follow.Size());
            }
            const V2 TravelDelta=Target-A[Owner].P;
            MoveBy(Owner,TravelDelta,TravelDelta.Size());
        }
        else if(Dunk && (!Ultimate || SwingUltimate()))
        {
            const float AdvanceU=DunkProgress(U)-DunkProgress(FMath::Clamp((Elapsed-Dt)/Duration,0.f,1.f));
            const V2 Delta=(Goal-Origin)*AdvanceU;
            MoveBy(Owner,Delta,Delta.Size());
            if (DunkRunRate>1 && Dt>0)
            {
                // The gather may already have consumed part of this tick.
                const float Approach=FMath::Clamp(Dt-Elapsed,0.f,Dt);
                A[Owner].Velocity=(Delta+A[Owner].Velocity*Approach)/Dt;
            }
        }
        if (RejectPlant()) return;
        if (Alley.Valid() && !AdvanceAlleyOop()) return;
        if (Track && !PosterLocked && Elapsed-Dt<Track->Impact && Elapsed+UE_KINDA_SMALL_NUMBER>=Track->Impact)
        {
            if (Alley.Valid() && Alley.PosterMark>=0) TryPoster(Alley.PosterMark);
            else for (int J : RivalOrder(Owner)) if (TryPoster(J)) break;
        }
        if (PosterLocked && AlleyProbe!=EAlleyProbe::Off) return;
        if (Track && PosterLocked && A[PosterDefender].Down)
        {
            const auto& Blocker=A[PosterDefender];
            const V2 Offset=V2(Track->World(DunkStart,DunkDir,Blocker.ForwardRig,Elapsed,true))-Blocker.P;
            MoveBy(PosterDefender,Offset,Offset.Size());
        }
        if (!Ultimate && !Dunk && GuideShotBlock()) return;
        // On a dunk the ball is carried through the challenge, never released
        // on a shot arc. Keep the paired poster and live rim contact rules.
        if (Dunk && !Ultimate && !PosterLocked && Rising() && (!Track || Elapsed>=Track->Takeoff) &&
            (!Alley.Valid() || Elapsed>Alley.Apex+AlleyRules.BlockWindowS))
        {
            for (int j:Opponents(Owner))
            {
                auto &Q = A[j];
                float Gap;
                if (Alley.Valid() && Alley.PosterMark==j) continue;
                if(BlockActive(Q) && HandGap(j,Q,OldBall,FVector(Ball,Z),Fading,Gap)<=0)
                {
                    if (PosterRange() && !Alley.Valid() && Track && Elapsed<Track->Impact && Q.NormalJump &&
                        !Q.RearClaw && PosterFuel(A[Owner].Fuel+Data[Owner].PosterEdge(Data[j])+(A[Owner].SigMove==SigMoves::EMove::Dunk ? SigMoves::Edges().PosterFuel : 0.f),Q.Fuel) &&
                        V2::Distance(Q.P,V2(Track->World(DunkStart,DunkDir,Q.ForwardRig,Track->Impact,true)))<=PosterReachM)
                        continue;
                    if (TryPoster(j,true)) break;
                    FBlockContact Hit;
                    if (!Hit.Sweep(*this,j,OldBall,FVector(Ball,Z))) continue;
                    if (AlleyProbe!=EAlleyProbe::Off) { AlleyProbe=EAlleyProbe::Blocked; return; }
                    if (Alley.Valid())
                        COURT_REPORT(TEXT("ALLEY slam block=%d at=%.4f attack=%.2f defense=%.2f"),j,Elapsed,A[Owner].Fuel,Q.Fuel);
                    if (Harness)
                        COURT_REPORT(TEXT("AI BLOCK_HIT actor=%d live=%.5f ordinary=%d"),j,Live,
                            int(Q.NormalJump && !Q.RearClaw));
                    BlockGap = Gap;
                    Hit.Resolve(*this);
                    return;
                }
            }
        }
        if (AlleyProbe!=EAlleyProbe::Off) return;
        // Finish the contact-to-slam portion even when first contact is on the last travel step.
        if (!Ultimate && !Track && PosterLocked && PosterElapsed < PosterPair::SlamSpan) { Elapsed=FMath::Min(Elapsed,Duration); return; }
        if (U >= 1 - UE_KINDA_SMALL_NUMBER)
        {
            if (Made)
                Basket();
            else
            {
                Event(TEXT("OFF THE RIM"), Owner);
                Loose(Owner, true);
            }
        }
    }
    else if (Phase == EPlay::Loose)
    {
        const bool BallOut=LooseRace::Advance(*this,Spill,Ball,Z,Dt);
        LooseVelocityZ=float(Spill.Velocity.Z);
        ReboundSpot=Goal=LooseRace::Pursuit(*this);
        if (!LooseMove.IsNone()) A[Last].LastFumble.LastBall=Ball;
        if (Harness && Swat.Active(*this) && Elapsed<=Dt)
        {
            const FVector Delta(Ball-Origin,Z-LooseZ);
            COURT_REPORT(TEXT("BLOCK DEFLECT id=%d actor=%d live=%.5f alignment=%.5f dx=%.4f dy=%.4f dz=%.4f"),
                Id,Swat.Player,Live,Delta.GetSafeNormal()|Swat.Swing,Delta.X,Delta.Y,Delta.Z);
        }
        if (BallOut)
        {
            if (Spill.FailedPickup || (Spill.Active() && Last==Spill.Passer)) ++A[Last].Turnovers;
            Event(TEXT("LAST TOUCH"), Last);
            Restart(1 - TeamOf(Last), true);
            return;
        }
        // A third player can react before the last two participants.
        if (Elapsed<.065f || (Swat.Active(*this) && Swat.Pop && LooseVelocityZ>0 && !Spill.Bounced)) return;
        int Winner=INDEX_NONE;
        double Best=-1.e9;
        for (int J:Players())
        {
            const auto& P=A[J];
            if (OffCourt(J) || P.Down || P.Lock>0 || P.Reach>0 || P.Stun || P.Swipe) continue;
            if (!RimHit && (J==Owner || J==Last) && Elapsed<FMath::Max(.15f,T.FumbleFreeS)) continue;
            if ((J==Last || J==Spill.Passer) && Spill.Active() && !Spill.Stripped &&
                Last!=Spill.Passer && Elapsed<FPassRelease::TipRecoveryS) continue;
            const double Gap=Dist(P.P,Ball);
            if (Gap>Radius(J)) continue;
            const float Lift=P.Air ? AirHeight(P) : 0.f;
            const float Board=ReboundAvailable ? FHiddenRatings::Edge(Data[J].Ratings().Rebounding) : 0.f;
            const float Reach=ReboundAvailable ? BoardReach(J,Lift,float(Gap)) :
                FMath::Lerp(1.35f,T.Hand,FMath::SmoothStep(0.f,.2f,Lift))+Lift;
            if (Z>Reach || Z+.18f<Lift) continue;
            // Position dominates a close race. Preserve a box-out edge among
            // eligible players, and only prefer a selected player within reach.
            const double Rank=-Gap+.003*Data[J].Power+.16*Board+(J==Selected ? .12 : 0.)+
                (RimHit && J==Leader && !Spill.Bounced ? .22 : 0.);
            if (Rank>Best) { Best=Rank; Winner=J; }
        }
        if (Winner>=0)
        {
            const bool Steal=Spill.Stripped && TeamOf(Winner)!=Team;
            const int Stripper=Last;
            if (Steal)
            {
                ++A[Owner].Turnovers;
                Award(Stripper,Stop,T.StopAward);
            }
            if (!LooseMove.IsNone()) A[Last].LastFumble.RecoveredBy=Winner;
            if (RimHit)
                Secure(Winner);
            else
                Gain(Winner);
            if (Steal) Event(TEXT("STEAL"),Stripper,true);
            else Event(TEXT("RECOVERY"),Winner);
        }
    }
}

void FMatch::RecoverTurbo(FHooper& P,float Dt) const
{
    if (P.TurboExhausted()) return;
    if (P.Hot)
        P.Fuel = P.TurboLimit;
    else if (!P.Rest)
        P.Fuel = FMath::Min(P.TurboLimit, P.Fuel + Dt * T.Regen * P.RegenScale);
    if (P.CanSprint()) P.SprintRecovery=false;
}

namespace
{
// Deliberate interaction pairs already have a collision response. Do not
// exempt their teammates, or everyone else in the paint, along with them.
bool ContactOwned(const FMatch& M,int I,int J)
{
    const auto& P=M.A[I];
    if (M.PosterLocked && M.PosterDunker==I && M.PosterDefender==J) return true;
    if (M.TeamOf(I)==M.TeamOf(J)) return false;
    if (P.Bowl.StumbleSpan && P.Bowl.BowledBy==J) return true;
    if (P.Bowl.ScreenLeft>0 && P.Bowl.ScreenBy==J &&
        (P.Bowl.BlindScreen || P.LaidOutByScreen())) return true;
    if (P.Post.Active && P.Post.Contact==J) return true;
    if (P.Sealed && P.Rival==J) return true;
    if (I!=M.Owner) return false;
    const auto& Q=M.A[J];
    return (M.Phase==EPlay::Dunk || M.Phase==EPlay::Shot || P.Lay) &&
        Q.Air && Q.NormalJump;
}

// Keep the last body width solid after all six movement paths have advanced.
// Sweep still owns impacts (including unseen picks). This pass handles the
// ordinary crossings that Sweep deliberately does not classify as a hit.
void ResolveTraffic(FMatch& M,const V2* Start,float Dt,int Stopper,int Victim)
{
    if (M.Phase==EPlay::Final || Dt<=0) return;
    const int Count=M.PlayerCount();
    const double Width=M.T.Body;
    // The planted partner is below the flight, not in its path on the floor.
    const int Planted=M.Phase==EPlay::Dunk && M.Ultimate && M.IsPlayer(M.Owner) &&
        M.Data[M.Owner].UltimatePrimary=="ProtectedDunk" ? M.A[M.Owner].TargetMark : INDEX_NONE;
    const bool Carry=M.Phase==EPlay::Carry && M.Owner>=0 && M.Owner<Count;
    const V2 Before=Carry ? M.A[M.Owner].P : V2::ZeroVector;
    auto Mobility=[&](int I)
    {
        const auto& P=M.A[I];
        // Let the runner go around a set body. A held ball, plant or
        // airborne path must not be shoved off its intended mark.
        if (I==Planted || I==Stopper || I==Victim || P.Air || P.Landing || P.Hold || P.Lay || P.Throw.Left || P.Post.Active ||
            P.Sealed || P.Plant>=M.T.PlantTime || !P.FinishClip.IsNone() ||
            (I==M.Owner && (M.Phase==EPlay::Inbound || M.Phase==EPlay::Dunk ||
                M.Phase==EPlay::Tell || P.DeadDribble || M.ThreatState.Holding())) ||
            (P.Route==ERoute::Set && P.Stationary>=HoopsAI::ScreenUse::PlantS)) return 0.;
        return 1.;
    };
    double Free[FMatch::MaxPlayers];
    for (int I=0;I<Count;++I) Free[I]=Mobility(I);
    // Revisit contacts in a crowd: correcting one shoulder can touch another.
    for (int Pass=0;Pass<5;++Pass)
    {
        bool Changed=false;
        for (int I=0;I<Count;++I)
        for (int J=I+1;J<Count;++J)
        {
            auto& P=M.A[I];
            auto& Q=M.A[J];
            const V2 D=P.P-Q.P;
            if ((I==M.Owner && J==Planted) || (J==M.Owner && I==Planted)) continue;
            if ((I==Stopper && J==Victim) || (J==Stopper && I==Victim)) continue;
            if (D.SizeSquared()>=Width*Width || P.Down || Q.Down ||
                ContactOwned(M,I,J) || ContactOwned(M,J,I)) continue;
            const V2 Old=Start[I]-Start[J];
            // Keep the incoming side even on a large step. A pair already
            // touching after a contact clip separates gradually on recovery.
            const double Range=D.Size();
            const V2 N=(Old|D)<0 ? Old.GetSafeNormal() :
                Range>UE_SMALL_NUMBER ? D/Range : Old.IsNearlyZero() ? V2(1,0) : Old.GetSafeNormal();
            const double Depth=FMath::Min(Width,Old.Size()+Dt*1.5)-(D|N);
            if (Depth<.00001) continue;
            const double A=FMath::Max(0.,(Start[I]-P.P)|N);
            const double B=FMath::Max(0.,(Q.P-Start[J])|N);
            double U=Free[I], V=Free[J];
            if (!U && !V)
            {
                // Two protected actions may still approach each other. Keep
                // live air paths and stationary plants, yield the moving feet.
                if (I!=Stopper && !P.Air && A>0) U=A;
                if (J!=Stopper && !Q.Air && B>0) V=B;
                if (!U && !V) continue;
            }
            if (U && V && A+B>.00001) { U=A; V=B; }
            const double Share=U/(U+V);
            auto Shift=[&](int K,V2 Normal,double Amount)
            {
                if (Amount<=0) return 0.;
                auto& H=M.A[K];
                const V2 At=H.P;
                M.MoveBy(K,Normal*Amount,Amount);
                // Absorb only the inward normal. Leave the tangent and
                // same-direction travel intact so contact cannot launch a player.
                const auto& Other=M.A[K==I ? J : I];
                const double Limit=FMath::Min(0.,Other.Velocity|Normal);
                const double Closing=Limit-(H.Velocity|Normal);
                if (Closing>0) H.Velocity+=Normal*Closing;
                if (M.Runout[K].Kind!=FMatch::FRunout::None) M.Runout[K].Travel=H.Velocity;
                return (H.P-At)|Normal;
            };
            const double First=Shift(I,N,Depth*Share);
            const double Second=Shift(J,-N,(Free[J] || V) ? Depth-First : 0.);
            if ((Free[I] || U) && First+Second<Depth-.00001) Shift(I,N,Depth-First-Second);
            Changed=true;
        }
        if (!Changed) break;
    }
    if (Carry && M.A[M.Owner].P!=Before)
    {
        // Body separation is the last operation of the step. A released
        // ball cannot be pushed by its carrier's shoulder correction.
        const int stage=M.Split.I==M.Owner ? M.Split.Stage : 0;
        if (stage==1 || stage==3 || stage==4 ||
            (M.Stroke.Requested && !M.Stroke.Caught && M.Stroke.I==M.Owner)) return;
        const V2 previous=M.Ball;
        M.Ball=M.Bound(previous+(M.A[M.Owner].P-Before));
        auto& spin=M.Stroke;
        if (!spin.Requested && spin.Previous==M.Owner && spin.Last==previous)
        {
            spin.Incoming+=(M.Ball-previous)/Dt;
            spin.Last=M.Ball;
        }
        auto& beat=M.FreeBeat;
        if (!stage && beat.I==M.Owner && beat.Origin==previous)
        {
            // Observe the actual completed ordinary sample, including traffic.
            beat.V+=(M.Ball-previous)/Dt;
            beat.Origin=M.Ball;
        }
    }
}
}

void FMatch::CommitSprint(int I,FCommands& C,float Dt,int BallDefender)
{
    auto& P=A[I];
    auto& Age=P.SprintCommit;
    if (HumanControlled(I)) { Age=0; return; }
    // Count gameplay time including paid turns. Release starts the cooldown,
    // even after a longer sprint or a forced stop.
    constexpr int Units=6000, Minimum=Units, Cooldown=Units/2;
    const int Step=FMath::RoundToInt(Dt*Units);
    const bool Interrupted=!CanSprint(I) || P.Stun || P.Down ||
        P.Air || P.Sealed || P.Hold || P.Lay || P.Throw.Left ||
        C.Move.IsNearlyZero() || C.Stance || C.Jump || C.Reach || C.Post || C.Pick ||
        C.Pass || C.Shoot || C.Release || C.Ultimate || C.Spin || !C.Flick.IsNearlyZero();
    // Ending the run starts cooldown, but the final step can still pay
    // for a crossover or rim finish. The action charges its own cost. Without
    // Turbo a planned running layup would be picked again as a pull-up jumper.
    const bool PaidEdge=Age>0 && C.Turbo && I==Owner &&
        ((!C.Flick.IsNearlyZero() && CanBlowBy(I)) ||
         (C.Shoot && Phase==EPlay::Carry && P.Free() && (CanPowerDunk(I,C) || AttackingRim(I,C))));
    // All steering paths (including forced recoveries) meet here. Price
    // the whole minimum before a new burst, then only the next stride.
    // An accepted sprint finishes its minimum even across an assignment change.
    if (!Interrupted && C.Turbo && (Age==0 || Age>=Minimum) &&
        !HoopsAI::Turbo::CanFund(*this,I,Age ? Dt : float(Minimum)/Units,Age==0,BallDefender))
    {
        C.Turbo=false;
        // Steering normalized the requested velocity by the sprint cap.
        C.Move=(C.Move*(Speed(I,true)/Speed(I))).GetClampedToMaxSize(1);
    }
    if (Age>0 && (Interrupted || (Age>=Minimum && !C.Turbo))) Age=-Cooldown;
    if (Age<0)
    {
        Age=FMath::Min(0,int(Age)+Step);
        if (!C.Move.IsNearlyZero() && !PaidEdge) C.Turbo=false;
        return;
    }
    if (Interrupted) return;
    if (!C.Turbo && Age>0)
    {
        // Keep the trigger through a tactical re-read. A partial stick still
        // requests the same braking speed under the higher sprint cap.
        if (C.Move.SizeSquared()<.999)
            C.Move*=Speed(I,false)/Speed(I,true);
        C.Turbo=true;
    }
    if (C.Turbo) Age=FMath::Min(Minimum,int(Age)+Step);
}

void FMatch::Step(float Delta, FCommands Input)
{
    // A stopped clock or a consumed command can bypass Act altogether.
    for (int I:Players())
    {
        auto& P=A[I];
        if (P.FadePickup.Waiting)
        {
            auto Edge=(Basics || LocalTeams) ? Script[I] : Input;
            const bool Lost=!Edge.ShootHeld && !Edge.Release && !P.FadePickup.EdgeS;
            Edge.Release=false; // A release can precede the return to hand.
            if (I!=Owner || !HumanControlled(I) || Phase!=EPlay::Carry || !LivePlay() ||
                Lost || Paused || StopLeft>0 || HoldFrame>0 || LegendaryFrozen() || Freeze>0 || Ultimate || Oop ||
                !Dribbling || !P.Free() || P.Stun || P.Sealed || P.Landing || P.DeadDribble ||
                P.Post.Active || P.Committed || P.Link.Queued || !P.Link.Clip.IsNone() ||
                Edge.ScoreConflict() || Edge.Post || Edge.Pick || Edge.SigHeld ||
                Edge.ContextFamily!=SigMoves::EFamily::None || !Edge.Flick.IsNearlyZero())
                P.FadePickup={};
        }
        if (P.ScoreStyle!=EScoreStyle::BetweenRetreat || P.Hold) continue;
        const auto& C=(Basics || LocalTeams) ? Script[I] : Input;
        if (I!=Owner || !HumanControlled(I) || Phase!=EPlay::Carry || !LivePlay() ||
            StopLeft>0 || HoldFrame>0 || LegendaryFrozen() || Freeze>0 || Ultimate ||
            C.ScoreConflict() || C.Post || C.Pick || C.SigHeld || !C.Flick.IsNearlyZero() ||
            ((P.RetreatHeld || P.RetreatWaitS>=0) && !C.ShootHeld))
            P.CancelRetreat();
    }
    if (Paused || Delta <= 0 || Phase == EPlay::Final)
        return;
    ++StepDepth;
    ON_SCOPE_EXIT
    {
        if (!--StepDepth) UpdateDefenderResponses();
        if (!StepDepth && (Harness || Audit.CourtFilm) && LivePlay())
            for (int I : Players()) Audit.CourtSample(*this,I,A[I].P,false);
    };
    auto Dec = [](float &V, float D) { V = V - D < UE_SMALL_NUMBER ? 0 : V - D; };
    if (LegendaryFrozen() && !ensureMsgf(LegendaryActor>=0 && LegendaryActor<PlayerCount() &&
        FMath::IsFinite(LegendaryLeft) && LegendaryLeft>0,
        TEXT("Invalid Legendary hold actor=%d remaining=%f"),LegendaryActor,LegendaryLeft))
        ClearLegendary();
    if (StopLeft!=0 && !ensureMsgf(Stopper>=0 && Stopper<PlayerCount() && FMath::IsFinite(StopLeft) && StopLeft>0,
        TEXT("Invalid Ultimate stop actor=%d remaining=%f"),Stopper,StopLeft))
        StopLeft=0;
    // Split a frame that straddles resume. Only its unfrozen tail may simulate.
    const float Tail=LegendaryFrozen() ? FMath::Max(0.f,Delta-float(LegendaryLeft)) : 0.f;
    Delta-=Tail;
    // Exhaustion follows unpaused match time, including inbounds and slow motion.
    // Ordinary spending still uses the gameplay clock below.
    bool ExhaustedAtStart[MaxPlayers]{};
    for (int I : Players()) ExhaustedAtStart[I]=A[I].TurboExhausted();
    // Credit the first refill after actions so held Turbo can't consume it
    // on the very frame the timer expires.
    ON_SCOPE_EXIT
    {
        for (int I : Players())
        {
            auto& P=A[I];
            if (!ExhaustedAtStart[I] || !P.TurboExhausted()) continue;
            Dec(P.Rest,Delta);
            if (!P.Rest) RecoverTurbo(P,Delta);
        }
    };
    if (LegendaryFrozen())
    {
        Dec(Clock,Delta);
        if (BackcourtLeft>=0) Dec(BackcourtLeft,Delta);
        if (Clock<UE_KINDA_SMALL_NUMBER) Clock=0;
    }
    // Capture a tap even during the score hold, but never while paused.
    const bool ManualInbound=Phase==EPlay::Inbound && Resetting && HumanControlled(PassReceiver);
    if (ManualInbound && Elapsed<=PickupS)
    {
        // X switches the controlled receiver. A commits the throw, even
        // during the score hold. Fixed local seats retain their own input.
        if (!LocalTeams && Input.Shoot && !InboundRead.Called) SelectOutlet();
        InboundRead.Called|=(LocalTeams ? Script[PassReceiver] : Input).Pass;
    }
    // Keep Live advancing while waiting for the catch. Withholding a pass
    // must not let a human receiver run out regulation.
    const bool StopClock=ManualInbound || (Phase==EPlay::Inbound && Resetting && !ScoredReset);
    const double Remaining=Time+RegulationResidual;
    const double Wall=StopClock ? Delta : FMath::Min(Remaining,double(Delta));
    const double NextLive=Live+LiveResidual+Wall;
    Live=float(NextLive);
    LiveResidual=NextLive-Live;
    if (!StopClock)
    {
        const double Left=FMath::Max(0.,Remaining-Wall);
        Time=Left<.00001 ? 0.f : float(Left);
        RegulationResidual=Time>0 ? Left-Time : 0.;
        if (Time<=0 && Remaining>0) HornAttempt=ContinueAtHorn();
        if (Time<=0 && !HornAttempt)
        {
            StopLeft=HoldFrame=Freeze=0;
            Horn();
            return;
        }
    }
    if (LegendaryFrozen())
    {
        BufferLegendary(Input);
        LegendaryLeft-=Delta;
        if (LegendaryLeft>1.e-6) return;
        const int I=LegendaryActor;
        LegendaryActor=INDEX_NONE;
        LegendaryLeft=0;
        // A violation still wins, but inbound motion must wait for the full hold.
        if (!ShotClockExpired() && TeamOf(I)!=Team) BeginPlannedStop(I);
        if (Tail>1.e-6f) Step(Tail,{});
        return;
    }
    if (HoldFrame>0 && StopLeft<=0)
    {
        Dec(HoldFrame,Delta);
        return;
    }
    const int Counter=StopLeft>0 ? Stopper : -1;
    const int Victim=StopLeft>0 ? Stopped : -1;
    bool Dead=Phase==EPlay::Inbound;
    float Dt=Delta;
    V2 TrafficStart[MaxPlayers];
    for (int I : Players()) TrafficStart[I]=A[I].P;
    ON_SCOPE_EXIT
    {
        if ((Dead || Phase!=EPlay::Inbound))
            ResolveTraffic(*this,TrafficStart,Dead ? Delta : Dt,Counter,Victim);
    };
    if(StopLeft>0)
    {
        // Only the side that lost the ball can retreat during recovery.
        if (StopTrack.Secured && StopTrack.Pause<=0)
            for (int J:Opponents(Owner))
            {
                auto& Q=A[J];
                if (!Q.Free() || !Q.FinishClip.IsNone() || J==Stopped) continue;
                if (ContinueRun(J,Delta)) continue;
                const V2 Home=(Rim(Team)-Q.P).GetSafeNormal();
                const bool Bot=(LocalTeams || Basics) ? Cpu[J] : J!=Selected;
                const V2 Direction=Bot ? Home : LocalTeams ? Script[J].Move : Input.Move;
                if ((Direction|Home)<=0 || V2::Distance(Q.P,Rim(Team))<=T.Defense.HelpDepthM) continue;
                const double Pace=Speed(J);
                Q.Velocity=Motor(J,Q.Velocity,Direction.GetClampedToMaxSize(1)*Pace,Delta).GetClampedToMaxSize(Pace);
                if ((Q.Velocity|Home)>0) MoveBy(J,Q.Velocity*Delta,Pace*Delta);
            }
        AdvanceStop(Delta);
        return;
    }
    if (PosterLocked && DunkTrack()) PosterAge=1.2f;
    if (PosterAge>0 || PosterLocked || (PosterDefender>=0 && A[PosterDefender].Down))
        PosterElapsed+=Delta;
    Dec(PosterAge, Delta);
    if (!PosterLocked && !PosterAge && PosterDefender>=0 && !A[PosterDefender].Down) PosterVariant=-1;
    for (float &Wait : ScreenWait)
        Dec(Wait, Delta);
    for (float *V : {&Flash, &Shake, &Pop, &Notice, &TickCue, &RejectTime, &After})
        Dec(*V, Delta);
    for (auto &P : ActiveAthletes())
    {
        Dec(P.Sparks, Delta);
        Dec(P.PassHandS,Delta);
        Dec(P.PoseTime, Delta);
        Dec(P.Landing, Delta);
    }
    Dt = Basics ? Delta : Delta - (1 - T.Dilation) * FMath::Min(Delta, Freeze);
    if(Ultimate && Caller>=0)
    {
        auto& D=Data[Caller];
        float Slow=(D.CinemaSlowAtS>0?D.CinemaSlowAtS:D.UltimateCatchS)+(Duration-D.UltimateFlightS);
        if(Elapsed>=Slow && Elapsed<Slow+D.CinemaSlowWallS*D.CinemaRate) Dt*=D.CinemaRate;
    }
    Dec(Freeze, Delta);
    Dec(Repair,Delta);
    if (!Repair) BrokenEnd=-1;
    if(Victims)
    {
        // Only the receiving pair can extend the dead-ball recovery clock.
        bool Waiting=(Victims & TeamMask(Team))!=0;
        float Recovery=Dead ? (Waiting ? Delta : FMath::Min(Delta,CrewTime)) : Dt;
        for(int J=0;J<PlayerCount();++J) if(Victims&(1<<J))
        {
            Dec(A[J].Down,Recovery);
            if (!A[J].Down) A[J].Fallen=0;
            if(!A[J].Down && !A[J].Lock) Victims&=~(1<<J);
        }
        if(!Victims){Grace=1; TracePlay(TEXT("upright"),Owner);}
    }
    else if(!Dead) Dec(Grace,Dt);
    Dec(CrewTime,Delta);
    if (Dead)
    {
        // InboundMotion holds recovering athletes. Keep their feet on the
        // authored path until they can walk back into formation.
        if (const auto* Track=DunkTrack(); Track && Resetting && ScoredReset)
        {
            auto Follow=[&](int I,double At,bool Block)
            {
                const V2 Feet(Track->World(DunkStart,DunkDir,A[I].ForwardRig,At,Block));
                const V2 Offset=Feet-A[I].P;
                MoveBy(I,Offset,Offset.Size());
            };
            if (A[DunkActor].Landing) Follow(DunkActor,Track->Land-A[DunkActor].Landing,false);
            if (PosterDunker==DunkActor && PosterSlamAt>0 && A[PosterDefender].Down)
                Follow(PosterDefender,Track->Contact+PosterElapsed-PosterSlamAt,true);
        }
        Travel(Delta,&Input);
        return;
    }
    Plugins.Each([&](FMatchPlugin& Plugin) { Plugin.Tick(*this,Dt); });
    if(Harness)
    {
        for(int I=0;I<PlayerCount();++I)
        {
            if(Audit.Tracking) Audit.CheckPosition(*this,I);
            Audit.Expected[I]=A[I].P;
            ++Audit.LiveSteps;
        }
        Audit.Tracking=true;
    }
    ON_SCOPE_EXIT {
        RefreshDefense(Dt);
        DefensiveContact::Tick(*this,Dt);
        if(Audit.Tracking)
            for(int I=0;I<PlayerCount();++I) Audit.CheckPosition(*this,I);
    };
    Dec(Clock, Dt);
    if (BackcourtLeft>=0)
    {
        if (Phase==EPlay::Shot || Phase==EPlay::Dunk ||
            (Phase==EPlay::Carry && InFrontcourt(A[Owner].P))) BackcourtLeft=-1;
        else Dec(BackcourtLeft,Dt);
    }
    bool Flight = Phase == EPlay::Shot || Phase == EPlay::Dunk;
    if (!Time)
    {
        if (!Flight && Phase!=EPlay::Tell)
            Horn();
        else
        {
            // Continue jumps already in progress. No fresh actions after the horn.
            for (auto &P : ActiveAthletes())
                if (P.Air > 0 && P.FinishClip.IsNone())
                {
                    MoveBy(int(&P-A),P.Stride*Dt,AirSpeed(P)*Dt);
                    P.Air = P.Air + Dt >= AirTime(P) ? 0 : P.Air + Dt;
                }
            Travel(Dt);
        }
        return;
    }
    if (ShotClockExpired()) return;
    // The first crossing releases the whole possession, including a return pass.
    if (MadeBackcourt && (Live-ControlAt>=3.f || Ball.X*Rim(Team).X>=0))
        MadeBackcourt=false;
    // One first-use guarantee per athlete, even when the team has no scoring plays.
    if (EarnedSpecials() && ChargeRules().FirstTrioByS>0 && Live>=ChargeRules().FirstTrioByS)
        for (int I:Players())
            if (!Economy.Uses[I] && !CanAfford(I))
                Earn(I,FirstTrioCredit);
    for (int I:Players())
        UltimateWaitAt[I]=!CanAfford(I) ? -1.f : UltimateWaitAt[I]<0 ? Live : UltimateWaitAt[I];
    if (Basics && Selected >= 0)
        Input = Script[Selected];
    if (!LocalTeams && Selected>=0 && LateActions[Selected].Buffered)
    {
        Input=LateActions[Selected].Edge;
        LateActions[Selected]={};
    }
    if (Input.Pass && Human >= 0 && Human != Team)
    {
        Selected=SwitchChoice(Selected,Input.Move);
        Input.Pass = false;
    }
    if(Flight && Ultimate)
    {
        for(int J=0;J<PlayerCount();++J)
        {
            auto& Q=A[J];
            if (Phase==EPlay::Dunk && Data[Owner].UltimatePrimary=="ProtectedDunk" && A[Owner].TargetMark==J) continue;
            if (!Q.FinishClip.IsNone()) continue;
            if (Q.Air && J!=Owner)
            {
                if (Phase==EPlay::Dunk && Q.NormalJump && TeamOf(J)!=Team && !Q.RearClaw && (UltimateReached&(1<<J)))
                {
                    // Keep the jump on the same slowed clock as the special.
                    // Reach the descending side of the leap at the slam.
                    const float Left=FMath::Max(Dt,Duration-Elapsed);
                    const float End=T.Jump*.72f;
                    const float Step=FMath::Min(Dt,Left);
                    Q.Air+=FMath::Max(0.f,End-Q.Air)*Step/Left;
                    MoveBy(J,Q.Stride*Step,AirSpeed(Q)*Step);
                }
                else Act(J,{},Dt);
                continue;
            }
            if (ContinueRun(J,Dt)) continue;
            if (AdvanceBite(J,Dt,{})) continue;
            Dec(Q.Lock,Dt);
            Dec(Q.Stun,Dt);
            if(J==Owner || J==Caller || Q.Down || Q.Lock || Q.Stun) continue;
            // A committed spectacle cannot be blocked, but the floor stays live.
            const double Pace=Speed(J);
            FCommands C=LocalTeams && !Cpu[J] ? Script[J] : J==Selected ? Input : Steer(J,Dt);
            if (Phase==EPlay::Dunk && TeamOf(J)!=Team && !HumanControlled(J))
            {
                // ProtectDunk selects the chaser without a new ObserveCourt.
                CommitSprint(J,C,Dt,J);
                Q.Sprinting=false;
                if (C.Turbo && Q.Free() && !C.Jump && !C.Palm && !C.Move.IsNearlyZero())
                {
                    // The last defender still pays for the turn, fuel and
                    // acceleration on the same clock as the locked finish.
                    Q.Palm=Q.Plant=Q.Stance=0;
                    Q.Brace=false;
                    Turn(Q,Q.P+C.Move,Dt,J);
                    Act(J,C,Dt);
                    continue;
                }
            }
            if (Phase==EPlay::Dunk && TeamOf(J)!=Team && C.Jump && Q.Free() &&
                !Q.Landing && !PosterLocked && V2::Distance(Q.P,Rim(Team))<=PosterReachM+.85)
            {
                RiseAgainstDunk(*this,J,Dt);
                continue;
            }
            if (TeamOf(J)!=Team && C.Palm && Q.Free())
            {
                Q.Palm=T.PalmTime;
                Q.Face=(A[Owner].P-Q.P).GetSafeNormal();
            }
            else Dec(Q.Palm,Dt);
            const V2 Direction=C.Move;
            const double Cap=FMath::Max(Pace,FMath::Min(Speed(J,true),Q.Velocity.Size()));
            Q.Velocity=Motor(J,Q.Velocity,Direction.GetClampedToMaxSize(1)*Pace,Dt).GetClampedToMaxSize(Cap);
            MoveBy(J,Q.Velocity*Dt,Cap*Dt);
        }
        Travel(Dt);
        return;
    }
    if (Flight || Phase == EPlay::Tell || A[Owner].Hold)
        Attempt += Dt;
    else
        Attempt = 0;
    for (float &V : TeamReach)
        Dec(V, Dt);
    TrackContainment(Dt);
    UpdateTrap(Dt);
    FCommands Cmd[MaxPlayers];
    for (int I = 0; I<PlayerCount(); I++)
    {
        auto &P = A[I];
        P.Stationary=P.Velocity.Size()<.1 && P.Free()?P.Stationary+Dt:0;
        if (Data[I].UltimatePrimary=="CageStrip")
            P.Pinch=TeamOf(I)!=Team && (Phase==EPlay::Carry || Phase==EPlay::Tell) &&
                !A[Owner].Hold && !A[Owner].Lay && P.Free() && Facing(P,A[Owner].P) &&
                V2::Distance(P.P,A[Owner].P)<=Data[I].UltimateRangeM ? P.Pinch+Dt : 0;
        for(float* Timer:{&P.StepBonusS,&P.Buff}) Dec(*Timer,Dt);
        UpdateScreen(I,Dt);
        P.Prev = P.P;
        if (P.Lock && P.PoseTime>0 && T.FumbleClips.Contains(P.Pose))
        {
            const auto* Branch=T.HandleBranches.Find(P.Pose);
            if (ensureMsgf(Branch,TEXT("Missing fumble motion %s actor=%d"),*P.Pose.ToString(),I))
            {
                const float Age=Branch->DurationS-P.Lock;
                BranchTravel(I,*Branch,Age,Age+Dt);
            }
            else P.PoseTime=0; // Still serve the lock and resolve the live loose ball.
        }
        for (float *V : {&P.Palm, &P.Call, &P.CallWait, &P.Cool, &P.RouteTime})
            Dec(*V, Dt);
        for (float *V :
             {&P.Immune, &P.Shield, &P.Whiff, &P.Stun, &P.Exposed, &P.Retreat, &P.Cut})
            Dec(*V, Dt);
        if (P.Bite.Clip.IsNone()) Dec(P.Lock,Dt);
        Dec(P.Bowl.SlowLeft,Dt);
        if (!P.Stun) P.Bowl.StumbleSpan=P.Bowl.PushLeft=0;
        if(Passives && Data[I].SkillKit()=="Skill_Fault_Line")
        {
            P.Near=I==Owner && Phase==EPlay::Carry && Dist(P.P,A[NearestOpponent(I)].P)<=1.5?P.Near+Dt:0;
            if(P.Near>=1) P.Buff=2;
        }
        if(TeamOf(I)!=Team && Phase==EPlay::Carry)
        {
            if(Passives && Data[I].SkillKit()=="Skill_Hex_Lock" && !P.Passive && Dist(P.P,A[Owner].P)<=1)
            {Spend(Owner,15);P.Passive=true;}
            float Y=A[Owner].Velocity.Y;
            if(Passives && Data[I].SkillKit()=="Skill_Eclipse" && Dist(P.P,A[Owner].P)<=3 && FMath::Abs(Y)>.01)
            {if(Y*P.PriorSide<0) P.Buff=2; P.PriorSide=Y;}
        }
        P.Caught += Dt;
        if (!ExhaustedAtStart[I] && !P.TurboExhausted())
        {
            Dec(P.Rest,Dt);
            RecoverTurbo(P,Dt);
        }
        if (P.Contact >= 0 && V2::Distance(P.P, A[P.Contact].P) > T.Separate)
            P.Contact = -1;
    }
    ObserveCourt(Dt);
    const FLatePress Press(*this);
    // A skipped turn, action override or lost possession drops steering aim.
    int NextAimOwner=-1;
    for(int I=0;I<PlayerCount();++I)
    {
        auto& P=A[I];
        // Down skips Act and therefore ContinueRun. Do not replay the exit
        // tangent when this player gets back up.
        if (P.Down>0 && (P.SpinFollow || P.HookCarryS>0))
        {
            P.SpinFollow=false;
            P.HookCarryS=0;
            P.Velocity={};
        }
        if(P.Down>0){Cmd[I]={};P.Brace=false;CommitSprint(I,Cmd[I],Dt);continue;}
        Cmd[I] = (Basics || LocalTeams) ? (Cpu[I] ? Steer(I, Dt) : Script[I]) : I == Selected ? Input : Steer(I, Dt);
        Press.Apply(*this,I,Cmd[I]);
        // AI defenders play a handler's dribble move with human-like imperfection (DribbleRead.h).
        if ((Basics || LocalTeams) ? Cpu[I] : I != Selected)
            DribbleRead::Guard(*this, I, Cmd[I], Dt);
        if (Basics && TeamOf(I) != Team)
            Cmd[I].Pass = false;
        if (LocalTeams && LateActions[I].Buffered)
        {
            if (!Cpu[I]) Cmd[I]=LateActions[I].Edge;
            LateActions[I]={};
        }
        // A cancelled crossover has spent the dribble. Preserve pass aim
        // and shot edges, but never replay movement or a second skill.
        if (P.CrossShot.Released && !P.CrossShot.Side && I==Owner && Phase==EPlay::Carry)
        {
            const auto InputEdge=Cmd[I];
            Cmd[I]={};
            if (InputEdge.Pass)
            {
                Cmd[I].Pass=true;
                Cmd[I].Move=InputEdge.Move;
                Cmd[I].PassTarget=InputEdge.PassTarget;
                Cmd[I].Lob=InputEdge.Lob;
                Cmd[I].OopHeld=InputEdge.OopHeld;
                Cmd[I].PlainLob=InputEdge.PlainLob;
            }
            else
            {
                if (InputEdge.Shoot || InputEdge.ShootHeld) Cmd[I].Move=InputEdge.Move;
                Cmd[I].Shoot=InputEdge.Shoot;
                Cmd[I].ShootHeld=InputEdge.ShootHeld;
                Cmd[I].Release=InputEdge.Release;
            }
        }
        CommitSprint(I,Cmd[I],Dt,Press.Point);
        // The dribble read judges every defender by the stick and turbo it was given, before
        // lockdown or stickiness assists the movement (DribbleRead.h).
        P.ReadMove=Cmd[I].Move;
        P.ReadTurbo=Cmd[I].Turbo && !Cmd[I].Move.IsNearlyZero();
        if (Cmd[I].CallScreen && Phase==EPlay::Carry && I==Owner &&
            ((LocalTeams || Basics) ? !Cpu[I] : I==Selected) && P.Free() && !P.CallWait &&
            !Cmd[I].Pass && !Cmd[I].Shoot && !Cmd[I].Ultimate)
        {
            P.Call=T.Partner.CallS;
            P.CallWait=T.Partner.CallCooldownS;
            HoopsAI::CallPick(*this,Cmd[I].Move);
            OnScreenCall.Broadcast(I);
        }
        if (I==Owner && ThreatState.Move!=TripleThreat::EMove::None)
            TripleThreat::Resolve(*this,I,Cmd[I],Dt);
        P.Bowl.TurboHeld=Cmd[I].Turbo;
        P.Bowl.GoUnder=Cmd[I].GoUnder;
        P.Bowl.ScreenCalled=Cmd[I].ScreenCalled;
        if (OffCourt(I) || Runout[I].Kind==FRunout::Return ||
            (Runout[I].Kind==FRunout::Finish && Phase!=EPlay::Dunk))
        {
            Cmd[I]={};
            P.Palm=P.Plant=P.Stance=0;
            P.Brace=false;
            continue;
        }
        AssistLockdown(I,Cmd[I],(Basics || LocalTeams) ? !Cpu[I] : I==Selected);
        if (!Runout[I].Inward.IsNearlyZero())
            Cmd[I].Move=HoopsAI::ReentryLane(*this,I,Cmd[I].Move);
        if (Phase==EPlay::Carry && I==Owner) ReadCarryTurn(I,Cmd[I],Dt);
        if (Phase==EPlay::Carry && I==Owner && HumanControlled(I)) Cmd[I].ShotAxis=P.Face;
        // Resolve body facing once after receiving the same stick, pressure
        // and stance decisions that the feet will use in Act.
        if (!P.Down && !P.Reach && !P.Air && !P.Lock && !P.CrossAge && P.Link.Clip.IsNone())
        {
            V2 Aim = P.Sealed && P.Rival >= 0 ? P.P + (P.P - A[P.Rival].P)
                     : Flight                                          ? Ball
                     : TeamOf(I) == Team                                 ? Rim(Team)
                     : Phase == EPlay::Pass || Phase == EPlay::Loose ? Ball
                                                                     : A[Owner].P;
            Aim=MovementLook(I,Cmd[I],Aim,&NextAimOwner);
            if (Phase==EPlay::Carry && I!=Owner && P.Route==ERoute::PostSeal && P.RouteTime>0)
                Aim=A[Owner].P;
            // A pending feed changes only the aim for the ordinary rate-limited turn.
            if (Phase==EPlay::Carry && I==Owner && !P.Sealed && P.Free() &&
                Plans[I].Id==Id && Plans[I].Owner==I && Plans[I].Phase==Phase &&
                !Plans[I].FeedFacing.IsNearlyZero() && ((Basics || LocalTeams) ? Cpu[I] : I!=Selected))
                Aim=P.P+Plans[I].FeedFacing;
            if (Alley.Valid() && I==Passer && P.PoseTime) Aim=A[Owner].P;
            else if (!Alley.Valid() && P.PoseTime>0 && !P.Hold &&
                     (P.Pose=="Pass_Chest" || P.Pose=="Pass_Bounce" || P.Pose=="Pass_Lob"))
                Aim=P.P; // Hold release heading until the throw follow-through ends.
            if (Phase==EPlay::Carry && P.Route==ERoute::Help && !Cmd[I].Stance && Audit.Help.Helper==I &&
                Audit.Help.Handler==Owner && Audit.Help.Id==Id &&
                V2::Distance(P.P,Plans[I].Target)>T.Defense.MinCushionM)
                Aim=Plans[I].Target;
            if (P.Post.PivotOut)
            {
                const auto& Move=P.GuardState.Reaction;
                const auto& PostCmd=Cmd[I];
                P.Post.PivotOut=I==Owner && Phase==EPlay::Carry && P.Free() && !P.Stun &&
                    !P.Committed && !P.DeadDribble && !P.Post.Active && !Move.Clip.IsNone();
                // A new action keeps its normal aim even if the old pressure
                // clip is still present. A rejected input cannot force a snap.
                if (P.Post.PivotOut && !PostCmd.Post && !PostCmd.Shoot && !PostCmd.Pass &&
                    !PostCmd.Jump && !PostCmd.Ultimate &&
                    !PostCmd.Pick && !PostCmd.Spin && PostCmd.Flick.Size()<T.InputMin)
                {
                    // Travel stays in the selected lane. On a square reversal
                    // use the actual exit shoulder, then follow the short arc.
                    V2 Look=Move.Axis;
                    if ((P.Face|Look)<0 && FMath::Abs(P.Face^Look)<UE_KINDA_SMALL_NUMBER)
                    {
                        const auto& R=DefenseRules;
                        const bool Left=Move.Clip==R.Redirect_L || Move.Clip==R.Redirect_L_Drive;
                        const bool Right=Move.Clip==R.Redirect_R || Move.Clip==R.Redirect_R_Probe;
                        Look=V2(-Look.Y,Look.X)*((Left || (!Right && P.Left)) ? -1. : 1.);
                    }
                    Aim=P.P+Look;
                }
            }
            // Present the incoming shoulder as the return moves inward.
            // Change the actual rate-limited body aim, never the gate basis.
            if (I==Owner && Phase==EPlay::Carry && Stroke.I==I && Stroke.Requested &&
                Stroke.Phase<.36 && Stroke.T<.18 && P.ScoreStyle==EScoreStyle::SpinLayup &&
                P.Lay && !P.Stun && !P.Sealed && !P.Brace && !P.Landing && Height(I)<=UE_KINDA_SMALL_NUMBER)
            {
                const double sign=Stroke.Left ? -1. : 1.;
                const V2 side=V2(-P.Face.Y,P.Face.X)*sign;
                const double inward=(P.Velocity-Stroke.V)|side;
                const double load=FMath::SmoothStep(0.,2.,inward);
                const double pulse=FMath::Sin(PI*Stroke.T/.18);
                if (load>0) Aim=P.P+(Aim-P.P).GetRotated(-sign*.5*load*pulse*pulse);
            }
            if (!P.Post.Active) Turn(P,Aim,Dt,I);
        }
        const auto &C = Cmd[I];
        if (EarnedSpecials() && I!=Owner && (Phase==EPlay::Carry || Phase==EPlay::Pass) &&
            !P.Down && !C.Move.IsNearlyZero())
            Economy.OffBallM[I]+=P.Velocity.Size()*Dt;
        // Read the visible gather before either side acts on the release tick.
        // Raise the hand only. Leave steering, jumping and steals to the player.
        const auto& Shooter=A[Owner];
        const bool AutoHand=TeamSize==3 && Phase==EPlay::Carry && TeamOf(I)!=Team &&
            HumanControlled(I) && !C.Jump && !C.Reach && !C.Ultimate &&
            !P.Stun && !P.Broken && !P.Landing && !P.Sealed && !P.Whiff &&
            (Shooter.Hold || Shooter.Lay || Shooter.Post.Hook || Shooter.Committed) &&
            V2::Distance(P.P,Shooter.P)<=T.HandRange && CanSeeShooter(P);
        P.Palm = (C.Palm || AutoHand) && TeamOf(I) != Team && P.Free() ? T.PalmTime : TrioSkills::HighHands(*this,I);
        P.Brace = C.Stance;
        P.Stance = C.Stance ? P.Stance + Dt : 0;
        if (!C.Stance)
            P.Plant = 0;
        if (TeamOf(I) == Team || !P.Free() || !Facing(P, Flight ? Origin : A[Owner].P) ||
            C.Move.Size() * Speed(I,C.Turbo) >
                T.PlantSpeed ||
            C.Jump || C.Reach)
            P.Plant = 0;
    }
    TurboAimOwner=NextAimOwner;
    if (CanJumpPass(Owner) && ((Basics || LocalTeams) ? Cpu[Owner] : Owner!=Selected))
    {
        const int OutletIndex=HoopsAI::JumpPassTarget(*this,Owner);
        Cmd[Owner].Pass=IsTeammate(Owner,OutletIndex);
        Cmd[Owner].PassTarget=OutletIndex;
    }
    RefreshDefense(0);
    if(Harness) Audit.Drive(*this,Owner,Cmd[Owner],Dt);
    if(Harness) Audit.Legality(*this,Dt);
    // A real gather becomes targetable on the commitment tick, before a poke.
    if (Phase == EPlay::Carry && A[Owner].Hold && A[Owner].Hold + Dt >= T.ReadTime - .0001f &&
        !A[Owner].Committed)
    {
        CommitGather(Owner);
    }
    if (EarnedSpecials()) ChargeTrioPlay();
    // Record gameplay availability independently of the policy's first safe decision.
    if (Harness)
        for (auto& ChargeEvent : Audit.Charges)
            if (ChargeEvent.Fire<0 && ChargeEvent.FirstLegal<0 && CanUltimate(ChargeEvent.Actor,{}))
                ChargeEvent.FirstLegal=Live;
    // Snapshot decisions before resolving either team. A successful answer consumes the frame.
    bool Done[MaxPlayers]{};
    Plugins.Each([&](FMatchPlugin& Plugin) { Plugin.Control(*this,Cmd,Done,Dt); });
    if (Phase==EPlay::Shot && Done[Owner]) return;
    auto Order=ActionOrder(true);
    // For simultaneous automatic counters give a first use priority over a refill.
    // Retain the normal ordering for equal claims and explicit button presses.
    if (EarnedSpecials())
    {
        bool Explicit=false;
        for (int I:Opponents(Owner)) Explicit|=Cmd[I].Ultimate && (LocalTeams ? !Cpu[I] : I==Selected);
        if (!Explicit)
            for (int J=2;J<=TeamSize;++J)
                for (int N=J;N>1 && !Economy.Uses[Order[N]] && Economy.Uses[Order[N-1]];--N)
                    Swap(Order[N],Order[N-1]);
    }
    for (int I : Order)
    {
        if (Done[I]) continue;
        const bool Computer=!HumanControlled(I);
        // Earned charges and planned counters can bypass the card's Auto
        // setting. Only a real button press may spend on this defense.
        if (RequiresDefensiveUltPress(I))
        {
            if (Computer) Cmd[I].Ultimate=false;
            if (!Cmd[I].Ultimate) continue;
        }
        if (A[I].DirectionLocked) continue;
        const bool Requested=Cmd[I].Ultimate;
        const auto& Plan=Plans[I];
        const bool ReadPress=Computer && !EarnedSpecials() && Plan.ActivateOnRead &&
            Plan.Id==Id && Plan.Owner==Owner && Plan.Phase==Phase && Plan.Selected==Selected;
        if (!Requested && !AutoUltimate(I) && !(Computer && EarnedSpecials()) && !ReadPress) continue;
        // A denied edge must not suspend an ongoing reach, jump or windup.
        const V2 Aim=ReadPress && !Requested ? (TeamOf(I)==Team ? (Rim(Team)-A[I].P).GetSafeNormal() : V2{}) : Cmd[I].Move;
        if (!Commit(I, Aim))
        {
            if (!Requested) continue;
            Reject(I, UltHint(I));
            Cmd[I].Ultimate = false;
            Done[I] = A[I].Free();
            continue;
        }
        Done[I] = true;
        if (LegendaryFrozen() || StopLeft>0 || Phase == EPlay::Carry)
        {
            if (Harness) Audit.ResolveUltimateWindows(*this);
            return;
        }
    }
    if (Harness) Audit.ResolveUltimateWindows(*this);
    int Before = Id;
    for (int I : ActionOrder(false))
    {
        if (A[I].Retreat) Cmd[I].Reach=false;
        if (TeamOf(I)!=Team && (Trap.Handler>=0 || (I!=Selected && TeamReach[TeamOf(I)])))
        {
            // One staggered helper reach per trap. Never replace a player's
            // other action or give the AI an automatic poke outside the trap.
            auto& C=Cmd[I];
            const bool Ready=Trap.Handler>=0 && Trap.Helper<0 && !A[I].Retreat && A[I].Free() &&
                !C.Jump && !C.Ultimate && TrapContact(I);
            if (TeamReach[TeamOf(I)])
            {
                C.Reach=Ready && (HumanControlled(I) ? C.Reach : Z<.85f);
            }
            else if (Ready && !HumanControlled(I) && Z<.85f && !CanPoke(I,A[Owner].P,T.Poke))
                C.Reach=true;
        }
        // In a close finish, stagger attempts across the pair. A missed
        // lunge keeps that player recovering while the partner can swipe.
        const bool PressSwipe=Containment.Includes(I) && !HumanControlled(I) &&
            FLatePress::Urgent(*this) && Containment.Handler==Owner;
        if (!Done[I] && Containment.Includes(I) && Containment.Age>=Containment.Next &&
            Containment.Handler==Owner && A[I].Free() && !A[I].Retreat && !A[I].Whiff && !A[I].Broken &&
            !Cmd[I].Jump && !Cmd[I].Ultimate && (!HumanControlled(I) || Cmd[I].Reach) &&
                TrapPair(Containment.First,Containment.Second) &&
            V2::Distance(A[I].P,A[Owner].P)<=T.StealRange &&
            (PressSwipe || Containment.Age>=1.5f || (Dribbling && Z<.85f) ||
             (A[Owner].Post.Backing() && A[Owner].Post.Impact()>.35f && Containment.Age>=.65f)))
        {
            Cmd[I].Reach=Cmd[I].PressureReach=true;
            Containment.Next=Containment.Age+(PressSwipe ? .30f : .5f);
        }
        if(A[I].Down>0 && (Cmd[I].Jump || Cmd[I].Shoot || Cmd[I].Ultimate || Cmd[I].Reach || Cmd[I].Pass ||
            !Cmd[I].Move.IsNearlyZero())) ++Violations;
        // Travel owns the bound receiver's cut. Ordinary off-ball steering
        // can otherwise run her back out to the wing on the same tick.
        const bool CuttingForLob=Phase==EPlay::Tell && I==RelayReceiver &&
            (Data[Owner].UltimatePrimary=="BlindGlassLob" || Data[Owner].UltimatePrimary=="SplitLaser");
        if (CuttingForLob) A[I].Velocity={};
        else if (!Done[I]) Act(I, Cmd[I], Dt);
        if (Phase == EPlay::Inbound || Id != Before)
            return;
        auto &P = A[I];
        if (P.Brace && TeamOf(I) != Team && P.Free() && P.Velocity.Size() <= T.PlantSpeed &&
            Facing(P, Flight ? Origin : A[Owner].P))
        {
            P.Plant += Dt;
            if(Data[I].MovePlantS>0 && P.Plant>=Data[I].MovePlantS) P.Plant=FMath::Max(P.Plant,T.PlantTime);
        }
    }
    DribbleRead::TrackEarned(*this);
    Travel(Dt, &Input);
}

bool FMatch::LowReach(int I,bool Left,double vz,double load) const
{
    const auto& P=A[I];
    const double H=CourtHeight::Metres(Data[I].CourtInches());
    const V2 side=V2(-P.Face.Y,P.Face.X)*(Left?-1.:1.);
    const double y=(Ball-P.P)|side;
    const double ahead=(Ball-P.P)|P.Face;
    const double forwardLean=.10+.05*FMath::SmoothStep(.24*H,.40*H,ahead);
    const double x=ahead-forwardLean*H*load;
    // Lean laterally only over the receiving side, without changing arm length.
    const double lean=.045*H*load*FMath::SmoothStep(.245*H,.36*H,y);
    const double dy=y-.102*H-.045-lean;
    const double dz=Z+.16-(.81-.135*load)*H;
    const double reach=FMath::Sqrt(x*x+dy*dy+dz*dz);
    return H>0 && P.Air<=0 && !P.Landing && !P.Sealed && !P.Brace && Height(I)<=UE_KINDA_SMALL_NUMBER &&
        y>.135 && (x>-.10 || (y>.102*H+.135 && x>-.18*H)) && vz>0 && vz<5.0 && reach<.94*.332*H && reach>.14*H;
}
bool FMatch::StrokeStep(float Dt)
{
    auto& S=Split;
    auto& P=A[Owner];
    const bool stepping=P.Hold && P.Finish==EFinish::StepBack;
    if (P.Down || P.Stun || P.Lay || (P.Hold && !stepping) || (P.DeadDribble && !stepping) || P.Throw.Left ||
        P.Post.Active || !P.Link.Clip.IsNone() || (P.CrossAge && HandleRhythm::Find(P.MoveClip)!=HandleRhythm::Find("OB_Between_L")))
    {
        S={}; return false;
    }
    const V2 Across=V2(-P.Face.Y,P.Face.X)*(S.Left?-1.:1.);
    auto& B=DribbleBeat;

    const double H=CourtHeight::Metres(Data[Owner].CourtInches());
    const double R=.01*CarryBounce::RadiusCm;
    const double G=9.81;
    const double prep=1.40*S.Rise, down=1.38*S.Drop;
    const double endZ=.375*H;
    const double releaseV=(R-endZ)/down+.5*G*down;
    const double rebound=.77*(G*down-releaseV);
    S.Started+=Dt;
    auto available=[&](bool receive,double vz) {
        return LowReach(Owner,receive?!S.Left:S.Left,vz,FMath::SmoothStep(0.,prep,(S.Started+FreeBeat.T*.25)*1.4));
    };
    // A missed return is a self-loss. There was no new touch at the apex.
    // The offensive clip may already be a StepBack. Attribute the loss to the split.
    auto miss=[&](V2 horizontal,double vertical)
    {
        const FName clip(*FString::Printf(TEXT("OB_Between_%s%s"),
            S.Left ? TEXT("R") : TEXT("L"),P.Repeat ? TEXT("_Repeat") : TEXT("")));
        P.Cancel();
        P.DeadDribble=false;
        P.StepBonusS=0;
        P.LastCross=-100;
        ++P.SelfLosses;
        Split={};
        FreeBeat={};
        PalmOwner=-1;
        Dribbling=false;
        DribbleBeat={};
        HandleBeat={};
        ShieldBounce={};
        CarryTurn={};
        GatheringLoose=false;
        BeginLoose(Owner,false);
        LooseMove=clip;
        LooseRace::ContinueFlight(*this,FVector(horizontal,vertical));
        P.LastFumble={P.SelfLosses,Owner,clip,FVector(Origin,Z),Spill.Velocity,Goal,Ball};
        Event(TEXT("FUMBLE"),Owner);
        if (Time<=0) Horn();
    };
    // Only the authored flat between the two jumps is spendable. Leave
    // one full receiving beat for the plant before shooting ascent.
    auto fits=[&](double remaining)
    {
        if (!stepping) return true;
        const auto* d=T.StepBacks.Find(P.MoveClip);
        if (!d) return true;
        const double frame=d->AuthoredAge(d->DurationS)/(d->Root.Num()-1);
        const double offset=d->LandS-d->AuthoredAge(d->LandS);
        const double landing=P.Hold+remaining+(d->LandS-d->HopStartS);
        for (int j=1;j<d->Root.Num();++j)
        {
            const double age=j*frame+offset;
            if (age>d->LandS+UE_KINDA_SMALL_NUMBER && d->Root[j].Z>UE_KINDA_SMALL_NUMBER)
                return landing+S.Rise<=age-frame+UE_KINDA_SMALL_NUMBER;
        }
        return false;
    };
    if (S.Stage==1)
    {
        Dribbling=true;
        auto& F=FreeBeat;
        F.T+=Dt;
        double incoming;
        B.AdvanceAtRate(Dt,B.Hz,S.Left,P.Left);
        // Already rising at acquisition: keep the ordinary vertical clock
        // through the receiving window. Carry horizontal momentum independently.
        if(F.Rising)
        {
            const double prior=Z;
            Ball=F.Origin+F.V*F.T;
            const double palm=116-23*B.Push();
            Z=.01*B.Center({36,36,palm},{-36,36,palm}).Z;
            incoming=(Z-prior)/Dt;
        }
        else incoming=F.Sample(Ball,Z);
        // A first grip needs a complete inward push and a real floor
        // crossing. Never abandon an attached ball partway through the push.
        if (!fits(prep+down))
        {
            miss(F.Rising || F.T<=F.Floor ? F.V : F.V*.90,incoming);
            return true;
        }
        if(F.T>F.Floor && available(false,incoming))
        {
            S.V=F.V*(F.Rising?1.:.90); F={}; PalmOwner=-1;
            S.Stage=2; S.Contact=Ball;
            S.Gap=(Ball-P.P).Size(); S.Side=(Ball-P.P)|Across;
            S.ContactZ=Z; S.IncomingZ=incoming;
        }
        else if(F.T>F.Floor && incoming<=0) miss(F.Rising ? F.V : F.V*.90,incoming);
        return true;
    }
    if(S.Stage==5)
    {
        Dribbling=true;
        B={.5f,!S.Left,!S.Left};
        S.Vz+=Dt;
        const double u=FMath::Min(1.,S.Vz/S.Rise), blend=u*u*(3-2*u), a=S.Rise*u*(1-u)*(1-u);
        // The retreat request already exists at receipt, before Hold
        // starts. Draw into the actual held socket over the receiving beat.
        const bool gather=stepping || P.RetreatHeld;
        const V2 socket=P.P+P.Face*.36-Across*(gather?.31:.36);
        Ball=S.Contact+(socket-S.Contact)*blend+S.Exit*a;
        const double held=gather ? 1.18+Height(Owner) :
            .01*(116-23*B.Push()-CarryBounce::RadiusCm);
        Z=S.ContactZ+(held-S.ContactZ)*blend+S.IncomingZ*a;
        return true;
    }
    Dribbling=P.Free();
    S.Age+=Dt; B.Hz=0;
    const V2 release=P.P+P.Face*(.15*H)+Across*(.16*H);
    // The last sampled stride velocity no longer carries the planted body.
    double support=FMath::Min(1.,double(P.Extra)/(2*down));
    if(P.CrossAge)
    {
        const double remaining=FMath::Max(0.f,MoveTiming(P.MoveClip).BreakResolveS-P.CrossAge);
        const double stride=P.Read.Won ? T.BonusStepS : 0.;
        support=FMath::Min(1.,(remaining+stride)/(2*down));
    }
    const V2 velocity=P.Velocity*support-Across*(.30*H/(2*down));
    if(S.Stage==2)
    {
        const double u=S.Age/prep;
        if(u<1)
        {
            const double blend=u*u*(3-2*u),a=prep*u*(1-u)*(1-u),b=prep*u*u*(u-1);
            B.Phase=.36f+.28f*u;
            Ball=S.Contact+(release-S.Contact)*blend+S.V*a+(velocity-P.Velocity)*b;
            Z=S.ContactZ+(endZ-S.ContactZ)*blend+S.IncomingZ*a+releaseV*b;
            return true;
        }
        S.Stage=3;
        S.Launch=release-(P.P-P.Prev)*((S.Age-prep)/Dt);
        S.Exit=velocity; B.To=!S.Left;
    }
    double t=S.Age-prep;
    Ball=S.Launch+S.Exit*t;
    if(t<down)
    {
        B.Phase=.64f+.36f*t/down;
        Z=endZ+t*(releaseV-.5*G*t);
        if (!fits(down-t)) miss(S.Exit,releaseV-G*t);
    }
    else
    {
        t-=down; S.Stage=4;
        B.Phase=.36f*FMath::Min(1.,t/prep);
        Z=R+t*(rebound-.5*G*t);
        if (!fits(0)) miss(S.Exit,rebound-G*t);
        else if(available(true,rebound-G*t))
        {
            S.ReturnGap=(Ball-P.P).Size();
            S.Contact=Ball; S.ContactZ=Z; S.IncomingZ=rebound-G*t; S.Stage=5; P.Left=B.From=B.To; B.Phase=.36f;
        }
        else if (rebound<=G*t) miss(S.Exit,rebound-G*t);
    }
    return true;
}

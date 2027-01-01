#pragma once
#include "HoopsData.h"
#include "HeroStyle.h"
#include "SigMoves.h"
#include "HandleRhythm.h"
#include "CarryBounce.h"
#include "BlockContact.h"
#include "ActionBanner.h"
#include "HeavyLegs.h"
#include "Defense.h"
#include "BowlThrough.h"
#include "PostUp.h"
#include "TripleThreat.h"
#include "ContestedLayup.h"
#include "AlleyOop.h"
#include "ScreenPass.h"
#include "PassPressure.h"
#include "SpinGesture.h"
#include "PowerDunks.h"
#include "PosterPair.h"
#include "MatchPlugin.h"

using V2 = FVector2D;
enum class ETurboFocus { Balanced, Offense, Defense };
enum class EPlay
{
    Inbound,
    Carry,
    Tell,
    Pass,
    Shot,
    Dunk,
    Loose,
    Final
};
enum class EFinish
{
    Jumper,
    Fade,
    Lay,
    Auto,
    Power,
    Putback,
    StepBack
};
enum class EShotCue { None, Jumper, Layup };
enum class EScoreStyle : uint8 { Ordinary=0, RunningHook=1, SpinLayup=2, OneLegFade=3, PostTurn=4, BetweenRetreat=5 };

namespace ShotOpenness { struct FRead; }

struct FLayupTiming
{
    float Peak=.78f, Window=.06f, Penalty=16, Average=5;
    float SlowError=.21f, FastError=.035f, ShortS=.62f, LongS=.88f;
    float Spread(float Rating) const { return FMath::Lerp(SlowError,FastError,FMath::Clamp(Rating*.01f,0.f,1.f)); }
    // ShortS is an AI reach horizon. Never pad an animation for the meter.
    float Span(float Clip) const { return FMath::Min(Clip,LongS); }
    void Load();
    float Quality(float Age,float Span) const;
    float Chance(float Base,float Age,float Span,float Floor) const;
};

enum class ERoute
{
    Space,
    Backdoor,
    Flash,
    Approach,
    Set,
    Roll,
    Face,
    Deny,
    Help,
    Recover,
    Box,
    Crash, Outlet, Leak, Pop, Closeout, PostSeal, SealApproach
};
enum class EBoardAction : uint8 { None, Dunk, Lay, Fake };
struct FCommands
{
    V2 Move{}, Flick{};
    bool Lob = false, Stance = false, Palm = false;
    bool Turbo = false, Pass = false, Shoot = false, Release = false, Reach = false, Jump = false,
         Ultimate = false;
    int8 Spin=0; // +1 clockwise in screen space, -1 counterclockwise
    bool SigHeld=false;
    bool Post=false, Pick=false, PlainLob=false, Pause=false;
    bool TrapOutlet=false, PressureReach=false;
    bool CallScreen=false, ScreenEdge=false, OopHeld=false;
    bool ScreenCalled=false, GoUnder=false;
    int PassTarget=-1; // Optional explicit receiver, validated on release.
    bool ShootHeld=false; // Level survives substeps, unlike press edges.
    bool Analog=false; // Move came from a pad's analog stick: its speed follows FStickCurve (StickCurve.h).
    // AI seats, shared context picker (ContextPicker.h): with Pick, Take != Auto plays that take
    // instead of the stick pick. ContextFamily is the final decision SigMoves::Commit records.
    SigMoves::ETake Take=SigMoves::ETake::Auto;
    SigMoves::EFamily ContextFamily=SigMoves::EFamily::None;
    V2 ShotAxis{}, ShotTravel{};
    bool ShotStep=false;
    bool ScoreMove=false;
    EBoardAction BoardAction=EBoardAction::None;
    int KickTarget=-1; // Original help outlet, independent of any later pass redirect.
    bool ScoreConflict() const
    {
        return Pause || Pass || Jump || Ultimate || Spin || Stance || Palm || Reach ||
            Lob || PlainLob || CallScreen || ScreenEdge || Release;
    }
};
// Per-player event survives a same-frame recovery and subsequent notices.
struct FHandleLoss
{
    int Serial=0, Actor=-1;
    FName Move;
    FVector Release{}, ExitMps{};
    V2 Target{}, LastBall{};
    int RecoveredBy=-1;
};
enum class EMidDrive : uint8 { None, Euro, Running, Contact };
struct FHooper
{
    struct FCrossShot
    {
        static constexpr float Span=.40f;
        V2 Step{};
        float Age=0;
        int Side=0;
        bool Released=false;
    } CrossShot;
    struct FShotStick
    {
        V2 Facing{}, Direction{};
        float Held=0, Window=0;
        void Read(const FHooper& P,FCommands& C,float Dt);
    } ShotStick;
    bool DirectionLocked=false;
    FGuardState GuardState;
    struct FResponse
    {
        FName Clip;
        float Age=0;
        int Trip=-1;
        bool Chase=false;
    } Response;
    FBowlState Bowl;
    V2 P{}, Face{}, Velocity{}, Stride{};
    V2 CrossEntryMps{};
    bool DrivingCross=false;
    float Fallen=0, PriorSide=0;
    bool Planted=false, CatchJumper=false, RearClaw=false;
    uint8 PullUpLocks=0; // Defender bits at the press, retained through shot flight.
    float BlockPeakS=0, BlockLiftM=0, BlockTrimM=0;
    float Down=0, Stationary=0, Pinch=0, Buff=0, Near=0;
    bool Passive=false;
    float Fuel = 0, Rest = 0, Lock = 0, Immune = 0, Caught = 100, Air = 0, Hold = 0,
          Help = 0;
    float TurboLimit=100.f, RegenScale=1;
    bool SprintRecovery=false;
    float LaunchAt=-10.f;
    bool CanSprint() const { return Fuel>0 && (!SprintRecovery || Fuel>=.2f*TurboLimit); }
    bool TurboExhausted() const { return Fuel<=0 && Rest>0; }
    float Plant = 0, Shield = 0, Exposed = 0, Reach = 0, Stun = 0, Whiff = 0, Retreat = 0, Cut = 0,
          Sparks = 0, PoseTime = 0, Landing = 0, LandingSpan = 0;
    int Meter = 0, Awards = 0, Victim = -1, Contact = -1;
    bool TrapReach = false, PressureReach = false;
    bool LongLanding = false, Passing = false;
    FName Pose, MoveClip;
    SigMoves::EMove SigMove{}, LastSig{};
    FName SigId; // Catalogue move behind SigMove.
    // Optional right stick, one byte per axis.
    int8 StickCross=0;   // The current move came from the stick: 1 crossover, 2 spin, 3 double return.
    int8 DoubleSide=0;   // A buffered flick back (side of the attack line) for the double crossover.
    // Contested layup take, latched at StartLay from ShotOpenness::Read (A21 presentation). One byte.
    ContestedLayup::ETake LayContest=ContestedLayup::ETake::Base;
    int8 GatherDefender=-1; // The body that stopped this dunk run-up, through layup release only.
    // Dribble read (DribbleRead.h): a defender's last stick and turbo, and an AI defender's
    // plan for the handler's current move (keyed by its LastCross).
    V2 ReadMove{};
    bool ReadTurbo=false;
    int16 SprintCommit=0; // 1/6000 s. Positive elapsed AI burst, negative cooldown remaining.
    struct FGuardRead
    {
        float Move=-100, ReactAge=0, PressAge=-1;
        float ReachSince=-1; // CrossAge the ball first looked reachable, -1 while it does not.
        // Trace of this defender's last reach during a move (DribbleRead::TraceContact).
        float ContactAge=-1, ContactOpen=0, ContactClose=0;
        float PressedAt=-1; // CrossAge the planned reach actually left (never before ReactAge).
        uint8 MissWhy=0; // 1 victim, 2 handler state, 4 timing window, 8 shielded hand, 16 range, 32 facing
        bool ContactLeft=false;
        uint8 Choice=0; // 0 reads the true side, 1 bites the fake, 2 hard-commits to it, 3 plain-dribble poke
        bool Pressed=false;
    } GuardRead;
    // A forward's plain dribble: the bounce (Live) that already took its one poke roll.
    float PlainRolledAt=-1;
    // Earned space (ShotOpenness::Earned, EarnedSpace.cpp): this defender bit. Until is the Live
    // time the window ends; Away latches once he has been displaced, so recovering ends it.
    struct FEarnedBite
    {
        float Until=0;
        uint8 Tier=0;   // 1 bites, 2 bites terribly
        uint8 Source=0; // 1 dribble move, 2 jab, 3 pump fake, 4 screen
        bool Away=false;
    } EarnedBite;
    // Shared context picker ledger (ContextPicker.h): this game's committed decisions.
    SigMoves::FMoveLedger MoveLedger;
    int SigSerial=0;
    bool SigBuffered=false;
    struct FBite
    {
        FName Clip;
        V2 Facing{};
        float Age=0, Speed=0, Elapsed=0, PlantAt=0;
        float Rate=1, Scale=1, Lunge=0;
        int CatchSide=0;
    } Bite;
    struct FRead
    {
        V2 Fake{};
        bool Committed=false, Resolved=false, Won=false, Rated=false, Severe=false;
        bool Finish=false; // A double crossover's return after a won read: no exposure.
    } Read;
    FScreenPassWindow ScreenWindow;
    bool CurtainChain=false, ForwardRig=false;
    bool DeadDribble=false, StrongLeft=false, StepBackCard=false, CardHopActive=false;
    float SupportS=0; // Grounded withdrawal already spent awaiting split receipt.
    float StepButtonS=0, StepBonusS=0, CardDistanceM=0, CardWindowS=0, CardGapM=0;
    // Button time drives grading while Hold continues through the lift.
    float JumperButtonS=0;
    bool GreenRelease=false;
    // The first button edge belongs to the press. Hold begins at palm return.
    struct FFadePickup
    {
        bool Waiting=false, Descending=false, Follow=false;
        // Ground support fraction for the renderer. ReachS remains independent
        // of secure possession and the ordinary dribble owns contact.
        static constexpr float SupportS=16.f/60;
        static constexpr double MaxBrake=27.;
        float ExtraLiftM=0, ExtraTravelM=0;
        float Load=0, PalmVz=0, HeldS=0, ExtraS=0;
        V2 PalmVelocity{};
        float ReachS=0, WaitS=0, EdgeS=0, GripZ=0, ReadS=0, EntryMps=0;
        V2 Away{}, GripOffset{};
    } FadePickup;
    // Charged on the meter, excluded from the shared fade animation clock.
    float PostTurnS=0;
    float HookCarryS=0; // Remaining horizontal travel after a running hook.
    // Negative lift selects the regular authored fade tail.
    float PostReleaseLift=-1, PostReleaseSpeed=0;
    EScoreStyle ScoreStyle=EScoreStyle::Ordinary;
    // Post turns and one-leg finishes share the fade clip. Cancel clears
    // their gather state at release, when the custom lift takes over.
    bool OrdinaryFade() const
    {
        return !PostTurnS && ScoreStyle!=EScoreStyle::PostTurn &&
            ScoreStyle!=EScoreStyle::OneLegFade && (Hold || PostReleaseLift<0);
    }
    float GatherProgress(float Target) const
    {
        return FMath::Clamp((Hold-PostTurnS)/FMath::Max(UE_SMALL_NUMBER,Target-PostTurnS),0.f,1.f);
    }
    float SpinClearanceM=0;
    bool RetreatHeld=false;
    float RetreatWaitS=-1; // Elapsed since a neutral press, negative when inactive.
    void CancelRetreat()
    {
        RetreatHeld=false;
        RetreatWaitS=-1;
        if (!Hold && ScoreStyle==EScoreStyle::BetweenRetreat) ScoreStyle=EScoreStyle::Ordinary;
    }
    // Live time of the last completed transfer. Its clip is gone by the first free read.
    float CrossExitAt=-100;
    struct FHandleLink
    {
        FName Clip;
        V2 Flick{};
        float Age=0;
        bool Queued=false, Euro=false, Consumed=false;
        SigMoves::ETake Take{};
        bool Turbo=false, SigHeld=false, Plain=false; // Plain: a buffered B chain, no Curtain Call perks
        int8 Spin=0;
    } Link;
    FHandleLoss LastFumble;
    int SelfLosses=0, CurtainChains=0;
    V2 Prev{}, Lean{}, Destination{};
    EFinish Finish = EFinish::Jumper;
    ERoute Route = ERoute::Space;
    float PressD = 0, Lay = 0, Palm = 0, Stance = 0, LastCross = -100, Idle = 0, CrossAge = 0, TravelM = 0,
          Extra = 0, Swipe = 0;
    float Seal = 0, Lost = 0, Rank = -1, Takeoff = -1, Leading = 0, Still = 0, RouteTime = 0, Covered = 0,
          Overplay = 0, Call = 0, Clear = 0, CallWait = 0, Cool = 0, Side = 0;
    int Mark = -1, Rival = -1, TargetMark = -1, Turnovers = 0;
    bool Repeat = false, CleanChain = false, Sealed = false, Deck = false, Brace = false, Broken = false, Left = false,
         Sprinting = false, Committed = false;
    FPostState Post;
    // The passer can still be landing after a teammate has caught the ball.
    float PassHandS=0;
    float JumpPassAge=-1, JumpPassLandS=0, JumpPassLift=0;
    V2 JumpPassDir{}, JumpPassFacing{};
    bool JumpPassLeft=false, JumpPassHigh=false;
    float JumpPassHeight(float Age,float Gravity) const
    {
        if (JumpPassLandS<=0) return 0;
        const float U=FMath::Clamp(Age/JumpPassLandS,0.f,1.f);
        return JumpPassLift*(1-U)+.5f*Gravity*JumpPassLandS*JumpPassLandS*U*(1-U);
    }
    struct FThrowTurn
    {
        V2 Aim{};
        float Left=0, Span=0, Look=0, Hips=0;
        bool Lob=false, Wrap=false, PlainLob=false, Cut=false, Overhead=false, GearPass=false;
    } Throw;
    // ScreenResult can outlive the hit. Use the same live clocks in the
    // movement sweep and the AI's projected view of the defender.
    bool LaidOutByScreen() const
    {
        return Bowl.ScreenResult==EScreenResult::LaidOut && Bowl.ScreenLeft>0 && Stun>0;
    }
    bool Free() const
    {
        return !CrossShot.Side && !Post.Drop && !Post.Hook && !Throw.Left && !Down && !CrossAge && !Extra && !Lay && !Swipe &&
            Lock <= 0 && Air <= 0 && Reach <= 0 &&
               Hold <= 0;
    }
    void Cancel()
    {
        SigMove={}; SigId=NAME_None; SigBuffered=false;
        CrossShot={}; ShotStick={}; DirectionLocked=false;
        StickCross=DoubleSide=0;
        GatherDefender=-1;
        DrivingCross=false;
        CrossEntryMps={};
        RetreatHeld=false;
        RetreatWaitS=-1;
        CrossExitAt=-100;
        Committed = false;
        MidDrive=EMidDrive::None; LeadTurbo=false; LeadLaunchAge=-1; LeadM=LeadS=CutAtM=CutSideM=0;
        RunIn={}; LayButton=-1; LayAim=LaySpan=LayElapsed=0; GroundRate=1;
        Post={};
        Throw={};
        if (!Air) BoardCarry=BlockCarry=false;
        PutbackDunk=false;
        ReadBoard=false;
        CatchJumper=false;
        MoveClip=NAME_None;
        CardHopActive=false;
        FadePickup={};
        GreenRelease=false;
        SupportS=StepButtonS=JumperButtonS=PostTurnS=HookCarryS=0;
        PostReleaseLift=-1;
        PostReleaseSpeed=0;
        ScoreStyle=EScoreStyle::Ordinary;
        if (!Bite.Clip.IsNone()) { Bite={}; Broken=false; Lock=0; }
        GuardState.Reaction={};
        GuardState.LastStop=GuardState.LastContact=-1;
        GuardState.ExitHeld=false;
        GuardState.Pressured=GuardState.Burst=false;
        Read={};
        CurtainChain=false;
        Link={};
        LayReleaseLift=LayFollowSpan=0;
        SpinFollow=false;
        CrossAge = Extra = Lay = Swipe = 0;
        Hold = Reach = Exposed = Plant = 0;
        TrapReach = PressureReach = false;
    }
    int Chain = 0;
    FBlockHistory Blocks;
    bool LobLay=false;
    float AlleyLift=0, VerticalM=0;
    // The follow pose and vertical recovery share one release clock.
    static constexpr float LayPeakM=.62f;
    static float LayLandingS(float Follow)
    {
        return FMath::Min(Follow,FMath::Sqrt(2.f*LayPeakM/9.81f));
    }
    float LayReleaseLift=0, LayFollowSpan=0;
    bool SpinFollow=false;
    bool NormalJump = false, BoostedBlock = false, JumpBlocked = false, BoardCarry = false;
    bool PutbackDunk=false;
    bool ReadBoard=false;
    bool BlockCarry=false;
    // Active until the authored landing, including the first frames of inbound.
    FName FinishClip;
    float FinishAge=0, FinishLift=0, FinishLand=0;
    V2 FinishOrigin{}, FinishAxis{};
    bool Hot = false;
    // Turbo drive rule: >0 a rim-attack X press driving on to its finish, <0 that finish launched.
    float RimPress = 0;
    // Visual choice is latched at entry. MoveClip owns the simulation clock.
    FName LayTake;
    bool LayLeft=false, LeadTurbo=false;
    EMidDrive MidDrive=EMidDrive::None;
    float LeadM=0, LeadS=0, LeadLaunchAge=-1;
    float CutAtM=0, CutSideM=0;
    // Wall-clock end of the run-in. The physical take keeps its own markers.
    float LeadEnd(const FMoveTiming& D) const
    {
        const float Early=D.SellS>0 ? D.SellS*.5f : D.LaneOpenS*.25f;
        return LeadS+Early/GroundRate;
    }
    V2 RunIn{};
    float LayButton=-1, LayAim=0, GroundRate=1, LaySpan=0, LayElapsed=0;
    bool RimFinish() const
    {
        return Finish==EFinish::Power || Finish==EFinish::Auto || Finish==EFinish::Lay;
    }
    EShotCue ShotCue() const
    {
        if (Lay) return Finish==EFinish::Lay ? EShotCue::Layup : EShotCue::None;
        if (!Hold || StepButtonS) return EShotCue::None;
        if (RimFinish()) return EShotCue::None;
        return EShotCue::Jumper;
    }
};
#include "Policy.h"

struct FMatch
{
    static constexpr int MaxPlayers=6;
    static constexpr uint8 AllSeats=(1<<MaxPlayers)-1;
    static bool ValidLineup(TConstArrayView<FName> Lineup,int PerTeam,FString* Error=nullptr);
    static constexpr int TeamSize=3;
    int PlayerCount() const { return 2*TeamSize; }
    bool IsPlayer(int I) const { return I>=0 && I<PlayerCount(); }
    int TeamOf(int I) const { return IsPlayer(I) ? I/TeamSize : INDEX_NONE; }
    int First(int Side) const { return Side*TeamSize; }
    int TeamMask(int Side) const { return ((1<<TeamSize)-1)<<First(Side); }
    bool IsTeammate(int I,int J) const { return I!=J && IsPlayer(I) && TeamOf(I)==TeamOf(J); }

    // Small value ranges stay valid across match copies and never allocate.
    using FSlots=TArray<int,TInlineAllocator<MaxPlayers>>;
    FSlots Players() const
    {
        FSlots Result;
        for(int I=0;I<PlayerCount();++I) Result.Add(I);
        return Result;
    }
    FSlots TeamPlayers(int Side,int Skip=INDEX_NONE) const
    {
        FSlots Result;
        if(Side==0 || Side==1)
            for(int I=First(Side);I<First(Side)+TeamSize;++I)
                if(I!=Skip) Result.Add(I);
        return Result;
    }
    FSlots Teammates(int I) const { return TeamPlayers(TeamOf(I),I); }
    FSlots Opponents(int I) const { return TeamPlayers(1-TeamOf(I)); }
    const FMoveTiming& MoveTiming(FName Clip) const
    {
        const auto* Profile=T.MoveTiming.Find(Clip);
        return Profile ? *Profile : T.DefaultTiming;
    }
    FActionBanner Action;
    // A charged defensive move is locked at activation, but ownership
    // stays with the attack until the defender reaches the contact point.
    struct FStopTrack
    {
        enum EKind { Block, Catch, Dive, Rip } Kind=Block;
        V2 Start{}, Feet{}, Contact{};
        float Height=0, Age=0, Hit=0, Duration=0, Pause=0, Release=0, Receive=0;
        int Receiver=-1, Side=1;
        bool Secured=false, Shot=false;
    } StopTrack;
    bool PlanStop(int I, FStopTrack& Out) const;
    void BeginPlannedStop(int I);
    void AdvanceStop(float Dt);
    void SecureStop();
    float StopLeft=0, StopZ=0;
    int Stopper=-1, Stopped=-1;
    V2 StopBall{};
    float ControlAt=0, Takeaway=-100, Grace=0, Repair=0, BoardAt=-100;
    // Change clears Takeaway. Only Gain on a live defensive recovery sets it.
    bool AfterLiveStop(float WindowS) const
    {
        return Takeaway >= 0 && Live >= Takeaway && Live - Takeaway <= WindowS;
    }
    int Victims=0, Falls=0, Guarded=0, Violations=0, BrokenEnd=-1, Caller=-1;
    V2 FeedSpot{};
    bool Passives=true;
    void Knock(int Mask,float Seconds);
    bool Setup(int I,const FMatch& View);
    bool Harness=false;
    FBehavior Audit;
    TArray<FCourtSample> Samples;
    FIntent Plans[MaxPlayers];
    float NextRead=0,Transition=-1;
    bool Outlet=false,Evading=false;
    void ObserveCourt(float Dt);
    bool ContinueChoice(const FMatch& View,int I) const;
    void MoveBy(int I,V2 Delta,double Cap);
    static float RegulationSeconds(float Fallback);
    // Tremor Hook flies the jumper's time with the jumper's arc; other layups keep LayFlight.
    float ShotFlightS(bool Lay) const { return Lay ? T.LayFlight : T.ShotTime; }
    int MaxPace=MAX_int32;
    float OnBallSpeedScale=1, OffBallSpeedScale=1;
    float SlowMps2=105, BrakeMps2=120;
    float SkillAirS=.65f, SkillSpeedMps=3.f;
    FHeavyLegsRules Legs;
    int HeavyLegs(int I) const { return A[I].Blocks.Count(Live,Legs); }
    float TurboCapacity(int I) const { return A[I].TurboLimit; }
    bool CanSprint(int I) const { return A[I].CanSprint(); }
    void CommitSprint(int I,FCommands& C,float Dt,int BallDefender=INDEX_NONE);
    float StealRating(int I) const { return Data[I].Steal*(A[I].TurboExhausted() ? .75f : 1.f); }
    float SecureHandle(int I) const { return Data[I].Handle*(A[I].TurboExhausted() ? .85f : 1.f); }
    float Turbo(int I) const { return A[I].Fuel; }

    // Athlete index, stacks, remaining turbo. Listeners belong to this court:
    // Start resets match state by assignment and forecasts copy it by value.
    class FBlockJumpEvent : public TMulticastDelegate<void(int,int,float)>
    {
        friend struct FMatch;
        using TMulticastDelegate<void(int,int,float)>::Broadcast;
    public:
        FBlockJumpEvent() = default;
        FBlockJumpEvent(const FBlockJumpEvent&) : TMulticastDelegate<void(int,int,float)>() {}
        FBlockJumpEvent& operator=(const FBlockJumpEvent&) { return *this; }
    };
    FBlockJumpEvent OnBlockJump;
    // Forecast copies must never play the court's splash or audio.
    class FUltimateEvent : public TMulticastDelegate<void(int32)>
    {
        friend struct FMatch;
        using TMulticastDelegate<void(int32)>::Broadcast;
    public:
        FUltimateEvent() = default;
        FUltimateEvent(const FUltimateEvent&) : TMulticastDelegate<void(int32)>() {}
        FUltimateEvent& operator=(const FUltimateEvent&) { Clear(); return *this; }
    };
    FUltimateEvent OnScreenCall;
    FUltimateEvent OnUltimateActivated;
    FUltimateEvent OnUltimateResolved;
    uint8 UltimateReached=0;
    FUltimateEvent OnLegendaryUltimate;
    class FTwoIntEvent : public TMulticastDelegate<void(int32,int32)>
    {
        friend struct FMatch;
        using TMulticastDelegate<void(int32,int32)>::Broadcast;
    public:
        FTwoIntEvent()=default;
        FTwoIntEvent(const FTwoIntEvent&) : TMulticastDelegate<void(int32,int32)>() {}
        FTwoIntEvent& operator=(const FTwoIntEvent&) { Clear(); return *this; }
    };
    FTwoIntEvent UI_AnkleBreaker;
    FTwoIntEvent UI_LaidOut; // screener, on-ball defender
    int32 SpecialGrants[MaxPlayers]{}; // SpendSpecial calls
    int StepDepth=0;
    bool HornAttempt=false;
    static constexpr float RimPressS=1.5f; // Longest drive a rim-attack press waits for its finish.
    bool ContinueAtHorn();
    void CommitGather(int I);
    bool LaunchGather(int I);
    static bool UltimateDunks(const FString& Kind);
    class FGuardEvent : public TMulticastDelegate<void(int,int)>
    {
    public:
        FGuardEvent()=default;
        FGuardEvent(const FGuardEvent&) : TMulticastDelegate<void(int,int)>() {}
        FGuardEvent& operator=(const FGuardEvent&) { return *this; }
    };
    FGuardEvent OnContainmentStarted, OnContainmentEnded, OnLockdownStarted, OnLockdownEnded;
    TripleThreat::FRules ThreatRules;
    TripleThreat::FState ThreatState;
    FRandomStream ThreatRolls;
    FLockdownRules DefenseRules;
    FBowlRules BowlRules;
    bool ScreenVisible(int S,int D) const;
    bool CanCallScreen(int S,int D) const;
    bool ScreenAware(int S,int D) const;
    float ScreenEdge(int S,int D) const;
    EScreenResult ResolveScreen(int S,int D);
    void UpdateScreen(int I,float Dt);
    float DriveChance(int I,int J) const;
    bool ResolveDrive(int I,int J,V2 Dir,float Closing);
    void BowlThrough(int I,int J,V2 Dir,float SpeedMps);
    void BowlStep(int I,float Dt);
    int HeldHandler=-1, HeldDefender=-1;
    int ContainingDefender(int H) const;
    bool IsContained(int H) const { return ContainingDefender(H)>=0; }
    bool IsLockedDown(int D) const;
    bool CanBlowBy(int H) const;
    float FumbleMultiplier(int H) const;
    float PokeMultiplier(int H) const;
    V2 AngleDirection(int H) const;
    V2 LockdownSpot(int D,V2 Stick={}) const;
    void AssistLockdown(int D,FCommands& C,bool HumanInput);
    void RefreshDefense(float Dt);
    void StartDefenseMove(int H,bool TurboHeld);
    V2 AngleDrive(int H,V2 Desired);
    void ReadCarryTurn(int I,FCommands& C,float Dt);
    bool HandlerReaction(int H,V2 Stick,V2 Previous,float Dt);
    void ProtectContact(int H,int D,V2 Axis);
    bool ReactionBall(int H,float Dt=0,const FCommands* Direct=nullptr);
    FName DefenseClip(int I) const;
    void LockdownProof(int I,FCommands& C) const;
    void UpdateDefenderResponses();
    float BiteRecovery(const FHooper& P) const;
    bool ProjectBite(FHooper& P,float Dt,const V2* Target) const;
    void PreviewBite(int I,int J,V2 Flick);
    V2 BiteDelta(FHooper& P,float Dt,V2 Input) const;
    bool AdvanceBite(int I,float Dt,const FCommands& C);
    void TrackRead(int I,float Before,float NextAge);
    void BeginRead(int I);
    void SetBite(int J,V2 Fake,bool Severe,bool Euro);
    bool ResolveRead(int I,bool CatchFake=false);
    float BreakChance(int I,int J,bool Repeat,float Quality=-1) const;
    void PumpFake(int I,bool FromCatch);
    float LegendaryDurationS=0, LegendaryBufferS=0;
    double LegendaryLeft=0;
    int LegendaryActor=INDEX_NONE;
    bool CanLegendaryFreeze(int I) const;
    bool LegendaryFrozen() const { return LegendaryActor!=INDEX_NONE; }
    struct FLateAction { FCommands Edge; bool Buffered=false; };
    FLateAction LateActions[MaxPlayers];
    void BufferLegendary(FCommands Input);
    void ClearLegendary();
    void ResolveStop(int I);
    bool ShotClockExpired();
    static bool OrdinaryBlock(const FHooper& P)
    {
        return P.NormalJump && !P.RearClaw;
    }
    float ContestShortfall(int Defender,float Raw) const;
    float OrdinaryExtraReach() const;
    float OrdinaryPad() const;
    float BlockWindowEnd(const FHooper& P) const { return T.BlockEnd+(OrdinaryBlock(P) ? OrdinaryPad() : 0.f); }
    float OrdinaryOpen(const FHooper& P) const;
    float OrdinaryReach(int J) const;
    float BlockOpen(const FHooper& P) const { return OrdinaryBlock(P) ? OrdinaryOpen(P) : T.BlockStart; }
    int BlockLoad(const FHooper& P) const
    {
        return OrdinaryBlock(P) ? P.Blocks.Load : 0;
    }
    float Windup(const FHooper& P) const { return Legs.TakeoffS*BlockLoad(P); }
    float BlockAge(const FHooper& P) const { return FMath::Max(0.f,P.Air-Windup(P)); }
    bool BlockActive(const FHooper& P) const { return BlockAge(P)>=BlockOpen(P) && BlockAge(P)<=BlockWindowEnd(P); }
    float BlockPhase(const FHooper& P) const { return FMath::Clamp(BlockAge(P)/T.Jump,0.f,1.f); }
    float AirTime(const FHooper& P) const { return P.NormalJump &&
        !P.FinishClip.IsNone() ? P.FinishLand : P.RearClaw ? SkillAirS : T.Jump+Windup(P); }
    float BlockRecovery(const FHooper& P) const { return T.Land+Legs.LandingS*BlockLoad(P)+(P.BoostedBlock ? .20f : 0.f); }
    float AirSpeed(const FHooper& P) const {
        if (P.BlockCarry) return float(P.Stride.Size());
        return P.RearClaw ? SkillSpeedMps : T.JumpSpeed;
    }
    // Choose the effort at the plant. Never change the arc of a jump in progress.
    float BlockTrim(int I) const
    {
        const auto& P=A[I];
        if (Ultimate || P.RearClaw || TeamOf(I)==Team || P.VerticalM<=0 ||
            !((Phase==EPlay::Carry && A[Owner].Lay>0) || (Phase==EPlay::Shot && Scoop && Rising())))
            return 0;
        // Floater poses can still use the ordinary scoop trajectory.
        if (A[Owner].Post.Hook || A[Owner].PostReleaseLift>0) return 0;
        // Keep a rim-high hand for the scoop. Better readers can save more
        // of their excess lift without giving up any reach on higher shots.
        const float Read=FMath::Clamp((Data[I].Block-40.f)/50.f,0.f,1.f);
        return Read*P.VerticalM;
    }
    float AirHeight(const FHooper& P) const
    {
        return JumpLift(P)*(P.TurboExhausted() ? .85f : 1.f);
    }
    float JumpLift(const FHooper& P) const
    {
        if (P.BlockPeakS>0 && P.Air)
        {
            const float Half=P.Air<P.BlockPeakS ? P.BlockPeakS : AirTime(P)-P.BlockPeakS;
            const float X=(P.Air-P.BlockPeakS)/FMath::Max(.001f,Half);
            return P.BlockLiftM*FMath::Max(0.f,1-X*X);
        }
        if (P.RearClaw)
            return T.JumpLift*FMath::Sin(PI*FMath::Clamp(P.Air/SkillAirS,0.f,1.f));
        const float U=BlockPhase(P);
        return 4*(T.JumpLift+P.VerticalM-P.BlockTrimM+P.AlleyLift)*U*(1-U)*FMath::Max(0.f,1-Legs.HeightLoss*BlockLoad(P));
    }
    V2 Motor(int I,V2 Previous,V2 Desired,float Dt) const;
    V2 Motor(int I,V2 Previous,V2 Desired,float Dt,bool Turbo) const;
    void Turn(FHooper& P,V2 Aim,float Dt,int Slot=INDEX_NONE) const;
    double TurnRate(int I) const;
    bool RunReady(const FHooper& P,V2 Move,V2 Velocity) const;
    bool FirstStepReady(int I,double SpeedSquared,bool WasRunning) const;
    float ForecastLaunchAge(int I) const;
    float SprintCostScale(int I) const
    {
        const auto& R=SeatRules[I];
        return R.SprintCostScale*(R.SprintMode==2 ? 1.f-R.SprintPower : 1.f);
    }
    V2 FootSpeed(V2 Face,V2 Desired,int Actor=-1) const;
    V2 RecoveryLine(int I,V2 To,V2 Guard,bool Turbo) const;
    V2 ReceiveLine(const FHooper& P,V2 Move,V2 Source,float Left) const;
    V2 MovementLook(int I,const FCommands& C,V2 Aim,int* NextAimOwner=nullptr) const;
    bool CanSeeShooter(const FHooper& Defender) const;
    void PrepareJumper(int I);
    float ShotTarget(int I, float RangeM=-1.f) const;
    static constexpr float ShotHalfSpan=.40f;
    float ShotLimit(int I) const;
    FVector ReleaseOffset(int I,EFinish Finish) const;
    bool InContestRange(int I,int J,V2 At,float Radius,EFinish Finish) const;
    // Open: the shared ShotOpenness read (Shoot passes the release read). Without one, Contest assumes c 1 or 0.
    int ZoneRating(int I, float Distance, float Lateral, bool Lay) const
    {
        const auto& D=Data[I];
        if (Lay || Distance<=T.Close) return D.InsideShot();
        return BeyondThree(Distance,Lateral) ? D.ArcShot() : D.MidShot();
    }
    FShotGrade Grade(int I,V2 From,EFinish Finish,float Hold,float Press,bool Contest,
                     const ShotOpenness::FRead* Open=nullptr, bool ProjectedCatch=false) const;
    FVector Arc(V2 From,V2 To,float U,bool Dunk,bool Lay,bool GlassBank) const;
    // Ability shots use the game's shot arc (BASKETBALL_FIRST.md, 18 Dec). Every non-dunk shot flies
    // Arc from its own release Socket (offset over From at T.Hand). A lifted shape (fade, Ultimate)
    // adds lift until its peak reaches the regular jumper's from the same spot: never lower.
    enum class EShotShape : uint8 { Plain, AtLeastJumper, Fade };
    bool MidrangeFade(int I,V2 From) const;
    static constexpr float AboveJumperM=.05f;
    float ArcApex(float ReleaseZ,float Lift) const;
    float JumperApex(int I) const;
    float ShapeLift(int I,float ReleaseZ,EShotShape Shape) const;
    FVector ShotArc(int I,V2 From,V2 To,float U,bool Lay,bool GlassBank,EShotShape Shape,FVector Socket) const;
    EShotShape LiveShape() const { return Fading ? EShotShape::Fade : EShotShape::Plain; }
    FVector ShotPoint(float U) const { return ShotArc(Owner,Origin,Goal,U,Scoop,Bank,LiveShape(),ShotSocketOffset); }
    // Orbital Three: the ball in her hands through the leap, then the shot arc from the release.
    static constexpr float OrbitalJumpM = 1.5f;
    float OrbitalLift(float At) const;
    FVector OrbitalBall(float At) const;
    float HandGap(int J,const FHooper& Q,FVector Before,FVector AfterBall,bool Fade,float& Gap) const;
    void Decide(int I,const FMatch& View,float Dt);
    void Decide(int I,const FMatch& View,float Dt,const V2* SidelineSpot);
    FCommands Steer(int I,float Dt);
    int UltimateChallenger() const;
    // Owner also records the passer or shooter during flight. Only a live
    // carrier has a dribble to protect. Authored motion bypasses this motor.
    float RunScale(int I) const { return Phase==EPlay::Carry && Owner==I ? OnBallSpeedScale : OffBallSpeedScale; }
    // Unobstructed ground motion in metres and seconds. Callers select the
    // attainable speeds for a route. Pressure and contacts are resolved in Motor.
    double Acceleration(int I,bool Turbo,double SpeedMps=0) const;
    double PushTime(int I,double From,double To,bool Turbo) const;
    double PushSpeed(int I,double Entry,double Cap,double Seconds,bool Turbo) const;
    double PushTravelTime(int I,double Entry,double Cap,double Distance,bool Turbo,bool Gather) const;
    double PushDistance(int I,double From,double To,bool Turbo) const;
    double Braking(int I) const;
    double PlantBrake(int I,double AgainstMps) const;
    double ReverseTime(int I,double AwayMps) const;
    double StopTime(int I,double SpeedMps,double EndMps=0) const;
    double StopDistance(int I,double SpeedMps,double EndMps=0) const;
    double Speed(int I,bool TurboRun=false) const
    {
        const int Pace=Data[I].Pace+(A[I].Buff && Data[I].SkillKit()=="Skill_Eclipse" ? 10 : 0);
        // Change attainable ground pace without rescaling the push or brake.
        const double PaceFactor=1.10;
        return (T.Speed+T.PaceScale*FMath::Min(Pace,MaxPace))*RunScale(I)*PaceFactor*SeatRules[I].SpeedScale*
            (A[I].TurboExhausted() ? .85f : TurboRun && CanSprint(I) ? T.Sprint*1.06*SeatRules[I].SprintSpeedScale : 1.f);
    }

    FCourtRules T;
    TSpecialEconomy<MaxPlayers> Economy;
    void ConfigureQuickMatch();
    bool EarnedSpecials() const { return Economy.Enabled; }
    const FChargeRules& ChargeRules() const { return T.Specials; }
    int Charge(int I) const;
    int ChargeCost(int I) const;
    // Defense-archetype kit: its Ultimate refills at ChargeRules().DefenseAvailability (19 Dec).
    bool DefensiveKit(int I) const { return Data[I].Archetype=="Defense"; }
    bool CanAfford(int I) const;
    void SpendSpecial(int I);
    int ChargeGain(int Category) const;
    void Earn(int I,int Category);
    void ChargeTrioPlay();
    // Ultimate charge the next trio play credit pays I, zero while that credit is closed.
    int PlayCreditGain(int I) const;
    void CreditSupport(int I,bool Scored);
    float BlockReactionS=.30f;
    float BlockClose[MaxPlayers]{};
    float BlockGatherAt=-1, BlockReleaseAt=-1;
    FBlockContact Swat, PendingBlock;
    void CallShotBlock(float GatherS);
    bool PlanShotBlock(int J,bool AtRelease,bool Counter,FBlockContact& Hit,const FHooper* Preview=nullptr) const;
    bool ReadBlockJump(int J,bool AtRelease=false,bool Counter=false);
    bool GuideShotBlock();
    void RecordBlock(int I);
    void SecureMiss(int I);
    int BestContest(int I,V2 At,bool Jumper) const;
    float SwipeStart = .1f;
    struct FPassHand
    {
        bool Eligible, Jump, Swipe, Active;
    };
    FPassHand ReadPassHand(const FHooper& P) const;
    bool AdvanceSwipe(FHooper& P,float Dt) const;
    // Product-owned, immutable setup tracks on the fade clock. Relative to the
    // original facing axis, with a separate defender-local reaction.
    struct FShotSetup
    {
        struct FKey { int Frame; FVector Position; };
        V2 Travel[5]; // 30 Hz frames 12,24,36,54,73
        V2 Bite;
        FKey Hand[12]; // absolute frame, offset from current feet, ball height
        // Optional product-authored root in metres at elapsed seconds.
        // X is lateral, Y is forward and Z is height above the court.
        FVector (*RootAt)(float Seconds)=nullptr;
    };
    const FShotSetup* ShotSetup[MaxPlayers]{};
    FAthleteRow Data[MaxPlayers];
    FHooper A[MaxPlayers];
    // The shooter can still be running after the change of possession.
    // Keep this separate from the short-lived plans and shot input.
    struct FRunout
    {
        enum EKind : uint8 { None, Finish, Closeout, Return };
        V2 Travel{};
        EKind Kind=None;
        // The inbounder can still be in our path after we cross the line.
        V2 Inward{}, Shoulder{};
    } Runout[MaxPlayers];
    bool OffCourt(int I) const { return A[I].P!=Bound(A[I].P); }
    void FinishRun(int I,V2 Entry);
    bool ContinueRun(int I,float Dt);
    FLayupTiming LayTiming;
    FRandomStream LayRolls;
    PowerDunks::FLimits DunkLimits;
    void SetDunkLimits(bool Enabled);
    bool DownhillEuro(int I) const;
    EMidDrive MidRangeDrive(int I,const FCommands& C) const;
    static FName DriveProfile(EMidDrive Route)
    {
        return Route==EMidDrive::Euro ? FName("OB_Euro_Step") : FName("OB_Finger_Roll");
    }
    float LeadDistance(EMidDrive Route,float Range) const;
    float LeadSeconds(int I,EMidDrive Route,float Range,bool* Paid=nullptr) const;
    bool Driving(int I,const FCommands& C) const;
    bool LongDunkLane(int I) const;
    bool PaintDunk(int I,const FCommands& C) const;
    bool CanPowerDunk(int I,const FCommands& C) const;
    int SigLongDunk(int I) const;
    bool Breakaway(int I) const;
    bool AttackingRim(int I,const FCommands& C) const;
    bool FinishNow(int I,const FCommands& C) const;
    bool RunningHookPress(int I,const FCommands& C) const;
    bool RunningHookStride(int I,const FCommands& C,V2 Previous) const;
    EScoreStyle ScoreRequest(int I,const FCommands& C,EFinish Kind) const;
    int PickLongDunk(int I,FRandomStream& Stream) const;
    bool PosterRange() const
    {
        return !DunkLimits.Enabled || (Phase==EPlay::Carry ? V2::Distance(A[Owner].P,Rim(Team)) : Distance)<=T.DunkRadius;
    }
    bool InCatchRange(V2 Point) const;
    FAlleyOopRules AlleyRules;
    FAlleyOopPlan Alley, LayFeed;
    TArray<float> AlleyAttempts[2];
    FRandomStream CatchRolls;
    bool AlleyCaught=false, AlleyScreened=false;
    EAlleyProbe AlleyProbe=EAlleyProbe::Off;
    // World-space stick after camera conversion. A neutral request prefers a legal roller.
    int AlleyOopTarget(int I,V2 Aim={}) const;
    EOopDecision OopDecision(int PasserIndex,int Receiver,FAlleyOopPlan* OutPlan=nullptr,V2 Aim={}) const;
    float AlleyOopForecast(int I,int Dunker,const FAlleyDefense& Defense={},
                           FAlleyOopPlan* OutPlan=nullptr,V2 Aim={}) const;
    bool MissedLob=false, Underthrown=false, LayLob=false;
    bool CutOutlet(int J) const;
    void ReleaseCutLob(int I,int J);
    void LaunchAlleyOop(int I,int J,const FAlleyOopPlan& Plan);
    void RecoverTurbo(FHooper& P,float Dt) const;
    FAlleyOopPlan SolveAlleyOop(int I,V2 Aim={},int Requested=-1,bool HumanCut=false) const;
    float AlleyChance(int I,bool Screened,int Target=-1,float PosterEdge=-1.f) const;
    bool AlleyLane(int I,int Target=-1,int Ignore=INDEX_NONE,bool SetOnly=false) const;
    float ForecastAlleyFlight(int I,int Dunker,const FAlleyOopPlan& Plan,const FAlleyDefense& Defense) const;
    bool AlleyBlock(int J,float At) const;
    bool StartAlleyOop(int I,V2 Aim,int Requested=-1);
    bool AdvanceAlleyOop();
    // One visual history across all finishers. Start resets it with the match.
    FName LastLayTake;
    FRandomStream DunkRolls;
    FFinishHistory FinishHistory;
    FRandomStream LayVisualRolls;
    int LastDunk[MaxPlayers]={-1,-1,-1,-1,-1,-1}, DunkIndex=-1, DunkActor=-1;
    V2 DunkStart{}, DunkDir{};
    float DunkRunRate=1, DunkEntrySpeed=0;
    void SetDunkEntry();
    V2 DunkEntryOffset(double At) const;
    float DunkProgress(float U) const;
    // A scoring Ultimate can use the ordinary power timing and travel.
    // Keep the Ultimate bit for the meter, counters, hit and score.
    bool SwingUltimate() const { return Ultimate && IsPlayer(Caller) && Data[Caller].UltimatePrimary=="BreakawaySwing"; }
    const PowerDunks::FTiming* DunkTrack() const { return PowerDunks::Timing(DunkIndex); }
    FRandomStream Rand, HandleRolls, BiteRolls, ReadRolls;
    // One released stroke. A spin request does not imply a received ball.
    struct FApproachStroke {
        int I=-1;
        bool Left=false, Requested=false, Caught=false;
        V2 Origin{}, V{}, Grip{};
        // ContactFraction replaces the unused G5 Floor slot. It belongs to
        // the crossing step even when later step sizes differ.
        double Z0=0, T=0, ContactFraction=0, V0=0, GripZ=0, GripVz=0, Age=0;
        // Two ordinary samples, independent of the selected action.
        int Previous=-1;
        bool Valid=false, Side=false;
        // After receipt Last/LastZ and Step describe the latest centre interval.
        V2 Last{}, Incoming{};
        double LastZ=0, Secant=0, Step=0, Phase=0, Hz=0;
    } Stroke;
    bool ApproachBall(float Dt,V2 Before,float BeforeZ,bool WasDribbling);
    CarryBounce::FBeat DribbleBeat;
    // Scratch-only physical channel. Deliberately separate from input/retreat ownership.
    struct FSplitStudy {
        int I=-1, Stage=0;
        bool Left=false;
        float Age=0, Drop=0, Rise=0;
        V2 V{}, Contact{}, Launch{}, Exit{};
        float Gap=0, Side=0, ReturnGap=0;
        float ContactZ=0, IncomingZ=0, Started=0, LaunchZ=0, Vz=0;
        CarryBounce::FBeat Motor{}; bool MotorLeft=false, MotorDribbling=false;
        bool Miss=false;
    } Split;
    struct FFreeBeat {
        int I=-1;
        bool Left=false, Rising=false;
        V2 Origin{}, V{};
        double Z0=0,T=0,Floor=0,V0=0;
        double Sample(V2& xy, auto& z) const {
            const double b=Rising?0.:FMath::Max(0.,T-Floor), a=T-b;
            xy=Origin+V*(a+.90*b);
            z=Z0+a*(V0-4.905*a)+b*(.77*(9.81*Floor-V0)-4.905*b);
            return b>0?.77*(9.81*Floor-V0)-9.81*b:V0-9.81*a;
        }
    } FreeBeat;
    int PalmOwner=-1;
    bool PalmLeft=false;
    bool LowReach(int I, bool Left, double Vz, double Load) const;
    bool StrokeStep(float Dt);
    CarryBounce::FTurn CarryTurn;
    // A contact stops the feet immediately. Keep the incoming release rate
    // until the same bounce reaches its receiving hand.
    struct FShieldBounce
    {
        int Carrier=-1;
        float Speed=0, UntilGrip=0;
    } ShieldBounce;
    HandleRhythm::FClock HandleBeat;
    bool Dribbling=false, GatheringLoose=false;
    bool CatchDribbleAvailable=false, CatchPumpPlanted=false;
    FName LooseMove;
    float LooseVelocityZ=0;
    struct FBoxLine
    {
        int Points=0, Dunks=0, Steals=0, Ultimates=0, Blocks=0, Assists=0, Rebounds=0;
        int FieldGoals=0, Attempts=0, Threes=0, ThreeAttempts=0;
        void Shot(bool Made, bool Three)
        {
            ++Attempts;
            FieldGoals+=Made;
            ThreeAttempts+=Three;
            Threes+=Three && Made;
        }
    };
    bool ReboundAvailable=false;
    FBoxLine BoxScore[MaxPlayers]{};
    int Score[2]{}, Opening = 0, Team = 0, Owner = 0, Selected = 0, Human = 0, Points = 0, Last = 0,
                    Star = -1, Actor = 0;
    // Preserve sub-tick precision across 5,400 float steps without changing the HUD API.
    double RegulationResidual=0, LiveResidual=0;
    float Time = 0, Clock = 0, Elapsed = 0, Duration = 0, Live = 0, Freeze = 0, Flash = 0, Shake = 0,
          Notice = 0, Pop = 0, TickCue = 0, Distance = 0;
    int OT = 0;
    float OvertimeSeconds = 60.f;
    bool Made = false, RimHit = false, BlockedAttempt = false, Perfect = false;
    EPlay Phase = EPlay::Inbound;
    V2 Ball{}, Origin{}, Goal{};
    float Z = 0;
    FString Message, Banner, Reason;
    int Id = 0, Passer = -1;
    int PassReceiver=-1, RelayReceiver=-1;
    // Keep the selected defender until the player asks to switch. On
    // offense FollowReceiver always follows the teammate securing the ball.
    bool ManualDefense=false;
    int TurboAimOwner=-1;
    ETurboFocus TurboFocus[2]{};
    // One 3v3 policy for every host. Tests and replay controls can still
    // turn individual rules off without changing the next match.
    bool FirstStepEnabled=TeamSize==3;
    bool PlayThroughScreens=TeamSize==3;
    bool LateClockFades=TeamSize==3;
    int PossessionReceiver=INDEX_NONE;
    int Initiator=INDEX_NONE; // AI preference for this possession, independent of the current owner.
    double CatchBoundaryUntil=-1;
    bool ProtectCatch(int I) const
    {
        return Phase==EPlay::Carry && I==Owner && I==PossessionReceiver &&
            Live+LiveResidual<=CatchBoundaryUntil+1.e-6;
    }
    // A queued rim attack still uses the dribble motor until the gather.
    // Keep that approach and the subsequent authored steps on the same inset.
    bool ProtectCarrier(int I) const
    {
        if (Phase==EPlay::Tell && IsPlayer(Caller) && UltimateDunks(Data[Caller].UltimatePrimary))
            return I==Owner || I==RelayReceiver;
        if (I!=Owner) return false;
        if (Phase==EPlay::Dunk) return Ultimate;
        if (Phase!=EPlay::Carry) return false;
        const auto& P=A[I];
        return ProtectCatch(I) || P.RimPress>0 || P.Lay>0 || (P.Hold>0 && P.Finish==EFinish::Lay);
    }
    int InboundHandler=-1; // First carry after a dead ball. Cleared on the next gain.
    bool CanReceive(int J) const { return IsPlayer(J) && !A[J].Down && !OffCourt(J); }
    void FollowReceiver(int J)
    {
        if (Human>=0 && TeamOf(J)==Human) Selected=J;
    }
    int PassChoice(int I,V2 Aim={},int Requested=-1) const;
    int CommandReceiver(int I,const FCommands& Input) const;
    int SwitchChoice(int I,V2 Aim) const;
    int UltimatePartner(int I,V2 Aim) const;
    bool UltimateBindsMark(int I) const { return IsPlayer(I) && Data[I].UltimatePrimary=="PivotSpinDunk"; }
    int NearestOpponent(int I,bool LastTie=false) const;
    FSlots ActionOrder(bool DefenseFirst) const;
    // Break ties with the same slot on the opposing team first.
    FSlots RivalOrder(int I) const
    {
        auto Result=Opponents(I);
        if (!Result.IsEmpty()) Result.Swap(0,I-First(TeamOf(I)));
        return Result;
    }
    TArrayView<FHooper> ActiveAthletes() { return MakeArrayView(A,PlayerCount()); }
    TConstArrayView<FHooper> ActiveAthletes() const { return MakeArrayView(A,PlayerCount()); }
    float TeamReach[2]{}, RejectTime = 0, Attempt = 0, After = 0, ShotRating = 0, DeepPenalty = 0;
    struct FTrapPressure {
        int Handler=-1, Lead=-1, Helper=-1;
        float Age=0;
    } Trap;
    // Continuous containment outlasts the one-shot helper reach window.
    struct FContainment {
        int Handler=-1, First=-1, Second=-1;
        float Age=0, Next=.65f, GapS=0;
        bool Includes(int I) const { return I==First || I==Second; }
    } Containment;
    void TrackContainment(float Dt);
    bool TrapPair(int Lead,int Helper) const;
    bool TrapContact(int I) const;
    void UpdateTrap(float Dt);
    void PokeLoose(int I);
    V2 Ghost{}, ReboundSpot{};
    bool BounceFlight=false, LobFlight=false;
    bool Ultimate = false, ManualUltimate = false, Paused = false, Bank = false;
    enum EAward
    {
        Make = 1,
        Assist = 2,
        Timing = 4,
        Stop = 8,
        Board = 16,
        ForcedStumble = 32,
        OffensiveBoard = 64,
        ContestCredit = 128,
        ScreenAssist = 256,
        SupportPlay = 512,
        FirstTrioCredit = 1024,
        PlayCredit = 2048
    };
    void Award(int I, int Category, int Amount);
    void Change(int Side, bool Overtime = false);
    void Beat(int I);
    void Reject(int I, FString Why);
    bool Facing(const FHooper &P, V2 To) const;
    bool Sweep(int I, V2 Delta, float Dt, bool Probe = false);
    bool Rising() const;
    bool AnswersTell(int I) const;
    // Negative once the offense has established frontcourt control.
    static constexpr float AdvanceLimitS=8.f;
    float BackcourtLeft=-1;
    bool MadeBackcourt=false;
    // The possession began with a made-basket inbound. A change of sides or other restart clears it.
    bool MadePossession=false;
    // The live shot is Tremor Hook. Shares the padding of the bools above; FMatch must not grow.
    // Rows arrive without cards. Nobody holds an Ultimate until a plugin deals one, so no rule or
    // AI read can react to one that isn't in play. See examples/roster.
    bool HasUltimate(int I) const { return IsPlayer(I) && !Data[I].UltimatePrimary.IsEmpty(); }
    // Live time a charged Ultimate started waiting: when it filled or at its team's last live stop. -1 uncharged.
    float UltimateWaitAt[MaxPlayers]={-1.f,-1.f,-1.f,-1.f,-1.f,-1.f};
    static constexpr float PickSixFallbackS=60.f;
    // Pick Six after a long wait with no live stop: a made-basket possession once the inbound gate releases.
    bool PickSixFallback(int I) const;
    bool WaitingForInbound(int I) const;
    bool CanUltimate(int I, V2 Move) const;
    // A person drives this athlete: the selected athlete, or an occupied local seat.
    bool HumanControlled(int I) const { return (Basics || LocalTeams) ? !Cpu[I] : I==Selected; }
    bool HumanGreens(int I) const { return SeatRules[I].HumanGreens && HumanControlled(I) && !Ultimate; }
    // A controller owns defensive spending for the entire side, even while
    // switching players. Spectating hands those decisions back to the CPU.
    bool RequiresDefensiveUltPress(int I) const
    {
        const int Side=TeamOf(I);
        if (Side==Team) return false;
        if (!Basics && !LocalTeams) return Side==Human;
        for (int J:TeamPlayers(Side)) if (!Cpu[J]) return true;
        return false;
    }
    bool AutoUltimate(int I) const { return HasUltimate(I) && !HumanControlled(I) && !RequiresDefensiveUltPress(I) && Data[I].Trigger=="Auto"; }
    // A manual scoring press can use a card's optional ManualZone. Possession
    // and role always apply. Receiver and shot-track requirements are separate.
    bool PressAnywhere(int I) const { return IsPlayer(I) && Data[I].UltimatePoints>0 && HumanControlled(I); }
    // Latch control at the accepted press. A later switch must neither
    // expose a manual windup nor protect a CPU teammate's move.
    bool ProtectedTell() const { return Phase==EPlay::Tell && Caller==Owner && (ManualUltimate || (IsPlayer(Owner) && (ShotSetup[Owner] || Data[Owner].UltimatePrimary=="ProtectedDunk"))); }
    // Scoring Ultimates built on a scripted pass: Return to Sender, Ricochet and Air Mail.
    static bool PassUltimate(const FString& Kind) { return Kind=="PartnerMonsterDunk" || Kind=="BlindGlassLob" || Kind=="SplitLaser"; }
    // Activation range is separate from the takeoff limit. Use a radius
    // so a baseline or corner approach cannot bypass the foul line.
    // The compact court's line is 4.6 m from baseline, rim inset 1.5 m.
    static constexpr double DunkPlantM=3.0;
    static constexpr double DunkGatherM=2.8;
    bool InsideDunkPlant(V2 At) const { return InsideDunkArc(At) && V2::Distance(At,Rim(Team))<=DunkPlantM; }
    double UltimatePlantExtra(int I) const
    {
        return FMath::Clamp(double(Data[I].UltimatePlantExtraM),0.,FMath::Max(0.,double(ThreeLine())-DunkPlantM));
    }
    bool InsideUltimatePlant(int I,V2 At) const
    {
        return InsideDunkArc(At) && V2::Distance(At,Rim(Team))<=DunkPlantM+UltimatePlantExtra(I);
    }
    float DunkRunDuration=0, DunkRunAge=0;
    // Accelerate into a running dunk from the incoming catch or stride.
    float DunkRunRamp=0, DunkRunAlong=0;
    // Short, oblique pickups carry the live bounce and the outside step.
    bool DunkRunPickup=false, DunkRunCarry=false;
    V2 DunkRunBend=V2::ZeroVector;
    void SetRunningTell();
    bool RunningToDunk() const { return Phase==EPlay::Tell && DunkRunAge<DunkRunDuration; }
    // A lob receiver cuts to the same gather circle before release.
    V2 UltimateCatchSpot(V2 At) const;
    static constexpr float UltimateCutWaitS=1.25f;
    // The press gate: an Ultimate press this tick fires. Commit and FCardState::CanFire (the floor icon's
    // "press now" pulse) both read it, so the icon never pulses for a press that would be refused.
    bool CanFireUltimate(int I, V2 Move) const { return Time>0 && !LegendaryFrozen() && CanUltimate(I,Move); }
    // 19 Dec (director, 3v3): a pass into an Ultimate slam is never thrown from the backcourt.
    bool InFrontcourt(V2 At) const { return At.X*Rim(Team).X>0; }
    // A catch preview can test its location before the actor owns the ball.
    enum class EActivationBlock : uint8
    {
        None, Invalid, OnDefense, OnOffense, NeedsBall, HasBall, Backcourt,
        OutsidePaint, OutsideArc, InsideArc, PastBand, TooClose, TooFar
    };
    FUltimateActivation ActivationFor(int I) const;
    int ActivationSide(int I) const;
    EActivationBlock UltimateRoleBlock(int I) const;
    EActivationBlock UltimateLocationBlock(int I, V2 At) const;
    EActivationBlock UltimateStartBlock(int I) const;
    bool UltimateLaunchSpot(int I) const { return IsPlayer(I) && UltimateLocationBlock(I,A[I].P)==EActivationBlock::None; }
    // Near end of a carrier's Ultimate band. In 3v3 the arc caps Ankle Tax at 6.1 m, so it starts wherever a
    // Lights Out finish fits (about 5.9 m) instead of its shared 6 m minimum.
    bool UltimateNear(int I, double R) const;
    // Dead Angle's lane geometry, shared by CanUltimate and the AI's outlet read.
    bool LaneCutCovers(int I, V2 Start, V2 From, V2 End) const;
    // Short lowercase reason a charged Ultimate cannot fire now. Empty exactly when
    // CanUltimate(I,Move) is true: it explains that check and never decides legality.
    FString UltimateBlocker(int I, V2 Move) const;
    bool Commit(int I, V2 Move);
    void TracePlay(const TCHAR* Stage,int I) const;
    void ReleaseUltimate();
    bool Basics = false, Oop = false, OopFinish = false, Put = false, Fading = false, Scoop = false,
         Contested = false, ScreenHit = false;
    int Leader = -1, Reserved = -1, NextReceiver = -1;
    float HoldFrame = 0, ChancePct = 0, Odds = 0, PickU = 0, BlockGap = 0, ScreenWait[2]{}, Draw = -1,
          Carom = 0, PassRate = 0, LooseZ = 0;
    FCommands Script[MaxPlayers];
    bool Cpu[MaxPlayers]{};
    bool LocalTeams=false; // One input stream per occupied athlete slot.
    void Matchups(int Receiver);
    bool Open(int I) const;
    EFinish Choose(int I, const FCommands &C) const;
    const FStepBackProfile* StepBackProfile(int I,V2 Stick) const;
    V2 StepBackTarget(int I,const FStepBackProfile& Profile) const;
    void BeginStepBack(int I,V2 Stick,bool CardHop);
    void AdvanceStepBack(int I,float Dt,bool CardHop);
    bool ShotContested(int I,V2 At,bool Jumper) const;
    FVector ShotSocketOffset{};
    FString Preview(int I, const FCommands &C) const;
    bool Window(int I,float Ahead=0) const;
    bool Wide(int I,float Ahead=0) const;
    bool CanPoke(int I,V2 At,float Ahead=0,bool Rush=false) const;
    float HandleLossPct(int I) const;
    bool CanChain(int I) const;
    bool AtChainCancel(int I) const;
    void ReturnCross(int I);
    FSpinGesture Gestures[MaxPlayers];
    void ReadStick(int I,V2 Stick,float Dt,bool Keyboard,FCommands& C);
    FName SpinClip(int8 Spin,bool Repeat) const;
    V2 SpinDirection(int I,int8 Spin) const;
    void SelectSpin(int I,int8 Spin);
    V2 HandleDelta(const FHooper& P,float From,float To) const;
    void ActivateSig(int I,SigMoves::EMove Move,float Reserve=0);
    // Signature Move loadout: an equipped override (future loadout or unlock), else the hero's default.
    SigMoves::FSlots SigEquip[MaxPlayers];
    bool SigEquipped[MaxPlayers]{};
    SigMoves::FSlots SigSlots(int I) const { return SigEquipped[I] ? SigEquip[I] : SigMoves::Defaults(Data[I]); }
    // The authored dribble behind player I's Signature handle, if it can start from the current hand.
    const SigMoves::FMove* SigDribble(int I) const;
    void AddSigTimings();
    void StartCross(int I,V2 Flick,bool Chained,bool PreviewOnly=false,int8 Spin=0,bool TurboHeld=false,SigMoves::ETake Take=SigMoves::ETake::Auto,bool DirectBetween=false);
    void StartLay(int I,FName Clip,bool Chained);
    void BeginHandle(int I,bool Chained);
    bool RollHandle(int I,float Before,float After);
    bool TryChain(int I,const FCommands& C,SigMoves::ETake Take=SigMoves::ETake::Auto);
    bool BufferChain(int I,const FCommands& C,SigMoves::ETake Take);
    void AdvanceChain(int I,float Dt);
    void BranchTravel(int I,const FHandleBranch& Branch,float From,float To);
    void HandleShot(int I, FCommands C, float Dt, bool AtCatch=false);
    void AdvanceLay(int I,bool Release,float Dt);
    void CrossMove(int I, float Dt);
    V2 Lead(const FHooper &Q) const;
    const TArray<float>& PickWindows(bool Lob,bool Bounce,bool Jump) const;
    FPostRules PostRules;
    float PostEdge(int I,int Defender) const;
    float PostYield(int I,int Defender) const;
    void TryPostShove(int I,int Defender,V2 Dir);
    bool PostUp(int I,const FCommands& C,float Dt);
    struct FPassFacing
    {
        float SecureS=.10f, BlendS=.10f, WrapS=.083333f, WrapDeg=120, ToleranceDeg=15, ChestDeg=45, HipLagDeg=36;
    } PassFacing;
    void RefreshScreenPass(int Receiver,bool Setter=false);
    FPassRelease ReleaseLane;
    FRandomStream PassRolls;
    FPassSpill Spill;
    V2 TipEscapeTarget{};
    double TipEscapeUntil=-1;
    bool OverheadLane(int I,V2 Target) const;
    FPassRelease ReadRelease(int I,V2 Target,bool Overhead=false,bool High=false) const;
    void SpillPass(int Touch,V2 Normal,bool Tip);
    bool ScreenFlight=false;
    void ReportFramePass(int I,const TCHAR* Result,int Defender=INDEX_NONE) const;
    float DeliverySpeed(int I,V2 Target,bool Lob=false,bool Bonus=false) const;
    float PickReach(int I,int Defender,bool Swipe=false,bool Bonus=false) const;
    double PlacementError(int I,double Miss,bool Lob) const;
    bool IsBouncePass(int I,V2 Target) const;
    void OrientForPass(int I,const FCommands& Input,float Dt);
    void BeginPass(int I, bool Lob, V2 Aim={}, int Requested=-1, bool PlainLob=false, bool Jump=false, bool Overhead=false);
    static constexpr float JumpPassReleaseS() { return .10f; }
    static constexpr float JumpPassClipS() { return .60f; }
    bool CanJumpPass(int I) const;
    bool TryJumpPass(int I,const FCommands& C);
    void AdvanceJumpPass(float& Dt);
    bool JumpFlight=false, HighOutlet=false;
    float JumpReleaseLift=0;
    bool StartCatchFinish(int I,const FCommands* Direct,float Dt);
    void PassFlight(float U, float Dt, const FCommands* Direct=nullptr);
    float BoardReach(int I,float Lift,float Gap=0) const;
    void Glass(float Dt);
    void ClearGlass();
    void Secure(int I);
    float Radius(int I) const;
    FString UltHint(int I) const;
    void Spend(int I, float Cost);
    bool LivePlay() const
    {
        return !Paused && Phase != EPlay::Inbound && Phase != EPlay::Final && Time > 0 && Live > 0;
    }

    // Optional per-seat overrides set by product plugins. Forecasts copy the
    // current values without executing the plugins. Start resets all seats.
    struct FSeatRules
    {
        bool ForceSpin=false, ForceFade=false, UninterceptablePass=false;
        bool GuaranteeOpenGreen=false, ShootingWindowScale=false, HumanGreens=false;
        float PassReachScale=1;
        float SpeedScale=1, AccelScale=1, MinLaunchSpeed=0;
        bool NeedsPost=false, KeepHookMomentum=false;
        // Optional running hook trajectory in seconds from gather start.
        struct FHookFlight {
            float Plant=0, Rise=0, PeakM=0, Release=0, Recover=0;
            float Land() const { return Plant+2*Rise; }
            float Span() const { return Release+Recover; }
        } HookFlight;
        float MinSetupS=0;
        float DeepExtraM=0, CloseBonus=0, PlantExtraM=0;
        float FadeBonus=0, SprintSpeedScale=1, SprintCostScale=1;
        float ScreenDownS=0, ScreenPassBonus=0, PostShoveChance=0;
        int HandleMode=0, ShotMode=0, PassMode=0, SprintMode=0;
        float HandlePower=0, ShotPower=0, PassPower=0, SprintPower=0, BlockPower=0, StealPower=0;
    } SeatRules[MaxPlayers];
    struct FSeatEvents
    {
        int JumpMakes=0, OffensiveBoards=0, ExtendedPlants=0;
        float FakeAge=0, FakeSpan=0;
        int FakePartner=INDEX_NONE;
        bool PairedBump=false;
        float LastPostPush=-100;
        int ScreenDown=0, ScreenPass=0, PostShove=0;
        int Handle=0, Shot=0, Pass=0, Sprint=0, Block=0, Steal=0;
        float SprintAge=0, BurstCooldown=0;
        bool SprintHeld=false, GearHandle=false;
        int ScreenPassId=INDEX_NONE, ShoveRolls=0;
    } SeatEvents[MaxPlayers];
    bool ProtectedPass(int I) const
    {
        return IsPlayer(I) && SeatEvents[I].ScreenPassId==Id && SeatRules[I].ScreenPassBonus>0;
    }
    void CompleteScreenPass(int I)
    {
        if (!ProtectedPass(I)) return;
        SeatEvents[I].ScreenPassId=INDEX_NONE;
        ++SeatEvents[I].ScreenPass;
    }
    FMatchPlugins Plugins;
    // Call after Start, which clears the previous match's plugins.
    FMatchPlugin& Attach(std::unique_ptr<FMatchPlugin> Plugin,uint8 Seats=AllSeats)
    {
        auto& Added=Plugins.Add(std::move(Plugin));
        Added.Seats=Seats;
        Added.Begin(*this);
        return Added;
    }

    void Load(const FName *Lineup = nullptr);
    void Start(int Side, int Seed, const FName *Lineup = nullptr, int MatchLength = 0, bool ForceAI = false,
               const FString& ArenaName = FString(), int JoinedSides=0);
    void ApplyCourt(const FString& ArenaName);
    float CourtScale = 1.f;
    // T.Arc remains the authored range for shot penalties and special moves.
    float ThreeRadiusM = 0.f, CornerThreeM = 0.f;
    float ThreeLine() const { return ThreeRadiusM > 0 ? ThreeRadiusM : T.Arc * CourtScale; }
    bool MayDunk(int I,bool HasContest=false) const
    {
        if (SeatRules[I].ShotMode==4 && !Ultimate) return true;
        const int Preference=Data[I].Style.Dunk;
        if (Preference<=0) return false;
        if (Preference<100)
        {
            // Same choice for forecasts, the gather and contact. Never advance match RNG.
            const uint32 Key=HashCombineFast(uint32(Audit.Seed)^0x44554e4bu,uint32(Id)*8u+uint32(I));
            if (FRandomStream(int32(Key)).FRand()*100.f>=Preference) return false;
        }
        if (Data[I].Finish>=65) return true;
        // A weaker finisher needs an open lift and enough reach to get
        // the ball over the rim. The display model has no say in the read.
        if (HasContest || Data[I].CourtInches()<=0 || !Open(I)) return false;
        return BoardReach(I,T.JumpLift+Data[I].VerticalBonusM())>=T.RimHeight+.01*CarryBounce::RadiusCm;
    }
    // The lane extends from the baseline to the same stripe used by help defense.
    static constexpr double KeyLengthM=4.6, KeyHalfWidthM=2.35;
    bool InPaint(V2 At,int Side) const
    {
        const double Depth=T.Length*.5-(Side ? -At.X : At.X);
        return Depth>=0 && Depth<=KeyLengthM && FMath::Abs(At.Y)<=KeyHalfWidthM;
    }
    bool StrictlyInsideArc(V2 At,int Side) const
    {
        const V2 Hoop=Rim(Side);
        return At.X*Hoop.X>0 && V2::Distance(At,Hoop)<ThreeLine()-UE_DOUBLE_SMALL_NUMBER &&
            (CornerThreeM<=0 || FMath::Abs(At.Y)<CornerThreeM);
    }
    // Takeoffs and lob releases exclude the line itself, unlike field-goal scoring.
    bool InsideDunkArc(V2 At) const { return StrictlyInsideArc(At,Team); }
    bool BeyondThree(float Range, float LateralM) const
    {
        return Range > ThreeLine() || (CornerThreeM > 0 && FMath::Abs(LateralM) > CornerThreeM);
    }
    V2 Rim(int Side) const
    {
        return V2((Side ? -1 : 1) * (T.Length / 2 - T.RimInset), 0);
    }
    V2 Bound(V2 P) const;
    V2 OrbitalSpot() const;
    float CrewTime=0;
    float Height(int I) const;
    int Value(float Range, bool Dunk, float LateralM = 0.f) const
    {
        return Dunk || !BeyondThree(Range, LateralM) ? T.Inside : T.Outside;
    }
    void Event(FString Msg, int I, bool Impact = false);
    // Dead-ball motion stays outside the regulation clock.
    float PickupS=.1f, ResetS=.66f, Restitution=.76f, ResetAge=0, FallSpeed=0, RollSpeed=0;
    bool Resetting=false,ScoredReset=false,BoundaryReset=false;
    // A committed finish can clear its runout before the score reaction ends.
    bool ScoreRunout=false;
    void SetBoundaryDefense();
    V2 Formation[MaxPlayers]{};
    void Restart(int Side, bool Out = false, bool AfterMake = false, bool DeadBall = false);
    struct FInboundRead
    {
        int OutletGuard=-1;
        bool Called=false;
        int8 PressSpare=-1;
        bool Press=false;
        bool Fixed=false; // Respect an explicit NextReceiver in a scripted restart.
        float Wait=0;
        struct FOutlet { float Left=0; V2 Spot{}; } Primary, Wing;
    } InboundRead;
    void SelectOutlet();
    void InboundMotion(float Dt,const FCommands* Direct=nullptr);
    void Gain(int I);
    void Break(int I);
    void Basket();
    void Horn();
    void BeginLoose(int Touch, bool Iron);
    void Loose(int Touch, bool Iron);
    void Steal(int I);
    float PosterAge=0, PosterMarginPct=5, PosterReachM=1.35f;
    int PosterDunker=-1, PosterDefender=-1, Posters=0;
    bool PosterLocked=false, PosterMonster=false;
    int PosterVariant=-1;
    V2 PosterDirection{};
    float PosterElapsed=0, PosterStart=0, PosterRecovery=0, PosterSlamAt=0;
    bool PosterFuel(float Attack, float Defense) const
    {
        return Attack>Defense && Attack-Defense>=T.MaxTurbo*PosterMarginPct*.01f;
    }
    bool TryPoster(int Defender,bool HandContact=false);
    void Launch(int I, int Planned=INDEX_NONE, bool CuttingForLob=false);
    void Shoot();
    static V2 BlockDrift(V2 Approach) { return Approach*.70; }
    bool MomentumBlock(int I) const {
        return !Ultimate && SeatRules[I].BlockPower<=0 &&
            !Alley.Valid() && Runout[I].Kind==FRunout::None;
    }
    void BeginJump(int I,V2 Direction,float Dt,bool Forced,V2 Approach={});
    void AdvanceFinish(float Dt);
    void UltimateReaches(float Dt);
    void SeekFinish(int I,float Age);
    void Act(int I, FCommands C, float Dt);
    bool SecondEffort(int I,const FMatch& View,FCommands& C);
    void StartPutback(int I);
    void Step(float Delta, FCommands Input);
    void Travel(float Dt, const FCommands* Direct=nullptr);
    double VerticalPlant(int I) const {
        const auto& P=A[I];
        const int Delta=FMath::Clamp(Data[I].Vertical,0,99)-70;
        if (Delta>0 && (P.Velocity|(Rim(Team)-P.P).GetSafeNormal())<T.DriveSpeed) return 0.;
        return .02*Delta;
    }
    bool InsideSeatPlant(int I,V2 At) const
    {
        return InsideDunkArc(At) && V2::Distance(At,Rim(Team))<=DunkPlantM+VerticalPlant(I)+SeatRules[I].PlantExtraM+1.e-7;
    }
    double SeatRadius(int I) const { return T.DunkRadius+FMath::Max(0.,VerticalPlant(I))+SeatRules[I].PlantExtraM; }
    bool InShotModeRange(int I) const
    {
        const auto At=A[I].P;
        switch (SeatRules[I].ShotMode)
        {
            case 1: return V2::Distance(At,Rim(Team))<=4.;
            case 2: return V2::Distance(At,Rim(Team))<=PostRules.HookM;
            case 3: return V2::Distance(At,Rim(Team))<=3.;
            case 4: return InsideSeatPlant(I,At);
            default: return true;
        }
    }
};

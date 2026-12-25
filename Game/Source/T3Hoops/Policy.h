#pragma once
#include "TrioMotion.h"
#include "AIHelpDefense.h"
#include "AIJumpPass.h"
#include "SetPlay.h"
#include "AIScreenUse.h"

// Public samples contain only visible pose and game state. No RNG or controller state.
struct FCourtSample
{
    FHooper Player[6];
    V2 Ball{}, From{}, To{}, Carom{};
    EPlay Phase{};
    int Receiver = -1, HeldHandler = -1, HeldDefender = -1;
    int Id = 0, Owner = 0, Selected = -1, Leader = -1, Reserved = -1, Passer = -1, Score[2]{};
    float At = 0, Clock = 0, Time = 0, Elapsed = 0, Duration = 0, Rate = 0, Transition = -1, Reach[2]{};
    FPassRelease ReleaseLane;
    FPassSpill Spill;
    float SpillHeight=0;
    bool ScreenFlight=false, LobFlight=false, BounceFlight=false;
    bool PlainDribble = false;
    bool OutletCall = false, Sky = false, OopFinish = false, PosterLocked = false;
    float BlockAt = -100;
    int OT = 0;
    bool Ultimate = false, Bank = false, Lay = false, Fade = false;
};
struct FShotGrade
{
    float Pct = 0, Rating = 0, Deep = 0;
    enum class EBand : uint8 { Untimed, Early, Good, Perfect, Late };
    EBand Band = EBand::Untimed;
    bool Bank = false;
    const TCHAR* TimingLabel() const
    {
        switch (Band)
        {
        case EBand::Early: return TEXT("EARLY");
        case EBand::Good: return TEXT("GOOD");
        case EBand::Perfect: return TEXT("PERFECT");
        case EBand::Late: return TEXT("LATE");
        default: return TEXT("");
        }
    }
    int Points = 0;
};
struct FLook
{
    FCommands Cmd;
    float EV = 0, Utility = -1, Floor = 0, Hold = 0, Release = 0, Range = 0, Probability = 0, Risk = 0;
    int Points = 0;
    bool Hopeless = false;
    EFinish Finish = EFinish::Jumper; // The finish the press would leave with.
    bool Contested = false, OpenThree = false; // Projected release, including earned space.
};
struct FIntent
{
    FCommands Edge;
    bool CalledPick = false;
    int PickSide = 0; // Signed side of the manual pick, zero for automatic sets.
    bool ChooseHip = false;
    float PickUntil = 0;
    float ChosenAt = -1;
    int ChoiceMark = -1;
    ERoute ChoiceRoute = ERoute::Space;
    bool PressureAssist = false;
    bool SawPlainDribble = false;
    V2 PressureStick{};
    // On-ball read from the last perceived dribble. Zero depth leaves
    // transition, help and scripted closeouts in charge of the approach.
    float GuardDepthM = 0, PullUpRisk = 0;
    bool ChaseShot = false, PlantJumper = false;
    bool FollowFake = false, SawFake = false;
    float LastPressure = -1;
    V2 PullUpSpot{};
    int FakeMark = -1;
    float ReadBiteAt = 0;
    float PickupReadUntil = -1;
    // A held post spans multiple motor ticks and ends after its first exit.
    float PostStarted = -1, SealedAt = -1;
    bool HoldPost = false;
    float RimFuel = 0, AdvantageUntil = -1;
    float RimRunUntil = -1; // Same touch only. Does not extend the defender's earned penalty.
    V2 Target{}, Arrival{};
    V2 FeedFacing{}; // Direction between passer and an available target.
    struct FArcStep
    {
        int Helper = -1;
        float At = -1;
        V2 Start{}, Plant{};
    } ArcStep;
    float ProgressAt = -1, BestRange = 100, EscapeUntil = 0;
    float NextSizeUp = 0; // Touch-local. Idling clears the physical cross timer.
    float DrawBigUntil = -1; // One invitation to follow to the arc per touch.
    V2 Escape{}, LastLane{}, Tried[2]{};
    int Escapes = 0;
    int Repeats = 0;
    float Hold = 0, Since = 0, JumpAt = -1, ReachAt = -1, Watch = 0, BaitUntil = 0;
    int Id = -1, Owner = -1, Angle = -1, Crosses = 0, Selected = -1;
    EPlay Phase = EPlay::Inbound;
    bool Urgent = false, Run = false, Stance = false, Palm = false, Bait = false, Roof = false;
    FHooper Seen[3];
};
struct FCharge
{
    int Actor;
    float Full, Fire = -1, FirstSafe = -1, FirstLegal = -1;
    void ObserveSafe(float Now)
    {
        if (FirstSafe < 0 && Fire < 0)
            FirstSafe = Now;
    }
    // FirstSafe is recorded only at an actionable decision, after the clock,
    // live trigger and delayed safety checks. Meter alone is never enough.
    bool Eligible() const { return FirstSafe >= Full; }
    bool UnusedSafe() const { return Eligible() && Fire < 0; }
    float Setup(float End) const { return (FirstSafe >= 0 ? FirstSafe : End) - Full; }
    float Response() const { return FirstSafe >= 0 && Fire >= FirstSafe ? Fire - FirstSafe : -1.f; }
    int Skips = 0;
    bool PendingSkip = false;
    int Possession = -1, Handler = -1;
    float Range = -1, CatchAge = -1;
    // Counts of delayed public reads, excluding unobserved phase changes.
    int OffRole = 0, Locked = 0, Feed = 0, Trigger = 0, Legal = 0;
    const TCHAR *Missing = TEXT("noDecision");
};
struct FUltimateAudit
{
    int Served = 0, Unused = 0, Skips = 0;
    void Count(const FCharge &C)
    {
        if (!C.Eligible())
            return;
        Served += C.Response() >= 0;
        Unused += C.UnusedSafe();
        Skips += C.Skips;
    }
    bool Fails(float MaxSkips) const { return Unused || Skips > MaxSkips; }
};
struct FMatch;
// Systematic sampling keeps small runs of eligible reads close to their
// expected count. The initial uniform offset preserves each marginal chance.
struct FBiteSampler
{
    float Offset = -1;
    bool Draw(uint32 Seed, float Chance)
    {
        if (Offset < 0)
            Offset = FRandomStream(Seed).FRand();
        Offset -= Chance;
        if (Offset >= 0)
            return false;
        Offset += 1;
        return true;
    }
};

// One shared call per delayed team read. A pass changes roles, never the trip clock.
struct FTrioCall
{
    bool BackcourtPress = false;
    bool Retreating = false;
    float SprintSeenAt = -1;
    bool MatchTurbo(float Now) const { return SprintSeenAt >= 0 && Now - SprintSeenAt >= .225f; }
    int Protector = -1, Stopper = -1, Shooter = -1;
    int PaintGuard = -1; // Inside big with priority over perimeter recovery.
    int PaintRunner = -1; // Nearest free defender when the rim is uncovered.
    int Safety = -1;
    float PickupUntil = -1;
    int InteriorCaller = -1, InteriorPartner = -1;
    float InteriorAt = -100;
    // Off-ball screen coverage lasts through the pass and first gather.
    int Cutter = -1, Setter = -1, Chaser = -1;
    float PickAt = -1, CoverUntil = -1, CommitUntil = -1, ReadAt = -1;
    int Id = -1, Handler = -1, Roller = -1, Wing = -1, Side = 1, Helper = -1;
    int Passes = 0, Screens = 0, Rotations = 0, PreviousOutlet = -1;
    float Started = 0;
    bool Switched = false;
    V2 Wide{}, High{};
};
// Presentation follows confirmed court state. No pose or cue feeds a decision.
struct FTrioMotionRequests
{
    struct FSlot
    {
        FTrioMotion::FCue Cue;
        ERoute Route{};
        float Started = 0;
        V2 Last{};
    };
    FSlot Slots[6];
    int PressedHandler = -1, PressedId = -1;
    void Update(const FMatch &M);
    void Impact(const FMatch &M, int Screener, int Guard);
    void SealBroken(const FMatch &M, int Inside, int Rival);
};

struct FBehavior
{
    HoopsAI::FSetCall Set;
    HoopsAI::FScreenUse Picks[6];
    HoopsAI::FHelpRead Help;
    HoopsAI::FJumpPassRead JumpRead;
    FTrioCall Trio;
    // Pending drive-and-kick belongs to a particular throw and possession.
    int KickId = -1, KickFrom = -1, KickTo = -1;
    float KickAt = -100;
    struct FAdvantageAudit
    {
        int Owner = -1, Id = -1, HelpTo = -1, Lost = -1;
        float HelpAt = -100, WatchUntil = -100;
        double Start = 0;
        bool Driving = false;
    } AdvantageAudit;
    struct FBringUpAudit
    {
        int Trip = -1;
        float Start = 0, Cross = -1, Drive = -1, CarryS = 0;
        double PathM = 0;
        bool Inbound = false, Done = false;
    } BringUpAudit;
    int LastOutlet[6]{-1, -1, -1, -1, -1, -1};
    FTrioMotionRequests TrioMotion;
    // Last committed attacking side persists across the per-possession plan reset.
    int Sidelines = 0, DrivesStopped = 0, LastSideline = -1;
    int PressureId = -1, PressureOwner = -1, PressureGuard = -1;
    double GuardFarS = 0, GuardEmptyS = 0, GuardHurtS = 0, GuardLowS = 0;
    double FrameLiveS[2]{}, FrameLockS[2]{};
    // Logging only: distinct exposed plain-dribble windows and their open time, by handler frame.
    int PlainWindows[2]{}, PlainOwner = -1;
    double PlainOpenS[2]{};
    bool PlainWasOpen = false;
    double GuardLiveS = 0, GuardLockS = 0, GuardGapIntegral = 0;
    float LastDrive = -1;
    double StartWing = 0;
    FName GuardClip;
    float SampleAge = 0;
    int EntrySide[6]{}, EntryId[6]{-1, -1, -1, -1, -1, -1};
    FBiteSampler BiteSampler;
    uint32 JumperAttempts = 0;
    float JumperAim = 0, JumperBase = 0, JumperErrorUnit = 0;
    // Gameplay trims its short repeat window. Keep the whole team's usage
    // separately, including attempts made by a human on this side.
    int OopCount[2]{};
    float NextOopRead[2]{};
    float OopLast[2]{-1, -1}, OopGameS = 0;
    int Possessions = 0, LastControl = -1, HalfCourt = 0, LastHalfCourt = -1;
    int Crossovers = 0, Hesitations = 0, Euros = 0, MoveLosses = 0;
    struct FSpinBand
    {
        int LastId = -1, Possessions = 0, Spins = 0;
    };
    FSpinBand SpinBands[3];
    int SkilledId = -1, SkilledPoss = 0, SkilledMoves = 0;
    int HandlerId = -1, HandlerMoves = 0, HalfCourtHandlers = 0, FullPossessionMoves = 0;
    int Moving = -1, BeforeMove = 0;
    float MoveStart = -1;
    bool ShotInFlight = false, MovingLay = false;
    int BreakId[6]{-1, -1, -1, -1, -1, -1};
    int TouchId[6]{-1, -1, -1, -1, -1, -1};
    void ReportShot(const FMatch &M) const;
    void ReportPass(const FMatch &M) const;
    void ObserveDribble(const FMatch &M);
    int Fakes[2]{}, Bites = 0, BitePoints = 0, BitePossession = -1, BiteTeam = -1;
    int PendingBite = -1;
    bool FakeVisible = false;
    int ContestedMakes = 0, ContestedMisses = 0, ContestedBlocks = 0, TotalBlocks = 0;
    int SkillReads[6][6]{};
    int Seed = 0, Coverage = 0, Attempts = 0, IntoSet = 0, Baits = 0, LatePlants = 0, Shots = 0, Low = 0,
        Late = 0, Hopeless = 0, Automatic = 0;
    int Chances = 0, Made = 0, Missed = 0, Failed = 0, Unsafe = 0, InFlight = -1, LiveSteps = 0, Snaps = 0;
    int DriveMask = 0, LastCarrier = -1, BreakOwner = -1, UnsafeOwner = -1, SkillId[6]{}, Reachable[6]{},
        Used[6]{}, FG[2][5][2]{};
    double MaxError = 0;
    V2 Expected[6]{};
    bool Tracking = false;
    struct FCourtBounds
    {
        int Samples = 0, Exits = 0, Projected = 0, Line = 0;
    } HandlerBounds, OffballBounds, PadBounds;
    bool CourtFilm = false;
    void ReportCourt() const;
    struct FPressureProbe
    {
        int Trip=-1, Handler=-1;
        V2 Start{}, Axis{};
        float Until=0;
        int Group=0;
    } PressureProbe[6];
    double PressureSeconds[4]{}, PressureMeters[4]{};
    int PressureDrives[3]{}, PressureWins[3]{};
    void CourtSample(const FMatch& M, int I, V2 At, bool Projected);
    TArray<FCharge> Charges;
    // How often each Ultimate's situation is legal while its side applies, as if charged.
    // Harness only: the meter is restored at once and CanUltimate is const.
    struct FUltLegal
    {
        float SideS = 0, LegalS = 0;
        int Windows = 0;
        bool Was = false;
        TMap<FString, float> Why;
    } UltLegal[6];
    void Legality(struct FMatch &M, float Dt);
    void Event(const FMatch &M, int I, const TCHAR *Kind, const TCHAR *Why, float Actual, float Limit) const;
    void CheckPosition(const FMatch &M, int I);
    void Decision(const FMatch &M, int I, FCommands C, float Hold);
    void Drive(const FMatch &M, int I, FCommands C, float Dt);
    void Skill(int I, int Id);
    void Fired(int I, float Now);
    void ResolveUltimateWindows(const FMatch &M);
    void FieldGoal(const FMatch &M, bool Goal);
    bool Summary(const FMatch &M) const;
};

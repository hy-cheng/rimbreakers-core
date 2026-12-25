#pragma once
#include "Match.h"

// Shot openness and meter windows (design/live/BASKETBALL_FIRST.md, "Shot openness" and "Shot meter
// windows", 18 Dec). One read for every shot type, used by the make roll, the meter, the AI and the
// shot debug line. Gameplay 8 owns the math; HUD and A21 read it. Earned space comes from
// Gameplay 9's Earned() (EarnedSpace.cpp).
namespace ShotOpenness
{
enum class EBand : uint8 { Contested, OpenIsh, WideOpen };

// Easy applies only across a human vs CPU team boundary in 3v3.
enum class EAssist : uint8 { None, Human, Opponent };
EAssist Assist(const FMatch& M, int Shooter);

constexpr float GreenPct = 5.f, RedPct = 20.f;
struct FWindows
{
    float GreenBonus = GreenPct, MistimeCost = RedPct;
    float TargetS = 0;            // Release target (hold seconds; layup elapsed seconds)
    float GreenS = 0;             // Green (Perfect) half-width around the target
    float GoodS = 0;              // Good half-width; outside it is red (Early or Late)
};

struct FRead
{
    float Team = 0;               // Graded team contest c: top + 0.6 x second + 0.3 x third, cap 1.8; at least 1.4 under containment
    float Top = 0;                // Highest single-defender contest, after earned space
    int Defender = -1;            // The Top defender, -1 if none
    int Contesters = 0;           // Defenders contesting at 0.5 or more after earned space (single, double, triple)
    float GapM = 0;               // That defender's distance to the release point at the read
    bool HandUp = false;          // That defender has a hand up
    bool WideOpen = false;        // No defender within WideOpenM and no earned window used
    bool Earned = false;          // An earned-space window reduced a contest
    const TCHAR* EarnedSource = TEXT(""); // "bites", "bites terribly", "jab", "pump" or ""
    EBand Band = EBand::WideOpen;
    FWindows Release;             // Windows as applied at the release (filled by Shoot)
    float OffsetS = 0;            // Release minus target at the release (filled by Shoot)
    float Penalty() const;        // Make-% penalty: ContestPct x Team
};

// Earned space on one defender (Gameplay 9 owns the body in EarnedSpace.cpp).
struct FEarned
{
    float Scale = 1;              // Multiplier on that defender's contest; 1 = no window
    const TCHAR* Source = TEXT("");
    float Until = 0;              // FMatch::Live when the window ends ("beaten until T"); 0 = none
};
// The one "this defender is beaten until T" read. Shot math, the HUD and the AI all call it.
FEarned Earned(const FMatch& M, int Defender);

// Contest curve (per defender facing the shooter within 60 degrees).
constexpr float FullM = .9f, ZeroM = 2.5f, HandUpM = .4f, ClosingMps = 3.f, ClosingAdd = .15f;
// Team contest (19 Dec, "Multiple defenders"): highest + 0.6 x second + 0.3 x third, capped at 1.8.
constexpr float SecondShare = .6f, ThirdShare = .3f, TeamCap = 1.8f, ContainedTeam = 1.4f, FacingCos = .5f;
// Eclipse (arm out, was -29 at 2.40 m) and Long Shadow (planted hand-up radius) fold in as boosts.
constexpr float EclipseReachM = 1.f, EclipseCap = 1.3f, ShadowCap = 1.1f;
// Make-% terms.
constexpr float ContestPct = 22.f, WideOpenPct = 5.f;
constexpr float WideOpenM = 3.f;
// The same ceiling applies to projected grades and post-grade signature bonuses.
inline float MakeLimit(const FMatch& M,int Points,const FRead& Read)
{
    return M.TeamSize==3 && !M.Ultimate && Points==M.T.Outside && Read.Band==EBand::OpenIsh
        ? 65.f : 100.f;
}
// Windows: green = (GreenBaseS + GreenPerRatingS x R) x max(GreenFloor, 1 - GreenSlope x c), x WideGreen;
// good = GoodS x max(GoodFloor, 1 - GoodSlope x c).
constexpr float GreenBaseS = .025f, GreenPerRatingS = .0006f, GreenFloor = .15f, GreenSlope = .7f, WideGreen = 1.25f;
constexpr float GoodBaseS = .150f, GoodFloor = .5f, GoodSlope = .35f, SetSquareGreen = 1.4f;

// Vertical term: how far the release sits above this defender's reach, beyond a guard's grounded jumper
// (VerticalBaseM, the pull-up socket over T.Hand). Airborne lift shortens it. Raw, before any frame credit.
constexpr float VerticalBaseM = 1.006f;
float VerticalShortfall(const FMatch& M, int Shooter, int Defender, EFinish Finish);
// One defender's contest on a release at At (0 when not facing or out of reach), before earned space.
// Distance is sqrt(gap^2 + shortfall^2) against the curve.
float Contest(const FMatch& M, int Shooter, int Defender, FVector2D At, EFinish Finish, bool* HandUp = nullptr);
// Openness of Shooter releasing at At with Finish. Humans and AI call the same read.
FRead Read(const FMatch& M, int Shooter, FVector2D At, EFinish Finish);
// A read with an assumed team contest, for AI previews that pass Grade(..., Contest) without a read.
FRead Assumed(const FMatch& M, int Shooter, FVector2D At, bool Contested);
// Timing windows for I given that read. RangeM < 0 measures from I's feet.
FWindows Windows(const FMatch& M, int I, const FRead& Open, float RangeM = -1, float LateralM = 0);
// Live openness band for the shot-meter cue: the same Read the release uses, from the shooter's feet
// (layup finish while a lay runs, jumper otherwise).
EBand LiveBand(const FMatch& M, int Shooter);
// Live timing windows for the hold in progress (HUD green band): the same Read and Windows the
// release uses, from the shooter's feet. TargetS/GreenS/GoodS are seconds of hold.
FWindows LiveWindows(const FMatch& M, int Shooter);
// Make-% term for a timed release Offset seconds from the target.
float TimingPct(const FWindows& W, float OffsetS);

// Fired in FMatch::Shoot once the make chance is final, before the shooter's state clears, with the
// exact read the roll used. Static so FMatch stays the same size. Filter on &Match: copies of FMatch
// (AI trials, tests) broadcast too.
DECLARE_MULTICAST_DELEGATE_FourParams(FOnRelease, const FMatch&, int, const FShotGrade&, const FRead&);
extern FOnRelease OnRelease;
// Fired in FMatch::Shoot when the final grade is green (Perfect), jumpers and timed layups alike,
// right after M.Perfect is set. Audio hooks the green cue here. Filter on &Match as above.
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnGreen, const FMatch&, int);
extern FOnGreen OnGreen;
}

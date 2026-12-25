#pragma once
#include "Match.h"

// One resolution per dribble move for everyone (design/CONTROLS.md, studio head 18 Dec).
// Each handle move shows a fake and a true direction. During its read window the defender's
// own commands decide the read: a stick toward the fake bites, with turbo (or a reach) it bites
// terribly; centred or following the true side stays with the handler. A reach whose contact
// lands inside the move's exposure window, on the open side, strips at a chance scaled by
// Defense vs Handle; a mistimed or wrong-side reach gives the handler the advantage.
// Human and AI defenders share this path. The AI only supplies commands, with human-like
// imperfection (reaction delay, fake reading, over-commit and timing error) tuned so that
// even ratings land near 50/25/5/20 ([DribbleRead] in DefaultGame.ini).
namespace DribbleRead
{
// AI defender tendencies at a rating gap (handler minus defender), interpolated between rows.
struct FAnchor
{
    float Gap=0;
    float ReadTrue=.8f;     // reads the true direction (stays with the handler)
    float OverCommit=.3f;   // a bite on the fake is a turbo hard commit
    float Attempt=.4f;      // after a true read, reaches in the exposure window
    float TimingSigma=.5f;  // contact error, in exposure-window widths
};

struct FRules
{
    // Shared by human and AI defenders.
    float WindowS=.28f, WindowSlope=.004f, WindowMinS=.20f, WindowMaxS=.35f;
    float CommitStick=.5f;
    float ExposureSlope=.008f, ExposureMin=.75f, ExposureMax=1.25f;
    float StripBase=.80f, StripSlope=.01f, StripMin=.30f, StripMax=.95f;
    float SigGap=6.f, PaceWeight=.25f;
    // AI imperfection only.
    float DelayMinS=.18f, DelayMaxS=.35f, Difficulty=1.f;
    // Weight on a contained (pressured, non-burst) dribble move's self-fumble chance.
    float FumbleWeight=1.f;
    // Unforced move risk tapers from full below this rating to zero at EliteHandle.
    // The free-dribble multiplier applies only outside a matchup.
    float FullFumbleHandle=40.f, FreeFumbleWeight=.25f;
    // AI only: a defender planning a steal closes to this gap while the move travels.
    float AttemptCloseM=.9f;
    // Earned space (BASKETBALL_FIRST.md "Shot openness"): the bitten defender's contest scale and
    // window by tier, and the recovery that ends it early (within EarnRecoverM and facing).
    float EarnBitesScale=.5f, EarnBitesS=.8f, EarnTerriblyScale=.2f, EarnTerriblyS=1.f, EarnRecoverM=.9f;
    float LockRead=.06f, LockAttempt=.15f, RecoverRead=.15f, RepeatAttempt=.20f;
    // The AI judges reach from what it has seen for ReachSeeS: no forecast of where the ball goes.
    float ReachSeeS=.10f;
    TArray<FAnchor> Anchors;
    // Forwards' plain dribble under lockdown (BASKETBALL_FIRST.md "Frame tuning", FRAME_BALANCE.md 1).
    // Strip percent clamp(Base + Slope*(Guard - effective Handle), Min, Max), one roll per bounce.
    float PlainWindowS=.18f, PlainEngageM=.9f;
    float PlainStripBase=8.f, PlainStripSlope=.5f, PlainStripMin=5.f, PlainStripMax=30.f;
    float PlainAttempt=.35f; // AI only: chance to time a poke at a given exposed bounce
    // 3v3 (director, 19 Dec). A move chained inside ResetGapS is clean (no repeat penalty) at a
    // chance rising smoothly with Handle: 1/(1+exp(-(Handle-CleanChainMid)/CleanChainWidth)).
    float CleanChainMid=67.f, CleanChainWidth=5.f;
    // Ball security and the bite on a clean chain rise smoothly with
    // t = (Handle - EliteHandle)/(EliteTopHandle - EliteHandle), 0 at and below EliteHandle. Effective Handle.
    float EliteHandle=80.f, EliteTopHandle=99.f;
    float EliteStripPower=4.1f;   // the in-move strip chance keeps (1-t)^EliteStripPower
    float LockMismatchGap=15.f;  // a locked-down reacher this far above the handler's Handle keeps it all
    float EliteRead=.30f, EliteCommit=.30f; // AI on a clean chain: read-true lowered, hard commit raised, x t
    float EliteOdds=20.f;        // break odds points added on a clean chain, x t
    // 3v3 (Critic b0018): a human B pressed from this fraction of a dribble move's chain point is
    // buffered and chains there (FMatch::BufferChain); an earlier press is dropped as before.
    float ChainBufferFrom=.5f;
};
const FRules& Rules();

// Handler skill minus defender skill: Handle (+ the signature edge) against Guard, with
// lateral quickness (Pace) as a smaller term.
float Gap(const FMatch& M,int H,int D);
// The read window: higher Handle shortens it, higher Defense widens it.
float WindowS(const FMatch& M,int H,int D);
// Exposure width multiplier, the same rating direction.
float ExposureScale(const FMatch& M,int H);
// Read from the same initialized crossover on the court and in the AI preview.
float CrossLossPct(const FMatch& M,int H);
// A reach inside the exposure window on the open side strips at this chance (after SecureKeep).
float StripChance(const FMatch& M,int H,int D);
// 3v3 only: the chance a dribble move chained inside ResetGapS is clean (no repeat penalty), 0-1.
// Rises smoothly with Handle; 0 in other formats.
float CleanChainChance(const FMatch& M,int H);
// 3v3 only: 0 at and below EliteHandle (80), rising linearly to 1 at EliteTopHandle (99).
float Elite(const FMatch& M,int H);
// The share of the in-move strip chance that survives elite ball security, 0-1. Rush steals
// (Steal Ultimates) never roll it; an extreme lockdown mismatch keeps the full chance.
float SecureKeep(const FMatch& M,int H,int D);
// AI defender D's chance to read the handler's current move true (stay with him); 1 minus it bites.
float ReadTrueChance(const FMatch& M,int H,int D);
FAnchor Tendency(float Gap);
// AI defenders: replace the command for this tick while the handler's move is live.
void Guard(FMatch& M,int I,FCommands& C,float Dt);
// Forwards only: the lockdown defender engaged within PlainEngageM and facing, or -1.
int PlainGuard(const FMatch& M,int H);
// Live time of the current plain-dribble floor contact.
float BounceAt(const FMatch& M,int H);
// A forward's locked-down plain dribble is exposed PlainWindowS after each bounce.
bool PlainOpen(const FMatch& M,int H,float Ahead);
// The plain-dribble strip chance, 0-1.
float PlainStripChance(const FMatch& M,int H,int D);
// Earned space: register a won read (dribble move, jab or pump) or a screen on defender J.
// Source 1 dribble, 2 jab, 3 pump fake, 4 screen. Seconds > 0 sets the window (a screen's span);
// otherwise the tier's. Refreshes, never stacks.
void Earn(FMatch& M,int J,bool Severe,uint8 Source,float Seconds=0);
// Once per step: label pump-fake bites and end windows whose defender has recovered.
void TrackEarned(FMatch& M);
// Trace a reach that lands during a dribble move: contact age, the window and why it missed.
void TraceContact(FMatch& M,int I,bool Ok);
// Harness metric line per move: "DRIBBLE OUTCOME move=<LastCross> ... outcome=<start|bites|terribly|
// turnover|held|missed>". A move with only its start line stayed; HANDLE LOSS lines are fumbles.
void Report(const FMatch& M,int H,const TCHAR* Outcome);
}

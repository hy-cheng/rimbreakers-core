#pragma once

struct FMatch;
namespace HoopsAI
{
struct FPlanRead;

// Trips keep the original roles when the ball changes hands. No pointers
// into the court snapshot survive a planning tick.
struct FSetCall
{
    int Trip = -1, Index = -1, Phase = -1, Mirror = 1;
    int Slots[3] = {-1,-1,-1};
    int Previous[2] = {-1,-1};
    // Per team, +4 for a declined opening and -1 for a called play.
    int FreelanceBalance[2] = {};
    // Off-ball spacing after a catch belongs to this matchup only.
    struct FCatchSpacing
    {
        int Handler=-1, Guard=-1, Inside=-1, Side=0;
    } Spacing;
    bool Decided = false;
    int Forced = -1; // Lab selection still uses the normal stops and reads.
    enum EBreak { Unread, Curl, PopOut, SlipInside } Break = Unread;
    int AwayTarget = -1;
    int EarlyReceiver = -1; // Target of an open entry pass, recorded before any role swaps.
    bool Manual = false;
    bool PopCatch(int Id,int I) const
    {
        return Trip==Id && Phase>=0 && AwayTarget==I && Break==PopOut;
    }
    float Since = 0, Planted = -1;
    int LastPhase=-1, Screens=0, Exchanges=0;
    bool DoubleCut=false, HighEntry=false;
    enum EExit { None, Finish, Advantage, Denied, ShortClock, Broken, Switch, OpenLook, Advance, Skill, Freelance } Exit = None;
};
void ReleaseLateSet(FMatch &Game, float NextReadS);
void UpdateSet(FMatch &Game, const FMatch &View);
bool TakeOpenShooter(FMatch &Game, const FPlanRead &Read);
bool RunSet(FMatch &Game, const FPlanRead &Read);
}

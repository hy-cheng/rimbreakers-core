#pragma once

struct FMatch;

namespace HoopsAI
{
// One decision from the delayed court, shared by all guards. A show before
// contact keeps the original marks. A rotation after contact trades them.
struct FHelpRead
{
    int Id = -1, Handler = -1, Point = -1, Helper = -1, Third = -1, Vacated = -1;
    int Screen = -1, Closeout = -1;
    // A candidate is still guarding their mark. Only Helper has left it.
    int Pending = -1;
    float LeaveAt = 0;
    bool Up = false, Called = false, Aware = false;
    bool Switched = false, HelpedDrive = false;
    float Until = 0, HoldUntil = 0;

    // Called carries the warning cue. Only the point defender's own view
    // grants the early read for navigation and switches.
    bool CanNavigate(int Guard, int Mark) const
    {
        return Screen >= 0 && Point == Guard && Handler == Mark && Aware;
    }
};

void HelpRead(FMatch &Game, FMatch &View);
bool GuardHelp(FMatch &Game, const FMatch &View, int I);
}

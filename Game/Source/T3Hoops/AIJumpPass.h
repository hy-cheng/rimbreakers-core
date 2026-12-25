#pragma once

struct FMatch;

namespace HoopsAI
{
// One delayed read per decision. Preserve the original assignments through
// the change from a held rim press to a layup or airborne dunk.
struct FJumpPassRead
{
    int Trip = -1, Handler = -1, Point = -1, AlreadyHelping = -1;
    int Mark[6] = {-1,-1,-1,-1,-1,-1};
    int Closing = 0, Helper = -1, Vacated = -1, Target = -1;
    float At = -1;
};

void ReadJumpPass(FMatch &Game, const FMatch &View, int I);
int JumpPassTarget(const FMatch &Game, int I);
}

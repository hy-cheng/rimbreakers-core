#pragma once
#include "ShotOpenness.h"

namespace HoopsAI
{
// Use the same no-dribble gather interval as the catch-and-shoot audit.
bool CatchGather(const FMatch &M, int I);
// Expected value over every possible release error. No execution draws.
FShotGrade ExpectedJumper(const FMatch &M, int I, V2 At, EFinish Finish, const ShotOpenness::FRead &Open,
                          float Planned, float Latest, bool Comet, bool ProjectedCatch=false);
float CatchShotPoints(const FMatch &M, int I, V2 At);
float LayReleaseAim(const FMatch &M, int I);
bool ReleaseJumper(FMatch &M, int I, float Dt);
}

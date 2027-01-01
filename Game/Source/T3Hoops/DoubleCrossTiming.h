#pragma once
#include "Match.h"

namespace DoubleCrossTiming
{
#include "DoubleCrossCues.inl"

// One more tick before the first pound (16 -> 17). The single, return,
// input window and defensive reads all use this same source clock.
inline float Hz() { return CarryBounce::Rate(7.f)*(16.f/17.f); }
inline float Seconds(const HandleRhythm::FTake& Take,float Frame)
{
    return (Take.EntryBeat(Frame)-Take.First())/Hz();
}

// Install in wall seconds after the legacy handle multiplier. The animation
// is in place. Travel is the motor's normalized distance along the stick.
inline void Install(FCourtRules& Rules)
{
    for (bool Left : {false,true})
    {
        const FName Clip=Left ? "OB_DoubleCross_L" : "OB_DoubleCross_R";
        const auto& Take=HandleRhythm::Takes[HandleRhythm::Find(Clip)];
        // Share only loss recovery and loose-ball physics with the existing
        // crossing toward the opposite hand. The take has its own clock and travel.
        const auto* Loss=Rules.MoveTiming.Find(Left ? "OB_Quick_R" : "OB_Quick_L");
        if (!ensure(Loss)) continue;
        FMoveTiming D;
        D.FumbleClip=Loss->FumbleClip;
        D.FumbleDurationS=Loss->FumbleDurationS;
        D.FumbleSpawn=Loss->FumbleSpawn;
        D.ForwardSpawn=Loss->ForwardSpawn;
        D.ExitMps=Loss->ExitMps;
        D.BounceRestitution=Loss->BounceRestitution;
        D.BallRadiusM=Loss->BallRadiusM;
        D.DurationS=Take.Beats()/Hz();
        D.BreakResolveS=Seconds(Take,Resolve);
        D.GatherS=Seconds(Take,Gather);
        D.ChainCancelStartS=Seconds(Take,ChainCancelStart);
        D.ChainCancelEndS=Seconds(Take,ChainCancelEnd);
        D.FumbleS=Seconds(Take,Fumble);
        D.SellS=Seconds(Take,Sell);
        D.BiteAtS=Seconds(Take,Bite);
        D.FirstExposureSStart=D.RepeatExposureSStart=Seconds(Take,ExposeStart);
        D.FirstExposureSEnd=D.RepeatExposureSEnd=Seconds(Take,ExposeEnd);
        D.bSwitchesHand=false;
        Rules.MoveTiming.Add(Clip,MoveTemp(D));
    }
}
}


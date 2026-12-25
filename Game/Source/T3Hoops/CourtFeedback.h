#pragma once
#include "CoreMinimal.h"

// Scoreboard coordinates use a 1600-wide canvas. Tuck the clock beside the
// warning for the entire tell, including the defensive input window.
namespace CourtFeedback
{
    constexpr float ClockX=554, ClockY=202, ClockScale=.66f;
    constexpr float WarningX=885, WarningY=185, Width=462, Height=82;

    struct FFumble
    {
        int Seen=0;
        float Remaining=0;
        static constexpr float Hold=1.4f;
        void Update(int Losses,float Dt)
        {
            Remaining=Losses>Seen ? Hold : Losses<Seen ? 0.f : FMath::Max(0.f,Remaining-Dt);
            Seen=Losses;
        }
    };
}

#if WITH_EDITOR
struct FMatch;
namespace CourtFeedback
{
    void StageProof(FMatch& Match,int Frame);
}
#endif

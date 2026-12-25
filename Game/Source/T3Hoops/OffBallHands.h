#pragma once
#include "Match.h"

// One visual court, outside FMatch. Only the initiating rig gets an arm layer.
struct FOffBallHands
{
    struct FCue
    {
        int Other=INDEX_NONE;
        bool Left=false, Both=false, Leaving=false;
        float Age=0, Blend=0;
        FName Clip() const
        {
            if (Both) return Left ? "DC_Jam_L" : "DC_Jam_R";
            return Left ? "DC_HandCheck_L" : "DC_HandCheck_R";
        }
    };
    FCue Cues[FMatch::MaxPlayers];
    float ReadyAt[FMatch::MaxPlayers][FMatch::MaxPlayers]{};
    bool Occupied[FMatch::MaxPlayers]{};
    float Last=-1;
    struct FSettings
    {
        float Range=1.2f, Close=1.f, Fade=.17f, Rest=1.1f;
        FSettings();
    };
    void Update(const FMatch& M);
};

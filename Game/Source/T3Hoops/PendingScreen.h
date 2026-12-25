#pragma once
#include "Match.h"

// Per device. Shoulder release keeps the tap armed, but a pass takes
// priority even on the expiry tick. Input mappings stay in the decoders.
struct FPendingScreen
{
    int Player=INDEX_NONE, Trip=INDEX_NONE;
    float Left=0;

    void Update(const FMatch& M, int I, bool Handler, FCommands& C, float Dt)
    {
        if (!Handler || M.Phase!=EPlay::Carry || C.Pass || C.CallScreen)
            Left=0;
        else if (C.ScreenEdge)
        {
            Player=I;
            Trip=M.Id;
            Left=.5f;
        }
        else if (Left>0)
        {
            if (Player!=I || Trip!=M.Id) Left=0;
            else if ((Left-=Dt)<=1.e-6f)
            {
                C.CallScreen=true;
                Left=0;
            }
        }
    }
};

#pragma once

#include "CoreMinimal.h"

struct FCourtTiming
{
    // Leave room for 30 Hz render frames. Discard long stalls before they
    // reach input, the Watch accumulator, the possession clock or animation.
    static float LiveDelta(float Dt) { return FMath::Clamp(Dt,0.f,1.f/30); }
    static double Wait(double Previous,double Now,double Step)
    {
        return Previous>0 ? FMath::Max(0.,Previous+Step-Now) : 0.;
    }
    static bool Warming(int Frames,double Seconds,bool Busy)
    {
        return Seconds<.75 && (Frames<3 || (Busy && Frames<12));
    }

    void Begin(bool Finals,bool Realtime,const FVector& Camera);
    bool Ready();
    void Pace(double Step,int Frame);

private:
    bool Warm=false, Audit=false;
    int Samples=0;
    double Started=0, FirstFrame=0, Previous=0, LastSample=0;
};

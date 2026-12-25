#pragma once
#include "CoreMinimal.h"

// All envelopes and pulse boundaries are functions of regulation time remaining.
struct FFinalCrowd
{
    float WindowS=10, PulseS=9, RoarS=5, StartHz=1.6f, EndHz=5;
    float BedDb=8, PulseDb=-3, RoarDb=3;
    int NextSecond=10, LastPulse=-1;
    bool Roaring=false, Loaded=false;

    void Load()
    {
        auto Read=[](const TCHAR* Key,float& Value,float Min,float Max)
        {
            GConfig->GetFloat(TEXT("FinalCrowd"),Key,Value,GGameIni);
            Value=FMath::Clamp(Value,Min,Max);
        };
        Read(TEXT("WindowS"),WindowS,1,30);
        Read(TEXT("PulseS"),PulseS,.5f,WindowS);
        // Shortest recorded venue finish is 7.229 s. Leave room for the tail.
        Read(TEXT("RoarS"),RoarS,.5f,FMath::Min(6.f,WindowS));
        Read(TEXT("StartHz"),StartHz,.5f,6);
        Read(TEXT("EndHz"),EndHz,StartHz,8);
        Read(TEXT("BedDb"),BedDb,0,12);
        Read(TEXT("PulseDb"),PulseDb,-24,6);
        Read(TEXT("RoarDb"),RoarDb,-24,9);
        Loaded=true;
    }

    float Progress(float Left) const { return FMath::Clamp(1-Left/WindowS,0.f,1.f); }
    float Roar(float Left) const { return FMath::Clamp(1-Left/RoarS,0.f,1.f); }
    int Pulse(float Left) const
    {
        if (Left>PulseS || Left<=0) return -1;
        const float T=PulseS-Left;
        // Integral of a linear frequency ramp. Skip missed beats on a hitch.
        return FMath::FloorToInt(T*(StartHz+.5f*(EndHz-StartHz)*T/PulseS));
    }
    template<class F> void TickSeconds(float Left,F Emit)
    {
        if (NextSecond==10 && Left<9) NextSecond=FMath::CeilToInt(Left);
        while (NextSecond>=0 && Left<=NextSecond) Emit(NextSecond--);
    }
};

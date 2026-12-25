#pragma once

struct FMatch;

struct FScreenPassWindow
{
    static constexpr float Seconds=.8f, SpeedScale=1.15f, ReachM=.25f;
    int Trip=-1;
    float CutUntil=-1, SetUntil=-1;
};

// Forecast at release. Once thrown, the flight owns the result.
bool ScreenPassBonus(const FMatch& M,int Receiver,bool Lob=false,float DelayS=0);

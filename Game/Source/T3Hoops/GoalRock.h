#pragma once
#include "CoreMinimal.h"

// The hinge is 39 cm behind the cylinder center and the front lip another 23.5 cm out.
struct FGoalRock
{
    float LightCm=14, PowerCm=21, PosterCm=25, Damping=1.9f, Hz=5.6f;
    float LightCycles=5, PowerCycles=6, PosterCycles=8;
    float LoadS=.058f, Sag=.8f, Jitter=.065f, SupportDeg=1.6f, BoardDeg=3.3f, NetDeg=26;
    float Bend=0, Release=-1;
    int Player=-1;
    bool Big=false, Poster=false;
    void Read()
    {
        auto Get=[](const TCHAR* Key,float& Value,float Min,float Max) {
            GConfig->GetFloat(TEXT("GoalRock"),Key,Value,GGameIni);
            Value=FMath::Clamp(Value,Min,Max);
        };
        Get(TEXT("LightCm"),LightCm,0,32);
        Get(TEXT("LightCycles"),LightCycles,2,12);
        Get(TEXT("PowerCm"),PowerCm,0,32);
        Get(TEXT("PowerCycles"),PowerCycles,2,12);
        Get(TEXT("PosterCm"),PosterCm,0,32);
        Get(TEXT("PosterCycles"),PosterCycles,2,12);
        Get(TEXT("Hz"),Hz,1,12);
        Get(TEXT("Damping"),Damping,.5,20);
        Get(TEXT("LoadS"),LoadS,.02f,.15f);
        Get(TEXT("Sag"),Sag,0,1);
        Get(TEXT("Jitter"),Jitter,0,.25);
        Get(TEXT("SupportDeg"),SupportDeg,0,5);
        Get(TEXT("BoardDeg"),BoardDeg,0,6);
        Get(TEXT("NetDeg"),NetDeg,0,45);
    }
    void Slam(int I,bool Power,bool IsPoster)
    {
        Player=I;
        Big=Power || IsPoster;
        Poster=IsPoster;
        Bend=IsPoster ? PosterCm : Power ? PowerCm : LightCm;
        Release=-1;
    }
    float SettleS() const
    {
        return (Poster ? PosterCycles : Big ? PowerCycles : LightCycles)/Hz;
    }
    double Load(double T) const
    {
        return Sag+(1-Sag)*FMath::Exp(-18*T)*cos(2*PI*8*T)+Jitter*sin(2*PI*6*T);
    }
    double Down(double Age) const
    {
        if (Age<LoadS) return Bend*FMath::SmoothStep(0.,double(LoadS),Age);
        if (Release<0 || Age<Release) return Bend*Load(Age-LoadS);
        const double T=Age-Release;
        const double Kick=Load(Release-LoadS)+.20*(1-exp(-24*T));
        return Bend*Kick*exp(-Damping*T)*cos(2*PI*Hz*T)*(1-FMath::SmoothStep(SettleS()-.5/Hz,double(SettleS()),T));
    }
};

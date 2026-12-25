#include "ArcProof.h"
#include "LightsOut.h"

namespace ArcProof
{
static const FCase AllCases[]={
    {TEXT("SecondSight"),TEXT("Second Sight"),TEXT("camille_laurent"),6.5},
    {TEXT("OrbitalThree"),TEXT("Orbital Three"),TEXT("camille_laurent"),7.},
    {TEXT("GlassComet"),TEXT("Glass Comet"),TEXT("dani_reyes"),7.5},
    {TEXT("TremorHook"),TEXT("Tremor Hook"),TEXT("sina_taufa"),3.},
    {TEXT("DoubleHelix"),TEXT("Double Helix"),TEXT("luana_ferraz"),3.},
    {TEXT("LanternDrop"),TEXT("Lantern Drop"),TEXT("tala_dizon"),4.}};

TConstArrayView<FCase> Cases()
{
    return AllCases;
}

const FCase* Find(const FString& Key)
{
    for (const auto& Case:AllCases)
        if (Key==Case.Key) return &Case;
    return nullptr;
}

static bool Is(const FCase& Case,const TCHAR* Key)
{
    return FCString::Strcmp(Case.Key,Key)==0;
}

void Stage(FMatch& M,int I,const FCase& Case)
{
    M.Gain(I);
    const V2 Hoop=M.Rim(M.TeamOf(I)), In(Hoop.X>0 ? 1 : -1,0);
    auto& H=M.A[I];
    H.P=Hoop-In*Case.Range;
    H.Face=In;
    H.Velocity={};
    H.Caught=0;
    H.Meter=FMath::Max(100,M.ChargeCost(I,true));
    int Slot=0;
    for (int J:M.Players())
    {
        if (J==I) continue;
        M.A[J].P=Hoop-In*12+V2(0,-6+3*Slot++);
        M.A[J].Velocity={};
        M.A[J].Face=In;
    }
    if (Is(Case,TEXT("DoubleHelix")))
    {
        const int Mark=M.Opponents(I)[0];
        M.A[Mark].P=H.P+In*.58;
        M.A[Mark].Face=-In;
    }
}

bool Launch(FMatch& M,int I,const FCase& Case,bool Jumper)
{
    auto& H=M.A[I];
    H.PressD=V2::Distance(H.P,M.Rim(M.TeamOf(I)));
    if (Jumper || Is(Case,TEXT("SecondSight")) || Is(Case,TEXT("GlassComet")))
    {
        H.Finish=EFinish::Jumper;
        if (!Jumper && Is(Case,TEXT("SecondSight"))) H.ReadTimer=M.Data[I].SignatureValue;
        if (!Jumper && Is(Case,TEXT("GlassComet"))) H.Comet=true;
        H.Hold=M.ShotTarget(I);
    }
    else if (Is(Case,TEXT("TremorHook")))
    {
        H.Hook=true;
        H.Finish=EFinish::Lay;
        H.Lay=.01f;
    }
    else if (Is(Case,TEXT("LanternDrop")))
    {
        H.FloatShot=true;
        H.Finish=EFinish::Jumper;
        H.Hold=.3f;
    }
    else
        return M.Commit(I,{});
    M.Shoot();
    return true;
}

FVector2D ReleaseSpot(const FMatch& M,int I,const FCase& Case)
{
    const V2 Hoop=M.Rim(M.TeamOf(I));
    if (Is(Case,TEXT("DoubleHelix"))) return UltimateTracks::FadeRelease(M,I,M.A[I].P,Hoop);
    return M.A[I].P;
}

bool Released(const FMatch& M)
{
    if (M.Phase!=EPlay::Shot) return false;
    if (!M.Ultimate) return true;
    // These two cinematics enter Shot before the ball leaves the hand (ContinueAtHorn).
    const auto& D=M.Data[M.Caller];
    if (D.UltimatePrimary=="ApexThree") return M.Elapsed>=M.Duration-D.UltimateFlightS+D.UltimateApexReleaseS;
    if (D.UltimatePrimary=="DoubleSpinFade") return M.Elapsed+D.UltimateTellS>=D.UltimateTiming.BallRelease;
    return true;
}
}

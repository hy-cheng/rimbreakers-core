#include "DefensiveContact.h"
#include "Match.h"
#include "CourtReport.h"

void FDefensiveTouch::Release()
{
    Other=-1;
    Clip=HipSocket=NAME_None;
    Weight=Age=CheckLeft=Eligible=0;
}

namespace DefensiveContact
{
namespace
{
bool Ready(const FHooper& P)
{
    return P.Free() && !P.Palm && !P.Stun && !P.Broken && !P.Whiff && !P.Landing &&
        !P.Fallen && !P.Sealed && !P.Rush && !P.Delay && !P.Chasing && !P.Bowl.ScreenLeft &&
        !P.Bowl.StumbleSpan && P.Bite.Clip.IsNone() && P.FinishClip.IsNone();
}

void Hip(const FHooper& H,FDefensiveTouch& T,const FBowlRules& R)
{
    const V2 Side(-H.Face.Y,H.Face.X);
    T.HipTarget=FVector(H.P+Side*(T.HipSocket=="thigh_l" ? -R.CheckOffsetM : R.CheckOffsetM),R.CheckHipM)*100;
}

bool Jam(FMatch& M,int I,int D,V2 Axis,bool Ball,bool Win)
{
    auto& A=M.A[I];
    auto& P=M.A[D];
    auto& T=P.Bowl.Touch;
    auto& J=A.Bowl.Touch;
    const auto& R=M.BowlRules;
    const V2 Gap=P.P-A.P;
    if (M.OffCourt(D) || !Ready(P) || Gap.Size()>R.JamRangeM || (Axis|Gap.GetSafeNormal())<R.JamPathDot ||
        J.JoltLeft>0 || (T.Cooldowns.IsValidIndex(I) && T.Cooldowns[I]>0) ||
        (!T.Checking() && T.Other>=0) || (Win && P.Fuel<R.JamCost)) return false;
    // A cut can't turn a retreating defender into a stationary screen.
    // Require sight of the cutter and a plant within the contact window.
    if (!Ball && ((P.Face|(-Gap).GetSafeNormal())<FMath::Cos(FMath::DegreesToRadians(R.CheckViewDeg)) ||
        M.StopTime(D,P.Velocity.Size())>R.JamContactS+R.JamRecoveryS)) return false;
    T.Cooldowns.SetNumZeroed(M.PlayerCount());
    T.Cooldowns[I]=R.JamRestS;
    FRandomStream Roll(HashCombineFast(HashCombineFast(M.Audit.Seed,D),++T.Jams));
    if (T.Checking()) T.Rest=Roll.FRandRange(R.CheckRestMinS,R.CheckRestMaxS);
    T.Release();
    T.Other=I;
    T.Left=(P.Face^(-Gap))<0;
    T.Clip=Win ? (T.Left?"DC_Jam_L":"DC_Jam_R") : (T.Left?"DC_LateReach_L":"DC_LateReach_R");
    T.Age=R.JamContactS;
    T.Weight=1;
    if (Win)
    {
        const V2 In=(M.Rim(M.Team)-A.P).GetSafeNormal();
        const double Side=Axis^In;
        const float Sign=FMath::IsNearlyZero(Side) ? ((Axis^Gap)>0 ? -1.f : 1.f) : Side>0 ? -1.f : 1.f;
        J.Release();
        J.Clip=(Gap.GetSafeNormal()|Axis)>=R.JamSideDot ? "DC_Jolt_Front" : "DC_Jolt_Side";
        J.Age=T.Age;
        J.Weight=1;
        J.Other=J.JammedBy=D;
        J.JoltLeft=R.JamSlowS;
        J.Deflect=Sign*Roll.FRandRange(R.JamMinDeg,R.JamMaxDeg);
        if (Ball)
        {
            // This matchup has already stopped the drive. Keep the ordinary
            // seal until separation, even when the recovery interrupts RT.
            auto& B=P.Bowl;
            B.Driver=I;
            B.DriveId=M.Id;
            B.Locked=M.IsLockedDown(D) && !P.GuardState.Closing;
            B.Recovering=false;
            B.Shoulder=0;
            B.Resolved=true;
            P.GuardState.SealLeft=M.DefenseRules.SealS;
        }
        P.Face=-Gap.GetSafeNormal();
        P.Lock=R.JamRecoveryS;
        P.Velocity={};
        M.Spend(D,R.JamCost);
    }
    if (M.Harness && M.Audit.Tracking)
        COURT_REPORT(TEXT("DC JAM id=%d live=%.3f d=%d a=%d ball=%d win=%d route=%d"),M.Id,M.Live,D,I,Ball,Win,int(A.Route));
    return true;
}

// Outside containment a driver and a cutter face the same screen contest.
void MatchupJam(FMatch& M,int I,V2 Axis,bool Ball)
{
    const int D=M.A[I].Mark;
    if (!M.IsPlayer(D) || M.TeamOf(D)==M.TeamOf(I) ||
        V2::Distance(M.A[I].P,M.A[D].P)>M.BowlRules.JamRangeM) return;
    Jam(M,I,D,Axis,Ball,M.ScreenEdge(I,D)<=M.BowlRules.EscapeEdge);
}
}

bool Attached(const FMatch& M,int H,int D)
{
    return M.A[D].Fuel>M.A[H].Fuel;
}

void DriveStart(FMatch& M,int H,V2 Intent)
{
    auto& A=M.A[H];
    const V2 Axis=Intent.GetSafeNormal();
    const V2 In=(M.Rim(M.Team)-A.P).GetSafeNormal();
    const bool Downhill=Intent.Size()>=M.T.InputMin && (Axis|In)>=M.BowlRules.JamRimDot;
    const bool Start=Downhill && !A.Bowl.Touch.Driving;
    A.Bowl.Touch.Driving=Downhill;
    if (!Start || A.Fuel<=0) return;
    const int D=M.ContainingDefender(H);
    if (M.Harness && M.Audit.Tracking)
        COURT_REPORT(TEXT("DC DRIVE id=%d live=%.3f h=%d d=%d"),M.Id,M.Live,H,D);
    // Straight drives already spend sprint fuel. No second charge or dribble risk roll.
    if (D<0) MatchupJam(M,H,Axis,true);
    else if (A.Fuel>=M.DefenseRules.BlowByCost) Jam(M,H,D,Axis,true,Attached(M,H,D));
}

bool BlowBy(FMatch& M,int H,int D,bool Attached)
{
    return Jam(M,H,D,(M.Rim(M.Team)-M.A[H].P).GetSafeNormal(),true,Attached);
}

void Cut(FMatch& M,int I,V2 Velocity)
{
    const auto& P=M.A[I];
    if ((M.Phase!=EPlay::Carry && M.Phase!=EPlay::Pass) || M.Owner==I || !P.Free() || P.Route==ERoute::Set || P.Sealed ||
        Velocity.Size()<M.BowlRules.JamCutMps || P.Bowl.Touch.JoltLeft>0) return;
    const V2 Axis=Velocity.GetSafeNormal();
    // TeamPlay routes and an unlabelled manual cut use the same downhill test.
    const bool Route=P.Route==ERoute::Backdoor || P.Route==ERoute::Roll || P.Route==ERoute::Flash;
    if (!Route && P.Route!=ERoute::Space) return;
    if ((Axis|(M.Rim(M.Team)-P.P).GetSafeNormal())<M.BowlRules.JamRimDot) return;
    MatchupJam(M,I,Axis,false);
}

V2 Travel(const FMatch& M,int I,V2 Delta)
{
    const auto& T=M.A[I].Bowl.Touch;
    if (T.JoltLeft<=0) return Delta;
    return Delta.GetRotated(T.Deflect)*M.BowlRules.JamSpeedScale;
}

void Tick(FMatch& M,float Dt)
{
    const auto& R=M.BowlRules;
    for (int D:M.Players())
    {
        auto& P=M.A[D];
        auto& T=P.Bowl.Touch;
        if (D!=M.Owner || M.Phase!=EPlay::Carry) T.Driving=false;
        auto Dec=[Dt](float& S){ S=FMath::Max(0.f,S-Dt); };
        for (float& S:T.Cooldowns) Dec(S);
        if (!T.Checking()) Dec(T.Rest);
        Dec(T.JoltLeft);
        if (T.Other>=0 && !T.Checking())
        {
            T.Age+=Dt;
            const float End=T.Other==T.JammedBy && T.JoltLeft>0 ? R.JoltEndS :
                T.Clip=="DC_LateReach_L" || T.Clip=="DC_LateReach_R" ? R.LateReachEndS : R.JamEndS;
            T.Weight=FMath::Clamp((End-T.Age)/FMath::Max(UE_SMALL_NUMBER,R.CheckOutS),0.f,1.f);
            if (T.Age>=End || P.Air || P.Down || P.Stun || P.Broken) T.Release();
            continue;
        }
        const int I=P.Mark;
        if (T.Guarded!=I) { T.Eligible=0; T.Guarded=I; }
        const bool Live=(M.Phase==EPlay::Carry || M.Phase==EPlay::Pass) && M.TeamOf(D)!=M.Team &&
            M.IsPlayer(I) && M.TeamOf(I)==M.Team && Ready(P) && !M.A[I].Air && !M.A[I].Down;
        const V2 Gap=Live ? M.A[I].P-P.P : V2::ZeroVector;
        const bool Facing=Live && (P.Face|Gap.GetSafeNormal())>=FMath::Cos(FMath::DegreesToRadians(R.CheckViewDeg));
        if (M.Harness && M.Audit.Tracking && M.TeamOf(D)!=M.Team && M.IsPlayer(I) &&
            (M.Phase==EPlay::Carry || M.Phase==EPlay::Pass) &&
            FMath::FloorToInt(M.Live*4)!=FMath::FloorToInt((M.Live-Dt)*4))
        {
            const double Distance=V2::Distance(P.P,M.A[I].P);
            const TCHAR* Reason=T.Checking()?TEXT("active"):Distance>R.CheckM?TEXT("range"):
                !Live?TEXT("action"):!Facing?TEXT("angle"):T.Rest>0?TEXT("cooldown"):TEXT("dwell");
            COURT_REPORT(TEXT("DC SAMPLE id=%d ball=%d gate=%s"),M.Id,I==M.Owner,Reason);
        }
        if (T.Checking())
        {
            if (!Facing || T.Other!=I || Gap.Size()>R.CheckReleaseM) { T.Release(); continue; }
            Dec(T.CheckLeft);
            if (!T.CheckLeft) { T.Release(); continue; }
            T.Age=FMath::Min(R.CheckPlantS,T.Age+Dt);
            T.Weight=FMath::Min3(1.f,T.Age/FMath::Max(UE_SMALL_NUMBER,R.CheckInS),T.CheckLeft/FMath::Max(UE_SMALL_NUMBER,R.CheckOutS));
            Hip(M.A[I],T,R);
            continue;
        }
        if (!Facing || Gap.Size()>R.CheckM || T.Rest>0) { T.Eligible=0; continue; }
        T.Eligible+=Dt;
        if (T.Eligible+UE_SMALL_NUMBER<R.CheckSetS) continue;
        T.Eligible=0;
        // Cosmetic randomness is independent of the game, screen and bite rolls.
        FRandomStream Roll(HashCombineFast(HashCombineFast(M.Audit.Seed,I),HashCombineFast(D,++T.Checks)));
        T.Rest=Roll.FRandRange(R.CheckRestMinS,R.CheckRestMaxS);
        if (Roll.FRand()>=R.CheckChance) continue;
        T.Other=I;
        T.Left=(P.Face^Gap)<0;
        T.HipSocket=(M.A[I].Face^(-Gap))<0 ? "thigh_l" : "thigh_r";
        T.Clip=T.Left ? "DC_HandCheck_L" : "DC_HandCheck_R";
        T.CheckLeft=Roll.FRandRange(R.CheckMinS,R.CheckMaxS);
        Hip(M.A[I],T,R);
        if (M.Harness && M.Audit.Tracking)
            COURT_REPORT(TEXT("DC CHECK id=%d live=%.3f d=%d a=%d ball=%d"),M.Id,M.Live,D,I,I==M.Owner);
    }
}
}

#if WITH_EDITOR
// QA only. Stage real matchup geometry and feed the ordinary command path.
void DefensiveContact::Proof(FMatch& M,int I,FCommands& C)
{
    if (!M.Harness || (!M.BowlRules.ContactDrill && !FParse::Param(FCommandLine::Get(),TEXT("ContactProof"))) ||
        M.Phase!=EPlay::Carry || M.Id!=1 || M.Live>7) return;
    C={};
    const int H=M.Owner, D=M.First(1-M.Team), A=M.First(M.Team)+(H-M.First(M.Team)+1)%M.TeamSize;
    const V2 In=M.Rim(M.Team).GetSafeNormal(), Side(-In.Y,In.X);
    auto& P=M.A[I];
    const bool Cutting=M.Live>=2.5 && M.Live<4.5;
    const int Guarded=Cutting ? A : H;
    if (I==D || I==Guarded)
    {
        P.Mark=I==D ? Guarded : D;
        P.Face=I==D ? -In : In;
        if (I==D) { C.Stance=true; M.Data[D].Steal=M.Data[D].Power=95; }
        if (M.Live<1.3 || (M.Live>=2.5 && M.Live<2.7) || (M.Live>=4.5 && M.Live<4.8))
        {
            P.P=In*(I==D ? (Cutting ? 1.18 : .9) : 0.);
            P.Velocity={};
            P.Fuel=I==D ? 85 : 45;
        }
        if (Cutting && I==A)
        {
            P.Route=ERoute::Backdoor;
            M.Data[A].Power=40;
            if (M.Live>=2.7) C.Move=In;
        }
        if (I==H && M.Live>=5.25 && M.Live<5.32 && P.Free())
        {
            C.Turbo=true;
            C.Flick=Side;
        }
    }
    else P.P=In*(-2+I)+Side*(I%2 ? 3. : -3.);
    M.BowlRules.CheckChance=1;
}
#endif

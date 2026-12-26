#include "PressureSlow.h"
#include "Match.h"
#include "ShotOpenness.h"

namespace
{
struct FPressureRules
{
    float RangeM=1.5f, DriveWindowS=1.f, Single=.92f, Lock=.85f, DoubleTeam=.78f, Floor=.75f;
    float PerPoint=.001f, MaxShift=.03f, PassiveScale=.82f;
    FPressureRules()
    {
        auto Read=[](const TCHAR* Key,float& Value)
        {
            GConfig->GetFloat(TEXT("GuardPressure"),Key,Value,GGameIni);
        };
        Read(TEXT("PassiveScale"),PassiveScale);
        PassiveScale=FMath::Clamp(PassiveScale,0.f,1.f);
        Read(TEXT("RangeM"),RangeM);
        Read(TEXT("DriveWindowS"),DriveWindowS);
        Read(TEXT("Single"),Single);
        Read(TEXT("Lock"),Lock);
        Read(TEXT("DoubleTeam"),DoubleTeam);
        Read(TEXT("Floor"),Floor);
        Read(TEXT("PerPoint"),PerPoint);
        Read(TEXT("MaxShift"),MaxShift);
    }
};
const FPressureRules& PressureRules()
{
    static const FPressureRules Rules;
    return Rules;
}
}

float PassivePressureScale(const FMatch& M)
{
    return M.TeamSize==3 ? PressureRules().PassiveScale : 1.f;
}

float PressureDriveWindow() { return PressureRules().DriveWindowS; }
float PressureRangeM() { return PressureRules().RangeM; }

float PressureSlow(const FMatch& M,int H,EGuardPressure* State)
{
    if (State) *State=EGuardPressure::Free;
    if (M.Phase!=EPlay::Carry || M.Owner!=H || !M.IsPlayer(H)) return 1.f;
    const auto& R=PressureRules();
    const auto& P=M.A[H];
    const V2 Forward=(M.Rim(M.Team)-P.P).GetSafeNormal();
    int Count=0, Guard=0;
    bool Locked=false;
    float Coverage=0;
    const double Lane=FMath::Max(.01,double(M.DefenseRules.LaneM));
    for (int D:M.Opponents(H))
    {
        const auto& Q=M.A[D];
        const V2 Gap=Q.P-P.P;
        if (Gap.SizeSquared()>R.RangeM*R.RangeM || (Gap|Forward)<0 || !M.Facing(Q,P.P) ||
            Q.Down || Q.Fallen || Q.LaidOutByScreen() || ShotOpenness::Earned(M,D).Until>M.Live) continue;
        // A helper can complete a trap, but two players at the hips
        // cannot slow an open drive. Ease out as the handler clears
        // the last live shoulder, even inside the pressure radius.
        if (Q.Air || Q.Stun || Q.Broken || Q.Whiff || Q.Landing || Q.Sealed || !Q.Bite.Clip.IsNone()) continue;
        const double Outside=FMath::Max(0.,FMath::Abs(Gap^Forward)-Lane);
        const float Cover=float(FMath::Clamp((2.*(Gap|Forward)-Outside)/Lane,0.,1.));
        if (!Cover && Gap.Size()>Lane+M.DefenseRules.AssistM) continue;
        Coverage=FMath::Max(Coverage,Cover);
        ++Count;
        Guard+=M.Data[D].Steal;
        Locked|=M.IsLockedDown(D);
    }
    if (!Count || !Coverage) return 1.f;
    if (State) *State=Count>1 ? EGuardPressure::Double : Locked ? EGuardPressure::Lock : EGuardPressure::Single;
    const float Base=Count>1 ? R.DoubleTeam : Locked ? R.Lock : R.Single;
    // FrameMods already applied the effective Handle at roster load.
    const float Shift=(M.Data[H].Handle-float(Guard)/Count)*R.PerPoint;
    const float Speed=FMath::Clamp(Base+FMath::Clamp(Shift,-R.MaxShift,R.MaxShift),R.Floor,1.f);
    // Ease the penalty, not the speed itself. A paid lock keeps the original
    // profile even if a second defender arrives.
    return FMath::Lerp(1.f,Speed,Coverage*(Locked ? 1.f : PassivePressureScale(M)));
}

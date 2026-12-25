#include "LatePress.h"
#include "AICourt.h"

namespace
{
struct FLatePressRules
{
    float Seconds=30, HipDepthM=.35f, HipWidthM=.84f, SplitFraction=.68f, CloseM=1.6f;
    int MaxLead=6;
    FLatePressRules()
    {
        auto Read=[](const TCHAR* Key,float& Value){ GConfig->GetFloat(TEXT("LatePress"),Key,Value,GGameIni); };
        Read(TEXT("Seconds"),Seconds);
        Read(TEXT("HipDepthM"),HipDepthM);
        Read(TEXT("HipWidthM"),HipWidthM);
        Read(TEXT("SplitFraction"),SplitFraction);
        Read(TEXT("CloseM"),CloseM);
        GConfig->GetInt(TEXT("LatePress"),TEXT("MaxLead"),MaxLead,GGameIni);
    }
};
const FLatePressRules& PressRules()
{
    static const FLatePressRules Rules;
    return Rules;
}

bool PressTime(const FMatch& M)
{
    if (M.TeamSize!=3 || M.Time<=0 || M.Time>90) return false;
    const int Lead=M.Score[M.Team]-M.Score[1-M.Team];
    return Lead>=4 || FLatePress::Urgent(M);
}

bool RecoveringGuard(const FMatch& M,int I)
{
    const auto& P=M.A[I];
    return P.Down || P.Air || P.Stun || P.Whiff || P.Broken || !P.Bite.Clip.IsNone() ||
        (P.Bowl.ScreenId==M.Id && P.Bowl.ScreenLeft>0);
}

// Keep a reaching player in the pair. Rotate a screened or beaten helper out.
int ClosestGuard(const FMatch& M,V2 Target,int Skip)
{
    int Best=INDEX_NONE;
    double Cost=TNumericLimits<double>::Max();
    for (int I:M.TeamPlayers(1-M.Team))
    {
        if (I==Skip || M.HumanControlled(I)) continue;
        const double Gap=V2::Distance(M.A[I].P,Target)+(RecoveringGuard(M,I) ? M.T.Length+M.T.Width : 0.);
        if (Gap<Cost) { Best=I; Cost=Gap; }
    }
    return Best;
}
}

bool FLatePress::Urgent(const FMatch& M)
{
    if (M.TeamSize!=3 || M.Time<=0 || M.Time>PressRules().Seconds) return false;
    const int Lead=M.Score[M.Team]-M.Score[1-M.Team];
    return Lead>0 && Lead<=PressRules().MaxLead;
}

bool FLatePress::SetInbound(FMatch& M)
{
    if (!PressTime(M) || !M.IsPlayer(M.PassReceiver) || !M.IsPlayer(M.Owner)) return false;
    const V2 Catch=M.Formation[M.PassReceiver];
    const V2 Lane=(M.Formation[M.Owner]-Catch).GetSafeNormal();
    const double Gap=M.DefenseRules.LockSpotM;
    const int Deny=ClosestGuard(M,Catch+Lane*Gap,INDEX_NONE);
    const int Cover=ClosestGuard(M,Catch-Lane*Gap,Deny);
    for (int I:M.TeamPlayers(1-M.Team))
    {
        if (M.HumanControlled(I)) continue;
        V2 Target=Catch+Lane*(I==Deny ? Gap : -Gap);
        if (I!=Deny && I!=Cover)
            for (int J:M.Teammates(M.PassReceiver))
                if (J!=M.Owner)
                {
                    const V2 Outlet=M.Formation[J];
                    Target=Outlet+(M.Formation[M.Owner]-Outlet).GetSafeNormal()*Gap;
                }
        M.Formation[I]=HoopsAI::CourtTarget(M,Target);
    }
    return true;
}

FLatePress::FLatePress(const FMatch& M)
{
    if (M.Phase!=EPlay::Carry || !M.IsPlayer(M.Owner)) return;
    const auto& H=M.A[M.Owner];
    if (H.Hold || H.Lay || H.Committed || H.Air) return;
    if (PressTime(M))
    {
        Point=M.TeamOf(H.Mark)==1-M.Team ? H.Mark : ClosestGuard(M,H.P,INDEX_NONE);
        Help=ClosestGuard(M,H.P,Point);
    }
    else
    {
        // Send one nearby helper from the least costly assignment.
        const int D=H.Post.Contact;
        if (!H.Post.Backing() || H.Post.Age<.34f || M.TeamOf(D)!=1-M.Team ||
            M.Data[M.Owner].Power<M.Data[D].Power+10 || RecoveringGuard(M,D)) return;
        double Best=5.;
        for (int J:M.TeamPlayers(1-M.Team))
        {
            if (J==D || M.HumanControlled(J) || RecoveringGuard(M,J)) continue;
            const int Leave=M.A[J].Mark;
            const double Dist=V2::Distance(M.A[J].P,H.P);
            if (M.TeamOf(Leave)!=M.Team || Leave==M.Owner ||
                V2::Distance(M.A[Leave].P,M.Rim(M.Team))<2.) continue;
            const double Cost=Dist+(M.Data[Leave].ArcShot()>=M.T.Defense.ShooterRange ? 1.4 : 0.);
            if (Cost<Best) { Best=Cost; Help=J; }
        }
        if (Help<0) return;
        Point=D;
    }
    const V2 In=(M.Rim(M.Team)-H.P).GetSafeNormal();
    const V2 Side(-In.Y,In.X);
    const auto& R=PressRules();
    const double Sign=Help>=0 && ((M.A[Help].P-H.P)|Side)<0 ? -1. : 1.;
    Hip=HoopsAI::CourtTarget(M,H.P+In*R.HipDepthM+Side*(Sign*R.HipWidthM));
    V2 Mid{};
    for (int J:M.Teammates(M.Owner)) Mid+=M.A[J].P*.5;
    // Even with outlets on opposite wings, stay outside the trap.
    const V2 Lanes=Mid-H.P;
    const V2 Direction=Lanes.IsNearlyZero() ? In : Lanes.GetSafeNormal();
    Split=HoopsAI::CourtTarget(M,H.P+Direction*FMath::Max(double(R.CloseM),Lanes.Size()*R.SplitFraction));
}

void FLatePress::Apply(const FMatch& M,int I,FCommands& C) const
{
    if (Point<0 || M.TeamOf(I)==M.Team || M.HumanControlled(I) || C.Jump || C.Ultimate ||
        !M.A[I].Free() || RecoveringGuard(M,I)) return;
    const auto& H=M.A[M.Owner];
    const auto& P=M.A[I];
    const bool Trap=I==Point || I==Help;
    const double Gap=V2::Distance(P.P,H.P);
    const V2 Target=I==Point ? HoopsAI::CourtTarget(M,H.P+(M.Rim(M.Team)-H.P).GetSafeNormal()*M.DefenseRules.LockSpotM)
        : I==Help ? Hip : Split;
    const V2 To=Target-P.P;
    C.Move=(To/PressRules().CloseM).GetClampedToMaxSize(1);
    C.Palm=true;
    // Only the point uses auto-follow. The helper closes the other escape lane.
    C.Stance=Trap && Gap<=(I==Point ? M.DefenseRules.EngageM : PressRules().CloseM);
    C.Turbo=P.Fuel>0 && (C.Stance ? I==Point : To.Size()>PressRules().CloseM);
    C.Reach=false;
    if (Trap && !M.TeamReach[M.TeamOf(I)])
    {
        const float Ahead=M.T.Poke;
        const V2 At=H.P+(H.CrossAge ? M.HandleDelta(H,H.CrossAge,H.CrossAge+Ahead) : H.Velocity*Ahead);
        C.Reach=M.CanPoke(I,At,Ahead);
    }
}

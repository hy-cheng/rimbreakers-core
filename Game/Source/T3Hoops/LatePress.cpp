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
    if (M.Time<=0 || M.Time>90) return false;
    const int Lead=M.Score[M.Team]-M.Score[1-M.Team];
    return Lead>=4 || FLatePress::Urgent(M);
}

bool RecoveringGuard(const FMatch& M,int I)
{
    const auto& P=M.A[I];
    return P.Down || P.Air || P.Stun || P.Whiff || P.Broken || !P.Bite.Clip.IsNone() ||
        (P.Bowl.ScreenId==M.Id && P.Bowl.ScreenLeft>0);
}

// Use rated pace so a sprint or a fuel refill cannot swap the press.
// An off-ball human owns their positioning. Keep the CPU pair on pressure.
int BackGuard(const FMatch& M,int Mark=INDEX_NONE)
{
    int Back=INDEX_NONE, Available=0;
    for (int I:M.TeamPlayers(1-M.Team))
    {
        if (M.HumanControlled(I))
        {
            if (I!=Mark) return INDEX_NONE;
            continue;
        }
        if (M.Phase==EPlay::Carry && RecoveringGuard(M,I)) continue;
        ++Available;
        if (Back<0 || M.Data[I].Pace<M.Data[Back].Pace) Back=I;
    }
    // The only defender still on their feet has to stop the ball.
    return Available>=2 ? Back : INDEX_NONE;
}

// Keep a reaching player in the pair. Rotate a screened or beaten helper out.
int ClosestGuard(const FMatch& M,V2 Target,int Skip,int Back=INDEX_NONE)
{
    int Best=INDEX_NONE;
    double Cost=TNumericLimits<double>::Max();
    for (int I:M.TeamPlayers(1-M.Team))
    {
        if (I==Skip || I==Back || M.HumanControlled(I)) continue;
        const double Gap=V2::Distance(M.A[I].P,Target)+(RecoveringGuard(M,I) ? M.T.Length+M.T.Width : 0.);
        if (Gap<Cost) { Best=I; Cost=Gap; }
    }
    return Best;
}
}

bool FLatePress::Urgent(const FMatch& M)
{
    if (M.Time<=0 || M.Time>PressRules().Seconds) return false;
    const int Lead=M.Score[M.Team]-M.Score[1-M.Team];
    return Lead>0 && Lead<=PressRules().MaxLead;
}

bool FLatePress::SetInbound(FMatch& M)
{
    if (!PressTime(M) || !M.IsPlayer(M.PassReceiver) || !M.IsPlayer(M.Owner)) return false;
    auto& Read=M.InboundRead;
    Read.Press=true;
    Read.PressSpare=BackGuard(M);
    Read.OutletGuard=ClosestGuard(M,M.A[M.PassReceiver].P,Read.PressSpare);
    return true;
}

FLatePress::FLatePress(const FMatch& M)
{
    if (M.Phase!=EPlay::Carry || !M.IsPlayer(M.Owner)) return;
    const auto& H=M.A[M.Owner];
    if (H.Hold || H.Lay || H.Committed || H.Air) return;
    const V2 Rim=M.Rim(M.Team);
    const double Range=V2::Distance(H.P,Rim);
    if (PressTime(M))
    {
        // A ball screen or a change of receiver can leave the big marked
        // on the guard. Let the front pair take over beyond shooting range.
        const bool FullCourt=Range>M.DefenseRules.ScoringRangeM;
        if (FullCourt) Back=BackGuard(M,H.Mark);
        const bool Keep=M.TeamOf(H.Mark)==1-M.Team && H.Mark!=Back &&
            (!FullCourt || !RecoveringGuard(M,H.Mark));
        Point=Keep ? H.Mark : ClosestGuard(M,H.P,Back);
        Help=ClosestGuard(M,H.P,Point,Back);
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
    const V2 In=(Rim-H.P).GetSafeNormal();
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
    if (Back>=0)
    {
        // Two trailing outlets must not pull the last defender behind the
        // ball. Stay on the drive line until there is a deeper lane to split.
        const double Drop=FMath::Max(2.*R.CloseM,Range-M.DefenseRules.ScoringRangeM-R.CloseM);
        const V2 Cover=H.P+In*Drop;
        Split=FMath::Lerp(Cover,Split,FMath::Clamp(((Split-Cover)|In)/R.CloseM,0.,1.));
    }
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
    const double Close=PressRules().CloseM;
    const bool Run=To.Size()>Close;
    C.Move=(To/Close).GetClampedToMaxSize(1);
    // A raised hand locks the chest to the ball. Let the safety turn and
    // run to cover, then face the handler again for the last step.
    C.Palm=I!=Back || !Run;
    // Only the point uses auto-follow. The helper closes the other escape lane.
    C.Stance=Trap && Gap<=(I==Point ? M.DefenseRules.EngageM : Close);
    C.Turbo=P.Fuel>0 && (C.Stance ? I==Point : Run);
    C.Reach=false;
    if (Trap && !M.TeamReach[M.TeamOf(I)])
    {
        const float Ahead=M.T.Poke;
        const V2 At=H.P+(H.CrossAge ? M.HandleDelta(H,H.CrossAge,H.CrossAge+Ahead) : H.Velocity*Ahead);
        C.Reach=M.CanPoke(I,At,Ahead);
    }
}

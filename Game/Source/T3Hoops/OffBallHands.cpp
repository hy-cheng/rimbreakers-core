#include "OffBallHands.h"

FOffBallHands::FSettings::FSettings()
{
    auto Read=[](const TCHAR* Key,float& Value,float Low,float High)
    {
        GConfig->GetFloat(TEXT("OffBallHands"),Key,Value,GGameIni);
        Value=FMath::Clamp(Value,Low,High);
    };
    Read(TEXT("RangeM"),Range,1,1.5f);
    Read(TEXT("TwoHandM"),Close,.55f,Range);
    Read(TEXT("BlendS"),Fade,.15f,.2f);
    Read(TEXT("PairCooldownS"),Rest,.35f,4);
}

void FOffBallHands::Update(const FMatch& M)
{
    static const FSettings Rules;
    if (M.Live<Last) *this={};
    const float Step=Last<0 ? 0 : FMath::Min(.1f,M.Live-Last);
    Last=M.Live;
    const bool Play=(M.Phase==EPlay::Carry || M.Phase==EPlay::Pass || M.Phase==EPlay::Shot) &&
        !M.Ultimate && !M.PosterLocked && !M.StopLeft && !M.Alley.Valid();
    bool Free[FMatch::MaxPlayers]{};
    for (int I:M.Players())
    {
        const auto& P=M.A[I];
        const auto& B=P.Bowl;
        Free[I]=Play && I!=M.Owner && I!=M.PendingBlock.Player &&
            (M.Phase!=EPlay::Pass || (I!=M.PassReceiver && I!=M.RelayReceiver)) &&
            P.Free() && !P.Call && !P.Palm && !P.Passing && !P.Stun && !P.Whiff && !P.Landing &&
            !P.PoseTime && !P.Fallen && !P.Slide && !P.Broken && !P.Post.Active &&
            P.Bite.Clip.IsNone() && P.FinishClip.IsNone() && !P.GuardState.SealLeft &&
            !P.Seal && !P.Sealed && P.Route!=ERoute::Set && !B.ScreenLeft && !B.HardLeft &&
            !B.StumbleSpan && !B.ImpactLeft && B.Touch.Other<0;
    }
    // Reserve both partners through the exit. Interruption by a gameplay
    // animation is immediate, unlike an ordinary separation.
    for (int I:M.Players())
    {
        auto& C=Cues[I];
        const int J=C.Other;
        if (J<0) continue;
        if (!Free[I] || Occupied[I] || !M.IsPlayer(J) || !Free[J]) { C={}; continue; }
        const V2 Gap=M.A[J].P-M.A[I].P;
        C.Age+=Step;
        C.Leaving|=C.Age>=Rules.Fade+.09f || Gap.Size()>Rules.Range+.1f ||
            (M.A[I].Face|Gap.GetSafeNormal())<-.12;
        C.Blend=FMath::Clamp(C.Blend+(C.Leaving ? -Step : Step)/Rules.Fade,0.f,1.f);
        if (C.Leaving && !C.Blend) { C={}; continue; }
        Free[I]=Free[J]=false;
    }
    if (Step<=0) return;
    // Give the best aligned, nearest pair priority. Stable slot order breaks ties.
    for (;;)
    {
        int A=-1,B=-1;
        double Best=-1;
        for (int I:M.Players()) if (Free[I] && !Occupied[I])
        for (int J:M.Opponents(I)) if (Free[J] && ReadyAt[I][J]<=M.Live)
        {
            const V2 Gap=M.A[J].P-M.A[I].P;
            const double D=Gap.Size();
            if (D>Rules.Range || D<.3) continue;
            const double Facing=M.A[I].Face|(Gap/D);
            if (Facing<.15) continue;
            // Save the pair cooldown for the brush. Two runners already parting
            // at the edge of the envelope would be reaching into empty space.
            const V2 Relative=M.A[J].Velocity-M.A[I].Velocity;
            if (D>Rules.Close && (Gap+Relative*Rules.Fade).Size()>Rules.Close) continue;
            const double Quality=Facing-D*.6+(M.TeamOf(I)!=M.Team?.12:0);
            if (Quality>Best) { A=I; B=J; Best=Quality; }
        }
        if (A<0) break;
        auto& C=Cues[A];
        const V2 Gap=M.A[B].P-M.A[A].P;
        const auto& P=M.A[A];
        C.Other=B;
        C.Left=(P.Face^Gap)<0;
        // Boxing out often starts shoulder to shoulder with both looking
        // toward the basket. A moving trailing check stays one-handed.
        const double Facing=P.Face|Gap.GetSafeNormal();
        const V2 Relative=M.A[B].Velocity-P.Velocity;
        const bool Close=Gap.Size()<=Rules.Close || (Gap+Relative*Rules.Fade).Size()<=Rules.Close;
        const bool Brace=M.Phase==EPlay::Shot && Facing>.35;
        const bool Square=Facing>.65 && ((P.Face|M.A[B].Face)<-.25 || Relative.Size()<1.6);
        C.Both=Close && (Brace || Square);
        ReadyAt[A][B]=ReadyAt[B][A]=M.Live+2*Rules.Fade+.09f+Rules.Rest;
        Free[A]=Free[B]=false;
    }
}

#include "DribbleRead.h"
#include "HeroStyle.h"
#include "CourtReport.h"
#include "FrameMods.h"
#include "ShotOpenness.h"

namespace DribbleRead
{
const FRules& Rules()
{
    static const FRules Table=[]
    {
        FRules R;
        if (!GConfig) return R;
        const TCHAR* S=TEXT("DribbleRead");
        auto F=[&](const TCHAR* Key,float& Out){ GConfig->GetFloat(S,Key,Out,GGameIni); };
        F(TEXT("WindowS"),R.WindowS); F(TEXT("WindowSlope"),R.WindowSlope);
        F(TEXT("WindowMinS"),R.WindowMinS); F(TEXT("WindowMaxS"),R.WindowMaxS);
        F(TEXT("CommitStick"),R.CommitStick);
        F(TEXT("ExposureSlope"),R.ExposureSlope); F(TEXT("ExposureMin"),R.ExposureMin); F(TEXT("ExposureMax"),R.ExposureMax);
        F(TEXT("StripBase"),R.StripBase); F(TEXT("StripSlope"),R.StripSlope);
        F(TEXT("StripMin"),R.StripMin); F(TEXT("StripMax"),R.StripMax);
        F(TEXT("SigGap"),R.SigGap); F(TEXT("PaceWeight"),R.PaceWeight);
        F(TEXT("DelayMinS"),R.DelayMinS); F(TEXT("DelayMaxS"),R.DelayMaxS); F(TEXT("Difficulty"),R.Difficulty);
        F(TEXT("FumbleWeight"),R.FumbleWeight);
        F(TEXT("FullFumbleHandle"),R.FullFumbleHandle);
        F(TEXT("FreeFumbleWeight"),R.FreeFumbleWeight);
        F(TEXT("AttemptCloseM"),R.AttemptCloseM);
        F(TEXT("EarnBitesScale"),R.EarnBitesScale); F(TEXT("EarnBitesS"),R.EarnBitesS);
        F(TEXT("EarnTerriblyScale"),R.EarnTerriblyScale); F(TEXT("EarnTerriblyS"),R.EarnTerriblyS);
        F(TEXT("EarnRecoverM"),R.EarnRecoverM);
        F(TEXT("LockRead"),R.LockRead); F(TEXT("LockAttempt"),R.LockAttempt);
        F(TEXT("RecoverRead"),R.RecoverRead); F(TEXT("RepeatAttempt"),R.RepeatAttempt);
        F(TEXT("ReachSeeS"),R.ReachSeeS);
        F(TEXT("PlainWindowS"),R.PlainWindowS); F(TEXT("PlainEngageM"),R.PlainEngageM);
        F(TEXT("PlainStripBase"),R.PlainStripBase); F(TEXT("PlainStripSlope"),R.PlainStripSlope);
        F(TEXT("PlainStripMin"),R.PlainStripMin); F(TEXT("PlainStripMax"),R.PlainStripMax);
        F(TEXT("PlainAttempt"),R.PlainAttempt);
        F(TEXT("CleanChainMid"),R.CleanChainMid); F(TEXT("CleanChainWidth"),R.CleanChainWidth);
        F(TEXT("EliteHandle"),R.EliteHandle); F(TEXT("EliteTopHandle"),R.EliteTopHandle);
        F(TEXT("EliteStripPower"),R.EliteStripPower); F(TEXT("LockMismatchGap"),R.LockMismatchGap);
        F(TEXT("EliteRead"),R.EliteRead); F(TEXT("EliteCommit"),R.EliteCommit); F(TEXT("EliteOdds"),R.EliteOdds);
        F(TEXT("ChainBufferFrom"),R.ChainBufferFrom);
        TArray<FString> Rows;
        GConfig->GetArray(S,TEXT("Anchor"),Rows,GGameIni);
        for (const FString& Row : Rows)
        {
            FAnchor A;
            auto Field=[&](const TCHAR* Key,float& Out){ FParse::Value(*Row,*(FString(Key)+TEXT("=")),Out); };
            Field(TEXT("Gap"),A.Gap); Field(TEXT("ReadTrue"),A.ReadTrue); Field(TEXT("OverCommit"),A.OverCommit);
            Field(TEXT("Attempt"),A.Attempt); Field(TEXT("TimingSigma"),A.TimingSigma);
            R.Anchors.Add(A);
        }
        R.Anchors.Sort([](const FAnchor& A,const FAnchor& B){ return A.Gap<B.Gap; });
        if (R.Anchors.IsEmpty()) R.Anchors.Add(FAnchor{});
        return R;
    }();
    return Table;
}

float Gap(const FMatch& M,int H,int D)
{
    if (H<0 || D<0) return 0;
    const auto& R=Rules();
    const auto& P=M.A[H];
    const float Sig=P.SigMove==SigMoves::EMove::Handle && P.CrossAge ? R.SigGap : 0.f;
    return M.SecureHandle(H)+Sig-M.StealRating(D)+R.PaceWeight*(M.Data[H].Pace-M.Data[D].Pace);
}

float WindowS(const FMatch& M,int H,int D)
{
    const auto& R=Rules();
    return FMath::Clamp(R.WindowS*(1.f-R.WindowSlope*Gap(M,H,D)),R.WindowMinS,R.WindowMaxS);
}

float ExposureScale(const FMatch& M,int H)
{
    const auto& R=Rules();
    const auto& P=M.A[H];
    const int D=P.TargetMark>=0 ? P.TargetMark : P.Mark;
    if (D<0 || D>=M.PlayerCount() || P.GuardState.Burst) return 1.f;
    return FMath::Clamp(1.f-R.ExposureSlope*Gap(M,H,D),R.ExposureMin,R.ExposureMax);
}

float StripChance(const FMatch& M,int H,int D)
{
    const auto& R=Rules();
    return FMath::Clamp(R.StripBase-R.StripSlope*Gap(M,H,D),R.StripMin,R.StripMax)*SecureKeep(M,H,D);
}

float CleanChainChance(const FMatch& M,int H)
{
    if (!M.IsPlayer(H)) return 0.f;
    const auto& R=Rules();
    return 1.f/(1.f+FMath::Exp(-(M.Data[H].Handle-R.CleanChainMid)/FMath::Max(R.CleanChainWidth,.1f)));
}

float Elite(const FMatch& M,int H)
{
    if (!M.IsPlayer(H)) return 0.f;
    const auto& R=Rules();
    return FMath::Clamp((M.Data[H].Handle-R.EliteHandle)/FMath::Max(R.EliteTopHandle-R.EliteHandle,1.f),0.f,1.f);
}

float SecureKeep(const FMatch& M,int H,int D)
{
    const auto& R=Rules();
    const float T=Elite(M,H);
    if (T<=0) return 1.f;
    if (M.IsPlayer(D) && M.IsLockedDown(D) && M.StealRating(D)-M.SecureHandle(H)>=R.LockMismatchGap) return 1.f;
    return FMath::Pow(1.f-T,FMath::Max(R.EliteStripPower,0.f));
}

FAnchor Tendency(float G)
{
    const auto& Rows=Rules().Anchors;
    if (G<=Rows[0].Gap) return Rows[0];
    for (int K=1;K<Rows.Num();++K)
        if (G<=Rows[K].Gap)
        {
            const auto& A=Rows[K-1];
            const auto& B=Rows[K];
            const float U=(G-A.Gap)/FMath::Max(B.Gap-A.Gap,UE_KINDA_SMALL_NUMBER);
            FAnchor Out;
            Out.Gap=G;
            Out.ReadTrue=FMath::Lerp(A.ReadTrue,B.ReadTrue,U);
            Out.OverCommit=FMath::Lerp(A.OverCommit,B.OverCommit,U);
            Out.Attempt=FMath::Lerp(A.Attempt,B.Attempt,U);
            Out.TimingSigma=FMath::Lerp(A.TimingSigma,B.TimingSigma,U);
            return Out;
        }
    return Rows.Last();
}

int PlainGuard(const FMatch& M,int H)
{
    if (H<0 || H!=M.Owner || M.Phase!=EPlay::Carry || !M.Dribbling) return -1;
    int Best=-1;
    double Near=M.T.StealRange;
    for (int J : M.Opponents(H))
    {
        const auto& Q=M.A[J];
        const double Distance=V2::Distance(Q.P,M.A[H].P);
        if (Distance>Near || Q.Air || Q.Down || Q.Stun || Q.Broken || Q.Whiff || !M.Facing(Q,M.A[H].P)) continue;
        Best=J;
        Near=Distance;
    }
    return Best;
}

static float BounceWindow(const FMatch& M,int H)
{
    return Rules().PlainWindowS*FMath::Clamp(1.f+(55-M.SecureHandle(H))*.012f,.50f,1.45f);
}

static float BounceRate(const FMatch& M,int H)
{
    if (M.Dribbling && M.DribbleBeat.Hz>0) return M.DribbleBeat.Hz;
    return CarryBounce::TravelRate(float(M.A[H].Velocity.Size()));
}

float BounceAt(const FMatch& M,int H)
{
    return M.Live-M.DribbleBeat.Phase/BounceRate(M,H);
}

bool PlainOpen(const FMatch& M,int H,float Ahead)
{
    const auto& P=M.A[H];
    // A move or a gather ends plain-dribble exposure; its own windows take over.
    if (!M.Dribbling || (P.CrossAge && !(M.Split.I==H && M.Split.Stage==1)) || P.Lay || P.Extra || P.Committed || PlainGuard(M,H)<0) return false;
    const float Rate=BounceRate(M,H);
    return FMath::Frac(M.DribbleBeat.Phase+Ahead*Rate)/Rate<=BounceWindow(M,H)+UE_KINDA_SMALL_NUMBER;
}

float PlainStripChance(const FMatch& M,int H,int D)
{
    const auto& R=Rules();
    if (H<0 || D<0) return 0;
    const V2 Origin=M.A[H].P;
    const float Side=FMath::Clamp(float((M.Ball-Origin).GetSafeNormal()|(M.A[D].P-Origin).GetSafeNormal()),0.f,1.f);
    // Manual timing has already cleared the bounce, facing and pocket tests.
    // Keep rating differences even when the handler wins the matchup.
    if (M.HumanControlled(D))
        return FMath::Clamp(.32f+.0035f*(M.StealRating(D)-M.SecureHandle(H))+.12f*Side,.09f,.55f);
    const float Base=FMath::Clamp(R.PlainStripBase+R.PlainStripSlope*(M.StealRating(D)-M.SecureHandle(H)),R.PlainStripMin,R.PlainStripMax);
    return .017f*Base+.16f*Side;
}

void Earn(FMatch& M,int J,bool Severe,uint8 Source,float Seconds)
{
    if (J<0 || J>=M.PlayerCount()) return;
    const auto& R=Rules();
    auto& E=M.A[J].EarnedBite;
    E.Tier=Severe ? 2 : 1;
    E.Source=Source;
    E.Until=M.Live+(Seconds>0 ? Seconds : Severe ? R.EarnTerriblyS : R.EarnBitesS);
    E.Away=false;
    if (M.Harness) COURT_REPORT(TEXT("EARNED SPACE defender=%d tier=%d source=%d until=%.3f"),J,int(E.Tier),int(E.Source),E.Until);
}

void TrackEarned(FMatch& M)
{
    const auto& R=Rules();
    // Pressure clearance shares this one clock (Release, 19 Dec): a defender who leaves his feet
    // at a held-ball pump fake bit it terribly (source 3), and one caught or laid out on a screen
    // is beaten for the rest of the screen's span (source 4). Refreshes only to a later Until.
    for (int J=0;J<M.PlayerCount();++J)
    {
        auto& E=M.A[J].EarnedBite;
        const auto& Q=M.A[J];
        const int H=M.Owner;
        if (M.IsPlayer(H) && M.TeamOf(H)!=M.TeamOf(J) && M.A[H].Pose=="PumpFake" && M.A[H].PoseTime>0 &&
            Q.Air>0 && !(E.Tier && E.Source==3))
            Earn(M,J,true,3);
        const auto& B=Q.Bowl;
        if (B.ScreenId==M.Id && B.ScreenLeft>0 &&
            (B.ScreenResult==EScreenResult::Caught || B.ScreenResult==EScreenResult::LaidOut) &&
            (!E.Tier || M.Live+B.ScreenLeft>E.Until+UE_KINDA_SMALL_NUMBER))
            Earn(M,J,B.ScreenResult==EScreenResult::LaidOut,4,B.ScreenLeft);
    }
    for (int J=0;J<M.PlayerCount();++J)
    {
        auto& E=M.A[J].EarnedBite;
        if (!E.Tier) continue;
        if (E.Until<=M.Live) { E={}; continue; }
        const auto& Q=M.A[J];
        // A catch fake's lunge marks the pump fake (TripleThreat sets it as the read resolves).
        if (E.Source==2 && Q.Bite.Lunge>0) E.Source=3;
        const int H=M.Owner;
        if (H<0 || M.TeamOf(H)==M.TeamOf(J)) continue;
        const V2 To=M.A[H].P-Q.P;
        const bool Back=Q.Bite.Clip.IsNone() && To.Size()<=R.EarnRecoverM &&
            (Q.Face.GetSafeNormal()|To.GetSafeNormal())>=ShotOpenness::FacingCos;
        if (!Back) E.Away=true;
        else if (E.Away) E={};
    }
}

void TraceContact(FMatch& M,int I,bool Ok)
{
    if (M.Owner<0 || M.Phase!=EPlay::Carry) return;
    const auto& H=M.A[M.Owner];
    if (!H.CrossAge || H.Lay) return;
    auto& P=M.A[I];
    auto& G=P.GuardRead;
    const auto& D=M.MoveTiming(H.MoveClip);
    G.ContactAge=H.CrossAge;
    G.ContactOpen=H.Repeat ? D.RepeatExposureSStart : D.FirstExposureSStart;
    const float End=H.Repeat ? D.RepeatExposureSEnd : D.FirstExposureSEnd;
    G.ContactClose=FMath::Lerp(G.ContactOpen,End,M.PokeMultiplier(M.Owner)*ExposureScale(M,M.Owner));
    G.ContactLeft=H.Left;
    G.MissWhy=0;
    if (Ok) return;
    // The terms of FMatch::CanPoke, one bit each.
    uint8 W=0;
    if (M.Owner!=P.Victim) W|=1;
    if (H.CurtainChain || H.Air || H.Committed || H.Shield) W|=2;
    if (!M.Window(M.Owner,0)) W|=4;
    if ((M.Dribbling || H.CrossAge) && CarryBounce::Shielded(H.Left,H.Face^(P.P-H.P).GetSafeNormal())) W|=8;
    const bool Big=M.Wide(M.Owner,0);
    if (V2::Distance(P.P,H.P)>(Big ? M.T.RepeatPokeRangeM : M.T.StealRange)) W|=16;
    if ((P.Face|(H.P-P.P).GetSafeNormal())<(Big ? FMath::Cos(FMath::DegreesToRadians(M.T.RepeatPokeHalfAngleDeg)) : M.T.Cone)) W|=32;
    G.MissWhy=W;
}

void Report(const FMatch& M,int H,const TCHAR* Outcome)
{
    if (!M.Harness || H<0) return;
    const auto& P=M.A[H];
    const int D=P.TargetMark;
    auto Human=[&](int I){ return I>=0 && ((M.Basics || M.LocalTeams) ? !M.Cpu[I] : I==M.Selected); };
    COURT_REPORT(TEXT("DRIBBLE OUTCOME move=%.3f actor=%d defender=%d gap=%.1f clip=%s burst=%d repeat=%d sig=%d lock=%d human=%d humandef=%d outcome=%s"),
        P.LastCross,H,D,D>=0 ? Gap(M,H,D) : 0.f,*P.MoveClip.ToString(),int(P.GuardState.Burst),int(P.Repeat),
        int(P.SigMove==SigMoves::EMove::Handle),int(D>=0 && M.IsLockedDown(D)),int(Human(H)),int(Human(D)),Outcome);
}

// Handler CrossAge from a press dispatched at CrossAge Age to its contact: Act arms P.Reach=Poke
// on the press step and Steal() fires on the tick it counts down past .0001; the handler's own
// tick is counted once more so the estimate never lands early.
static float ReachLead(const FMatch& M,float Dt)
{
    const float Step=FMath::Max(Dt,UE_KINDA_SMALL_NUMBER);
    return Step*(1.f+FMath::CeilToFloat((M.T.Poke-.0001f)/Step));
}

static bool Recovering(const FMatch& M,int D,int H)
{
    const auto& Q=M.A[D];
    return Q.Retreat || Q.GuardState.Closing || Q.Velocity.Size()>M.DefenseRules.SetSpeedMps || !M.Facing(Q,M.A[H].P);
}

float ReadTrueChance(const FMatch& M,int H,int D)
{
    if (!M.IsPlayer(H) || !M.IsPlayer(D)) return 1.f;
    const auto& R=Rules();
    float Read=Tendency(Gap(M,H,D)).ReadTrue;
    if (M.IsLockedDown(D)) Read+=R.LockRead;
    if (Recovering(M,D,H)) Read-=R.RecoverRead;
    // Elite Handle in 3v3: a clean chain freezes or misdirects him more as Handle rises to 99.
    if (M.A[H].CleanChain) Read-=R.EliteRead*Elite(M,H);
    // Difficulty above 1 sharpens the reads; below 1 softens them.
    return 1.f-(1.f-FMath::Clamp(Read,0.f,1.f))/FMath::Max(R.Difficulty,.1f);
}

void Guard(FMatch& M,int I,FCommands& C,float Dt)
{
    if (M.Phase!=EPlay::Carry || M.TeamOf(I)==M.Team || M.Owner<0) return;
    const int H=M.Owner;
    const auto& Hd=M.A[H];
    if (!Hd.CrossAge && !Hd.Lay)
    {
        // The nearest defender reads the handle matchup, chooses a bounce and
        // times the contact with the same normal error as a move.
        const int D=PlainGuard(M,H);
        if (D<0) return;
        C.Reach=false;
        if (D!=I) return;
        const auto& R=Rules();
        auto& G=M.A[I].GuardRead;
        const float Rate=BounceRate(M,H);
        const float Next=BounceAt(M,H)+1.f/Rate;
        if (G.Choice!=3 || FMath::Abs(G.Move-Next)>.05f)
        {
            auto& Rolls=M.ReadRolls;
            G={};
            G.Move=Next;
            G.Choice=3;
            const float Edge=M.StealRating(I)-M.SecureHandle(H);
            const float Close=V2::Distance(M.A[I].P,Hd.P)<=R.PlainEngageM ? 1.f : .6f;
            const float Aggression=Close*FMath::Clamp(.32f+.011f*Edge,.08f,1.10f);
            if (Rolls.FRand()<R.PlainAttempt*Aggression)
            {
                const FAnchor T=Tendency(Gap(M,H,I));
                const float U1=FMath::Max(Rolls.FRand(),1e-6f), U2=Rolls.FRand();
                const float Z=FMath::Sqrt(-2.f*FMath::Loge(U1))*FMath::Cos(2.f*PI*U2);
                // Contact never lands before the bounce opens the window.
                G.PressAge=Next+FMath::Max(0.f,BounceWindow(M,H)*(.5f+T.TimingSigma*Z))-M.T.Poke;
            }
        }
        if (G.PressAge>=0 && !G.Pressed && M.Live+Dt>=G.PressAge && M.CanPoke(I,Hd.P,M.T.Poke))
        {
            G.Pressed=true;
            C.Reach=true;
        }
        return;
    }
    // Turbo+B blow-by keeps its own table.
    if (!Hd.CrossAge || Hd.Lay || Hd.GuardState.Burst) return;
    // No frame-perfect reaches during a handle move: only the planned attempt below.
    C.Reach=false;
    if (Hd.TargetMark!=I) return;
    auto& P=M.A[I];
    auto& G=P.GuardRead;
    const auto& R=Rules();
    const auto& D=M.MoveTiming(Hd.MoveClip);
    if (G.Move!=Hd.LastCross)
    {
        // One plan per move, rolled when the move is first seen.
        const float Gp=Gap(M,H,I);
        const FAnchor T=Tendency(Gp);
        const float Skill=FMath::Clamp(.5f-Gp/40.f,0.f,1.f);
        const float Read=ReadTrueChance(M,H,I);
        const float Aggression=M.Data[I].Style.Reach;
        float Try=T.Attempt*Aggression;
        if (M.IsLockedDown(I)) Try+=R.LockAttempt;
        if (Hd.Repeat) Try+=R.RepeatAttempt;
        // An elite clean chain draws harder commits as well as more bites.
        const float Over=FMath::Clamp(T.OverCommit*Aggression+(Hd.CleanChain ? R.EliteCommit*Elite(M,H) : 0.f),0.f,1.f);
        auto& Rolls=M.ReadRolls;
        G={};
        G.Move=Hd.LastCross;
        G.Choice=Rolls.FRand()<Read ? 0 : Rolls.FRand()<Over ? 2 : 1;
        // Reaction delay from the move's first motion. The read window opens at the sell; the AI
        // never reacts before it. A defender who bites does so inside the window: biting is
        // reacting to the sell, and a late reaction would be a read.
        const float Delay=FMath::Lerp(R.DelayMaxS,R.DelayMinS,Skill)*(.85f+.3f*Rolls.FRand());
        const float ReadOpen=D.SellS, ReadClose=ReadOpen+WindowS(M,H,I);
        G.ReactAge=G.Choice ? FMath::Clamp(Delay,ReadOpen,FMath::Max(ReadOpen,ReadClose-.03f)) : FMath::Max(ReadOpen,Delay);
        if (G.Choice==0 && Rolls.FRand()<FMath::Clamp(Try,0.f,1.f))
        {
            // Aim the contact at the middle of the exposure window, with a normal timing error.
            // Contact never lands before the window opens, and the reach never leaves before he
            // has reacted to the move (ReactAge): no press on information he has not seen yet.
            const float Open=Hd.Repeat ? D.RepeatExposureSStart : D.FirstExposureSStart;
            const float Close=Hd.Repeat ? D.RepeatExposureSEnd : D.FirstExposureSEnd;
            const float Width=FMath::Max(Close-Open,0.f)*ExposureScale(M,H);
            // Box-Muller from the shared stream.
            const float U1=FMath::Max(Rolls.FRand(),1e-6f), U2=Rolls.FRand();
            const float Z=FMath::Sqrt(-2.f*FMath::Loge(U1))*FMath::Cos(2.f*PI*U2);
            const float Contact=FMath::Max(Open,Open+Width*(.5f+T.TimingSigma*Z));
            G.PressAge=FMath::Max(G.ReactAge,Contact-ReachLead(M,Dt));
        }
    }
    const float Age=Hd.CrossAge;
    if (!Hd.Read.Resolved)
    {
        // Until the read resolves the plan is the whole command: no jump, special or swipe
        // can sell the fake for it.
        C.Jump=C.Ultimate=C.Palm=false;
        C.Spin=0;
        // Holding its spot or shading the true side keeps any lockdown turbo it already had.
        if (Age<G.ReactAge) C.Move={};
        // A read shades the true side; one going for the steal stays square and keeps the handler
        // inside reach as the move travels.
        else if (G.Choice==0 && G.PressAge>=0)
        {
            const V2 To=Hd.P-P.P;
            C.Move=To.Size()>R.AttemptCloseM ? To.GetSafeNormal()*.8 : V2{};
        }
        else if (G.Choice==0) C.Move=-Hd.Read.Fake*.6;
        else { C.Move=Hd.Read.Fake; C.Turbo=G.Choice==2; }
    }
    if (G.PressAge>=0 && !G.Pressed)
    {
        // Delayed visible geometry: the ball must have looked reachable (range, facing, the open
        // hand; never the exposure timing) for ReachSeeS. The reach then leaves no earlier than
        // the sigma-timed plan. Out of reach, it waits; past the planned window's close it gives
        // the attempt up.
        if (!M.CanPoke(I,Hd.P,0,true)) G.ReachSince=-1;
        else if (G.ReachSince<0) G.ReachSince=Age;
    }
    // Dispatch on the current age only: the reach is commanded now, so it never leaves before
    // PressAge (and so never before ReactAge).
    if (G.PressAge>=0 && !G.Pressed && Age>=G.PressAge-UE_KINDA_SMALL_NUMBER)
    {
        const float Open=Hd.Repeat ? D.RepeatExposureSStart : D.FirstExposureSStart;
        const float Close=Hd.Repeat ? D.RepeatExposureSEnd : D.FirstExposureSEnd;
        const float Last=FMath::Lerp(Open,Close,M.PokeMultiplier(H)*ExposureScale(M,H));
        // A contact that would land past the window he can see closing is no attempt at all. Nor
        // is one the move he has recognised will carry out of reach (a step-back): he knows its
        // authored travel as he knows its exposure, and never reads the handler's later state.
        const float Lead=ReachLead(M,Dt);
        const V2 Then=Hd.P+M.HandleDelta(Hd,Age,Age+Lead);
        const float Range=M.Wide(H,Lead) ? M.T.RepeatPokeRangeM : M.T.StealRange;
        if (Age+Lead>Last || V2::Distance(P.P,Then)>Range) G.Pressed=true;
        else if (G.ReachSince>=0 && Age-G.ReachSince>=R.ReachSeeS-UE_KINDA_SMALL_NUMBER)
        {
            G.Pressed=true;
            G.PressedAt=Age;
            C.Reach=true;
        }
    }
}
}

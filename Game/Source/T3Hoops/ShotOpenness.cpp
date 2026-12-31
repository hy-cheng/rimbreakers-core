#include "ShotOpenness.h"
#include "GameDifficulty.h"
#include "RimProtection.h"

namespace ShotOpenness
{
FOnRelease OnRelease;
FOnGreen OnGreen;

EAssist Assist(const FMatch& M, int Shooter)
{
    if (!M.IsPlayer(Shooter)) return EAssist::None;
    const bool Human = M.HumanControlled(Shooter);
    bool OpposingPlayer = false;
    for (int J : M.Opponents(Shooter))
        OpposingPlayer |= M.HumanControlled(J);
    if (Human == OpposingPlayer) return EAssist::None;
    if (!Human)
        for (int J : M.Teammates(Shooter))
            if (M.HumanControlled(J)) return EAssist::None;
    if (!FGameDifficulty::IsEasyDifficulty()) return EAssist::None;
    return Human ? EAssist::Human : EAssist::Opponent;
}

float FRead::Penalty() const
{
    return ContestPct * Team;
}

float VerticalShortfall(const FMatch& M, int Shooter, int Defender, EFinish Finish)
{
    return FMath::Max(0.f, float(M.ReleaseOffset(Shooter, Finish).Z) - M.AirHeight(M.A[Defender]) - VerticalBaseM);
}

// Apply reach to each earned contest before combining help. Perimeter
// releases already account for socket height, so use a smaller adjustment.
static float ReachScale(const FMatch& M,int Shooter,int Defender,bool Active,bool Inside)
{
    if (M.TeamSize!=3 || M.Ultimate) return 1.f;
    const int Gap=M.Data[Shooter].InchesOver(M.Data[Defender]);
    // Normal hand placement covers the first three inches. Beyond that,
    // preserve a bounded, continuous effect regardless of the two heights.
    const float Edge=FMath::Clamp((FMath::Abs(Gap)-3.f)/8.f,0.f,1.f);
    if (!Edge) return 1.f;
    if (Gap<0) return Active ? 1.f+.08f*Edge : 1.f;

    const auto& Q=M.A[Defender];
    const float Hand=Active ? .06f+.08f*float(RimProtection::Technique(M,Defender)) : 0.f;
    const float Lift=Active && Q.Air ? FMath::Max(0.f,M.AirHeight(Q)-M.Height(Shooter)) : 0.f;
    const float Recovered=(Hand+Lift)/float(8*CourtHeight::InchM);
    return 1.f-(Inside ? .66f : .40f)*FMath::Max(0.f,Edge-Recovered);
}

float Contest(const FMatch& M, int Shooter, int Defender, FVector2D At, EFinish Finish, bool* HandUp)
{
    const auto& Q = M.A[Defender];
    if (Q.Down > 0 || M.OffCourt(Defender)) return 0;
    const FVector2D To = At - Q.P;
    const double Gap = To.Size();
    const double Dot = Gap > .01 ? (Q.Face | To.GetSafeNormal()) : 1.;
    const bool Hand = Q.Palm > 0;
    const bool Active = M.TeamSize==3 && !Q.Stun && !Q.Broken &&
        (Q.Air ? M.OrdinaryBlock(Q) && M.BlockActive(Q) : Hand);
    if (Dot <= 0 || (!Active && Dot < FacingCos)) return 0;
    const bool Paint=Finish==EFinish::Lay || Finish==EFinish::Power || Finish==EFinish::Putback ||
        FVector2D::Distance(At,M.Rim(M.TeamOf(Shooter)))<=M.T.Close;
    float Angle=1, Extra=0;
    if (Active)
    {
        // A shooter can cross a jumping defender's shoulder in a few ticks.
        // Taper the pressure rather than losing all of it at 60 degrees.
        const auto Profile=RimProtection::Challenge(M,Defender);
        const float Scale=Paint ? 1.f : .5f;
        const float Weight=Profile.Shoulder*Scale;
        Angle=FMath::SmoothStep(.14f*(1-Weight),FacingCos-.21f*Weight,float(Dot));
        if (Angle<=0) return 0;
        Extra=Profile.ReachM*Scale;
    }
    if (HandUp) *HandUp = Hand;
    float Reach = (Hand ? HandUpM : 0.f)+M.Data[Defender].ContestBonus(Paint), Cap = 1;
    if (Q.Palm > 0 && !Q.Air && Q.Plant >= M.T.PlantTime && M.Data[Defender].MoveRadiusM > M.T.HandRange)
    {
        Reach += M.Data[Defender].MoveRadiusM - M.T.HandRange;
        Cap = ShadowCap;
    }
    // Vertical term. G3's FMatch::ContestShortfall owns the frame credit; it applies here only.
    const double Shortfall = M.ContestShortfall(Defender, VerticalShortfall(M, Shooter, Defender, Finish));
    const double Near = FMath::Sqrt(Gap * Gap + Shortfall * Shortfall);
    // Extend the strong part of the contest without reaching past the wide-open line.
    const float Extension=FMath::Clamp(WideOpenM-(ZeroM+Reach),0.f,Extra);
    const float FadeM=ZeroM-FullM+Extension-Extra;
    float C=FMath::Clamp(float((ZeroM+Reach+Extension-Near)/FadeM),0.f,1.f);
    if (C > 0 && Gap > .01 && (Q.Velocity | To.GetSafeNormal()) >= ClosingMps) C += ClosingAdd;
    const float Pressure=FMath::Min(C*Cap,Cap);
    const float Scale=Pressure>0 ? ReachScale(M,Shooter,Defender,Active,Paint || Finish==EFinish::Auto) : 1.f;
    return Angle*FMath::Min(Pressure*Scale,Cap);
}

static void SetBand(FRead& R)
{
    R.Band = R.Team >= .5f ? EBand::Contested : R.WideOpen ? EBand::WideOpen : EBand::OpenIsh;
}

FRead Read(const FMatch& M, int Shooter, FVector2D At, EFinish Finish)
{
    FRead R;
    R.WideOpen = true;
    float Second = 0, Third = 0, BestCap = 1;
    for (int J : M.Opponents(Shooter))
    {
        if (FVector2D::Distance(M.A[J].P, At) <= WideOpenM) R.WideOpen = false;
        bool Hand = false;
        float C = Contest(M, Shooter, J, At, Finish, &Hand);
        const bool Contact=Finish==EFinish::Lay && M.A[Shooter].Lay && M.A[Shooter].GatherDefender==J;
        if (C<=0 && !Contact) continue;
        const FEarned Space = Earned(M, J);
        if (Space.Scale < 1)
        {
            C *= Space.Scale;
            R.Earned = true;
            R.EarnedSource = Space.Source;
        }
        if (Contact)
        {
            // The shot was already disrupted on the ground. Credit the
            // stronger of that contact and the live challenge, never both.
            const float Body=.8f+.2f*RimProtection::Challenge(M,J).Shoulder;
            C=FMath::Max(C,Body*ReachScale(M,Shooter,J,false,true));
            R.WideOpen=false;
        }
        R.Contesters += C >= .5f ? 1 : 0;
        if (C > R.Top)
        {
            Third = Second;
            Second = R.Top;
            R.Top = C;
            R.Defender = J;
            R.GapM = FVector2D::Distance(M.A[J].P, At);
            R.HandUp = Hand;
            BestCap = FMath::Max(1.f, C);
        }
        else if (C > Second)
        {
            Third = Second;
            Second = C;
        }
        else
            Third = FMath::Max(Third, C);
    }
    // Each contribution is already after earned space, so a beaten defender adds only his scaled share.
    R.Team = FMath::Min(R.Top + SecondShare * Second + ThirdShare * Third, FMath::Max(TeamCap, BestCap));
    // Containment stays its own top case: never below 1.4, and a real double on top of it still counts.
    if (M.IsContained(Shooter)) R.Team = FMath::Max(R.Team, ContainedTeam);
    // Earned space is open-ish, never perfect.
    R.WideOpen &= !R.Earned;
    SetBand(R);
    return R;
}

static FRead LiveRead(const FMatch& M, int Shooter)
{
    const auto& P = M.A[Shooter];
    const EFinish Finish = P.Lay > 0 || P.Post.Hook ? EFinish::Lay :
        P.Finish == EFinish::Fade || P.Finish == EFinish::StepBack ? P.Finish : EFinish::Jumper;
    return Read(M, Shooter, P.P, Finish);
}

EBand LiveBand(const FMatch& M, int Shooter)
{
    return LiveRead(M, Shooter).Band;
}

FWindows LiveWindows(const FMatch& M, int Shooter)
{
    return Windows(M, Shooter, LiveRead(M, Shooter));
}

FRead Assumed(const FMatch& M, int Shooter, FVector2D At, bool Contested)
{
    FRead R;
    R.Team = R.Top = Contested ? 1.f : 0.f;
    if (M.IsContained(Shooter)) R.Team = ContainedTeam;
    // Wide open is geometric, as in Read: no opponent within 3 m of the release spot.
    R.WideOpen = R.Team <= 0;
    for (int J : M.Opponents(Shooter))
        if (FVector2D::Distance(M.A[J].P, At) <= WideOpenM) R.WideOpen = false;
    SetBand(R);
    return R;
}

FWindows Windows(const FMatch& M, int I, const FRead& Open, float RangeM, float LateralM)
{
    FWindows W;
    const auto& P = M.A[I];
    // Use the active gather. P.Finish can still read Lay on a later jumper.
    const bool Hook = P.Post.Hook && M.HumanControlled(I) && !M.Ultimate;
    const bool Lay = P.Lay > 0 || Hook;
    const float Range = RangeM >= 0 ? RangeM : float(FVector2D::Distance(P.P, M.Rim(M.TeamOf(I))));
    const float R = M.ZoneRating(I,Range,RangeM<0 ? P.P.Y : LateralM,Lay) + (P.Hot ? M.T.RailBoost : 0.f);
    const float C = Open.Team;
    W.GreenS = (GreenBaseS + GreenPerRatingS * R) * FMath::Max(GreenFloor, 1 - GreenSlope * C) *
        (Open.WideOpen ? WideGreen : 1.f) * (P.Planted ? SetSquareGreen : 1.f);
    // Reward a clean catch only while the shooter is still wide open.
    // Set Square already gives the larger plant bonus. Never stack the two.
    constexpr float CatchGreen=1.25f;
    if (P.CatchJumper && !Lay && Open.WideOpen && !P.Planted)
        W.GreenS *= CatchGreen;
    W.GoodS = GoodBaseS * FMath::Max(GoodFloor, 1 - GoodSlope * C);
    if (M.HumanControlled(I))
    {
        if (!FGameDifficulty::IsEasyDifficulty())
        {
            W.GreenBonus = W.MistimeCost = 15.f;
        }
        else if (!Lay && Assist(M,I) == EAssist::Human)
        {
            W.GreenS += .025f;
            W.GoodS += .030f;
            W.GreenBonus = 18.f;
            W.MistimeCost = 10.f;
        }
    }
    const bool HumanGreen=M.HumanGreens(I);
    const bool Fade=!Lay && P.Finish==EFinish::Fade;
    const bool OrdinaryFade=Fade && P.OrdinaryFade();
    if ((M.SeatRules[I].ShootingWindowScale || HumanGreen) && !M.Ultimate && !Lay)
    {
        // Keep the release grade and the displayed meter on one interval.
        const float Skill=FMath::Clamp((R-35.f)/55.f,0.f,1.f);
        W.GreenS=FMath::Min(W.GoodS,W.GreenS*(.22f+.78f*Skill));
    }
    if (HumanGreen && !Lay)
    {
        // Beyond the arc convert the range penalty into a tighter release.
        const float Extra=FMath::Max(0.f,Range-FMath::Min(M.T.Arc,M.ThreeLine())-M.SeatRules[I].DeepExtraM);
        const float Deep=Extra*M.T.Deep*M.Data[I].Ratings().DeepScale();
        const float Special=Fade && !OrdinaryFade ? M.T.FadeSpecialPenalty : 0.f;
        W.GreenS=FMath::Max(1.f/120.f,W.GreenS*FMath::Max(0.f,1.f-(Deep+Special)/100.f));
    }
    // Both human meters charge for leaning, including when a green is a
    // guaranteed make. Preserve the target and a reachable 60 Hz release.
    if (OrdinaryFade && !M.Ultimate && M.HumanControlled(I))
    {
        W.GreenS=FMath::Min(W.GreenS,FMath::Max(1.f/120.f,.60f*W.GreenS));
        W.GoodS*=.8f;
    }
    // A guaranteed jumper should reward a precise input. Keep one
    // reachable tick at 60 Hz, with a little extra margin for open looks.
    // Ordinary makes outside green still use the full Good window.
    if (HumanGreen && !Lay)
    {
        constexpr float HalfTick=1.f/120.f;
        W.GreenS=HalfTick+.08f*FMath::Clamp(W.GreenS-HalfTick,0.f,.08f);
    }
    if (Hook)
        W.TargetS = M.PostRules.HookS;
    else if (Lay)
    {
        // Running layup: the target sits at Peak of the real span.
        const float Span = P.LaySpan > 0 ? P.LaySpan : M.LayTiming.Span(M.MoveTiming(P.MoveClip).LayTime);
        W.TargetS = Span * M.LayTiming.Peak;
        // Preserve the rating and contest differences on fast takes. Avoid
        // clipping the late edge or leaving no selectable 60 Hz release.
        const float Scale=FMath::Min(1.f,Span/.6f);
        W.GreenS=FMath::Min(Span-W.TargetS,FMath::Max(1.f/120.f,W.GreenS*Scale));
        // Return some of the timing margin lost on quick, open takes.
        // Blend toward the late edge so better finishers keep an advantage
        // without moving the peak or extending the gather. At a contested
        // read (0.5+) the normal pressure window applies in full.
        if (M.HumanControlled(I) && !M.Ultimate && Scale<1.f && C<.5f)
        {
            const float Space=Open.WideOpen ? 1.f : .5f*(1.f-2.f*C);
            const float Relief=FMath::Min(.65f,1.2f*(1.f-Scale))*Space;
            W.GreenS+=Relief*(Span-W.TargetS-W.GreenS);
        }
    }
    else
        W.TargetS = M.ShotTarget(I, Range);
    return W;
}

float TimingPct(const FWindows& W, float OffsetS)
{
    const float Error = FMath::Abs(OffsetS);
    if (Error <= W.GreenS + 1e-4f) return W.GreenBonus;
    return Error <= W.GoodS + 1e-4f ? 0.f : -W.MistimeCost;
}
}

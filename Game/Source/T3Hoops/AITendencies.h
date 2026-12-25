#pragma once
#include "Scouting.h"
#include "HeroStyle.h"
#include "AIScreens.h"

namespace HoopsAI
{
// Select once when a team gains possession. Handle already includes
// progression and frame adjustments. Use a private draw so the choice
// never shifts shot, defensive, or set-play randomness.
inline int PreferredInitiator(const FMatch &M, int Side, int Trip)
{
    if (M.TeamSize != 3 || M.Basics || M.Human == Side) return INDEX_NONE;
    int Maker = INDEX_NONE, Handler = INDEX_NONE, Scorer = INDEX_NONE;
    for (int J : M.TeamPlayers(Side))
    {
        if (M.HumanControlled(J)) return INDEX_NONE;
        const auto &D = M.Data[J];
        if (Handler < 0 || D.Handle > M.Data[Handler].Handle) Handler = J;
        if (D.StarArchetype == "Playmaker" && (Maker < 0 || D.Handle > M.Data[Maker].Handle))
            Maker = J;
        // The best two-level scorer, with ball handling breaking ties.
        if (D.StarArchetype == "Scorer")
        {
            const auto &Best = M.Data[Scorer < 0 ? J : Scorer];
            if (Scorer < 0 || D.Finish + D.Range > Best.Finish + Best.Range ||
                (D.Finish + D.Range == Best.Finish + Best.Range && D.Handle > Best.Handle))
                Scorer = J;
        }
    }
    const int Primary = Maker >= 0 ? Maker : Handler;
    if (Scorer < 0 || Scorer == Primary) return Primary;
    const uint32 Key = HashCombineFast(uint32(M.Audit.Seed) ^ 0x494e4954u, uint32(Trip)*2u + uint32(Side));
    FRandomStream Draw(Key);
    return Draw.FRand() < .25f ? Scorer : Primary;
}

// Use the same rating thresholds as the defense. Scorers and corner shooters can
// earn a three on the normal EV curve, even below specialist range.
// This check must survive late-game reads that turn style biases off.
inline bool HasThreeRange(const FMatch &M, int I)
{
    const auto &D = M.Data[I];
    return M.TeamSize != 3 || M.HumanControlled(I) || D.ArcShot() >= M.T.Defense.ShooterRange ||
        (D.ArcShot() >= M.DefenseRules.PoorShooterBelow &&
         (D.StarArchetype == "Scorer" || FHeroStyle::Get(D.Id).Spot == FHeroStyle::Corner));
}

// A single awareness read per player and possession. A missed read keeps
// the normal freelance choices, never changes shooting skill or match RNG.
inline bool InsideFirst(const FMatch& M,int I)
{
    if (M.TeamSize!=3 || !M.IsPlayer(I) || M.HumanControlled(I)) return false;
    const auto& D=M.Data[I];
    if ((D.Power<70 && D.CourtInches()<77) || D.Handle>60 || D.ArcShot()>45 || HasThreeRange(M,I)) return false;
    const auto& R=D.Ratings();
    const float Awareness=(2*R.Vision+R.Composure)/3.f;
    const float Lapse=FMath::Clamp((72.f-Awareness)*.004f,.01f,.18f);
    const uint32 Key=HashCombineFast(uint32(M.Audit.Seed)^0x504f5354u,uint32(M.Id)*8u+uint32(I));
    return FRandomStream(int32(Key)).FRand()>=Lapse;
}

// Rank legal basketball options. Keep emergency clock and score reads
// independent of preference. Positioning and physical traits still apply.
struct FPlayerTendency
{
    enum EStyle { Default, Scorer, Playmaker, Sharpshooter, Highflyer, Lockdown, RimProtector };
    EStyle Style = Default;
    const FHeroStyle* Hero = nullptr;

    // Keep defensive assignments independent of where a player wants the ball.
    // Late-clock and human reads have no style and retain the shared policy.
    enum class EAttack { Neutral, Midrange, Perimeter, Playmaker, Slasher, Finisher, Screener, Support };
    EAttack Attack() const
    {
        if (!Hero) return EAttack::Neutral;
        if (Hero->Release==FHeroStyle::Midrange) return EAttack::Midrange;
        if (Hero->Spot==FHeroStyle::Corner || Style==Sharpshooter) return EAttack::Perimeter;
        if (ScreenSpecialist(Hero->Id)) return EAttack::Screener;
        if (Style==Playmaker) return EAttack::Playmaker;
        if (Style==Scorer) return EAttack::Slasher;
        if (Style==Highflyer || Style==RimProtector) return EAttack::Finisher;
        return EAttack::Support;
    }

    static FPlayerTendency Read(const FMatch &M, int I)
    {
        if (!M.IsPlayer(I) || M.HumanControlled(I) || M.Basics ||
            Deadline(M) <= M.ThreatRules.QuickClockS || ChasingMultipleScores(M) || LastTrip(M))
            return {};
        const auto* H=&FHeroStyle::Get(M.Data[I].Id);
        const auto Star = M.Data[I].StarArchetype;
        static const FName ScoreName("Scorer"), PassName("Playmaker"), ArcName("Sharpshooter"),
                           FlyName("Highflyer"), GuardName("Lockdown"), BigName("Rim Protector");
        if (Star == ScoreName) return {Scorer,H};
        if (Star == PassName) return {Playmaker,H};
        if (Star == ArcName) return {Sharpshooter,H};
        if (Star == FlyName) return {Highflyer,H};
        if (Star == GuardName) return {Lockdown,H};
        if (Star == BigName) return {RimProtector,H};
        return {};
    }

    // The designated roller can offer a pick one hold into the probe.
    // PlayScreen still owns readiness, release and the team cooldown.
    bool EarlyPick(const FMatch &M, int I) const
    {
        const auto &Call = M.Audit.Trio;
        const auto &P = M.A[I];
        const auto &H = M.A[M.Owner];
        const auto Role = Attack();
        return (Role == EAttack::Screener || (Role == EAttack::Finisher && Style == RimProtector)) &&
            I == Call.Roller && Call.Id == M.Id &&
            P.Route == ERoute::Space && !P.Cool && M.Live - Call.Started >= M.T.Partner.HoldS &&
            M.IsPlayer(H.Mark) && Gap(H.P,M.A[H.Mark].P) <= M.DefenseRules.EngageM + M.T.Partner.ScreenSideM;
    }

    float SellChance(float Chance, double Range, const FMatch &M, int I) const
    {
        if (!Hero || (Style != Scorer && Hero->Moves<1.5f) || Range <= M.T.DunkRadius || Range > M.T.Shot.OrdinaryThreeMaxM ||
            M.Data[I].Handle < M.ThreatRules.HighHandle * .8f ||
            Chance <= 0 || Chance >= 1) return Chance;
        return FMath::Lerp(Chance, 1.f, FMath::Min(.92f,Hero->Moves*.38f));
    }

    // Prefer high-value finishes without changing EV, the floor, or the
    // release forecast. Never promote a blocked shot or a failing grade.
    float ShotScale(const FLook &Shot, const FCourtRules &T) const
    {
        if (Shot.Utility <= 0 || Shot.Risk || Shot.Contested || Shot.Cmd.Special) return 1.f;
        if (!Hero) return 1.f;
        if (Shot.Points==T.Outside) return Shot.OpenThree ? Hero->Arc : 1.f;
        if (Shot.Finish==EFinish::Auto || Shot.Finish==EFinish::Power ||
            Shot.Finish==EFinish::Lay || Shot.Range<=T.Close)
            return FMath::Max(1.f,Hero->Inside);
        return Hero->Pullup;
    }

    float FeedBonus(const FMatch &M, const FDelivery &Feed) const
    {
        const auto Role = Attack();
        if ((Role != EAttack::Playmaker && Role != EAttack::Support && Role != EAttack::Screener &&
             Role != EAttack::Finisher && Style != Lockdown) ||
            Feed.Value <= 0 || Feed.Risk ||
            !Feed.ExchangeLane || Feed.Unsafe || Feed.Mandatory || Feed.Receiver == M.Passer ||
            !M.IsTeammate(M.Owner, Feed.Receiver)) return 0;
        if (Role == EAttack::Playmaker)
            return Hero->Feed*(Feed.Cut ? M.T.Pass.ValueCut : Feed.OpenPoints ? M.T.Pass.ValueOpen : 0.f);
        const auto Target = Read(M, Feed.Receiver).Attack();
        if (Feed.ArcCatch && Target == EAttack::Perimeter) return M.T.Pass.ValueOpen;
        if (Style == Highflyer) return 0.f;
        const bool Creator = Target == EAttack::Midrange || Target == EAttack::Slasher ||
            Target == EAttack::Playmaker || Target == EAttack::Finisher;
        return Feed.Open && (Creator || Feed.OpenPoints) ? M.T.Pass.ValueOpen : 0.f;
    }

    bool CutsBehind(const FMatch &M, int I, V2 Pocket) const
    {
        if ((Style != Highflyer && (!Hero || Hero->Cut<1.5f)) || !M.CanReceive(I) || !M.InFrontcourt(M.A[M.Owner].P) ||
            Gap(M.A[I].P, Pocket) < M.T.Partner.SpaceM) return false;
        // Keep the baseline clear for another live cutter and avoid a
        // slashing route through a planted defender.
        for (int J : M.Teammates(M.Owner))
            if (J != I && (M.A[J].Route == ERoute::Roll || M.A[J].Route == ERoute::Backdoor ||
                           M.A[J].Route == ERoute::Approach)) return false;
        for (int J : M.RivalOrder(I))
            if (LineGap(M.A[J].P, M.A[I].P, Pocket) < M.T.Gap) return false;
        return true;
    }

    float LobScale() const { return Hero ? Hero->Lob : 1.f; }
    float MoveScale() const { return Hero ? Hero->Moves : 1.f; }
    float DriveBias(bool Congested) const
    {
        if (!Hero) return 0.f;
        const float Bonus=Hero->Drive-1.f;
        if (!Congested || Bonus<=0) return Bonus;
        return Bonus * FMath::SmoothStep(75.f,98.f,float(FHiddenRatings::Get(Hero->Id).Contact));
    }

    // Score only an unoccupied, catchable slot. Home and safety outlets
    // remain candidates even if the preferred side is denied.
    double SpotValue(const FMatch &M, V2 At, float EV, bool Open) const
    {
        const double Ordinary = EV >= Gate(M, Deadline(M)) ? EV : 0.f;
        const auto Role = Attack();
        if (!Open) return Ordinary;
        if (Role == EAttack::Slasher)
        {
            // Receive facing the basket with a clear drive. Never displace a cutter.
            const auto Hoop = M.Rim(M.Team);
            const double Depth = Gap(At,Hoop);
            if (Depth <= M.T.Close || M.BeyondThree(Depth,At.Y)) return Ordinary;
            for (int J : M.Opponents(M.Owner))
                if (LineGap(M.A[J].P,At,Hoop) < M.T.Gap) return Ordinary;
            return Ordinary + .45;
        }
        if (Role != EAttack::Midrange && Role != EAttack::Perimeter) return Ordinary;
        const double Depth = Gap(At, M.Rim(M.Team));
        if (Depth > M.T.Shot.OrdinaryThreeMaxM) return Ordinary;
        const bool Three = M.BeyondThree(Depth, At.Y);
        if (Role == EAttack::Perimeter) return Ordinary + (Three ? .55 : 0.);
        if (Depth <= M.T.Close) return Ordinary;
        // A scorer is choosing where to receive and face up. Compare
        // make probability on a common two-point scale, so a three
        // clearing the shoot-now floor cannot erase a clean elbow.
        // Shot and delivery approval still use the actual point value.
        return Three ? EV * M.T.Inside / M.T.Outside : EV + .65;
    }
};
} // namespace HoopsAI

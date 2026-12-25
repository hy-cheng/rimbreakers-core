#pragma once
#include "Match.h"

namespace OffBall
{
// A null command denotes an AI seat. This query never changes simulation facing.
bool InboundReady(const FMatch& M,int I,const FCommands* Human);

// The off-ball plan reuses the perceived feed direction. Drop stale
// targets on a new touch and never take control of a human receiver.
inline bool KickReady(const FMatch& M,int I)
{
    if (!M.IsTeammate(M.Owner,I) || ((M.LocalTeams || M.Basics) ? !M.Cpu[I] : M.Selected==I) ||
        M.A[I].Route!=ERoute::Space || !M.A[I].Free() || M.A[I].Sealed || M.A[I].Post.Active)
        return false;
    if (M.Phase==EPlay::Pass)
    {
        const V2 Rim=M.Rim(M.Team);
        return !M.LobFlight && !M.PoweredPass && M.PassReceiver==I &&
            V2::Distance(M.Origin,Rim)<=M.T.Partner.SetRangeM &&
            M.BeyondThree(V2::Distance(M.Goal,Rim),M.Goal.Y);
    }
    const auto& Plan=M.Plans[I];
    return M.Phase==EPlay::Carry && Plan.Id==M.Id && Plan.Owner==M.Owner &&
        Plan.Phase==M.Phase && !Plan.FeedFacing.IsNearlyZero();
}

// Only plain travel and grounded support actions can replace the legs.
// Catch, pass and scoring takes must retain the authored socket timeline.
struct FSupport
{
    bool Travel, Brace, Cut, Signal;
    explicit FSupport(FName Clip)
        : Travel(Clip=="Run" || Clip=="Idle_Ready" || Clip=="Sprint_Turbo"),
          Brace(Clip=="OB_Screen" || Clip=="OB_Box_Out" || Clip=="BodyBlock_Brace" || Clip=="BoxOut_Seal"),
          Cut(Clip=="OB_Cut_L" || Clip=="OB_Cut_R" || Clip=="Cut_Plant"),
          Signal(Clip=="CallForBall") {}

    bool Active(const FMatch& Match,int32 Player) const
    {
        const auto& Athlete=Match.A[Player];
        return Match.TeamOf(Player)==Match.Team && Player!=Match.Owner && !Match.Ultimate && !Match.PosterLocked &&
            !Athlete.Slide && !Athlete.Air && !Athlete.Landing && (Travel || Brace || Cut || Signal);
    }

    bool Drives(ERoute Route) const
    {
        return Cut || Route==ERoute::Backdoor || Route==ERoute::Flash || Route==ERoute::Roll || Route==ERoute::Crash;
    }
};

// A snap restart has no approach stride. Present the same receiving frame
// as a moving outlet, but bind the whole pose and its world axis at spawn.
inline constexpr float CatchPhase=.25f;
inline const FName CatchTake("TT_K17_B05");

struct FInboundTarget
{
    bool Ready=false;
    FName Take=NAME_None;

    V2 Facing(const FMatch& M,int I) const
    {
        return Take.IsNone() ? M.A[I].Face : (M.A[M.Owner].P-M.A[I].P).GetSafeNormal();
    }
};

inline FInboundTarget InboundTarget(const FMatch& M,int I,FName Clip,const FCommands* Human)
{
    const FSupport Motion(Clip);
    if (!Motion.Travel || !Motion.Active(M,I) || !InboundReady(M,I,Human)) return {};
    const bool Planted=!M.Resetting && Clip=="Idle_Ready" && M.A[I].P!=M.A[M.Owner].P;
    return {true,Planted ? CatchTake : FName()};
}

inline float TurnToward(float From,float To,float Limit)
{
    return FMath::UnwindDegrees(From+FMath::Clamp(FMath::FindDeltaAngleDegrees(From,To),-Limit,Limit));
}

// The world target can cross directly behind a runner. The shortest
// direction then changes sign, but the relative chest angle is a bounded
// joint, not a circular heading. Keep the current side near the rear seam.
inline float TrackChest(float Previous,float Facing,float Target,float Dt,bool Fresh)
{
    const float Delta=FMath::FindDeltaAngleDegrees(Facing,Target);
    float Desired=FMath::Clamp(Delta,-53.f,53.f);
    if (Fresh) return Desired;
    if (FMath::Abs(Delta)>165.f && Previous*Delta<0) Desired=-Desired;
    return FMath::FInterpConstantTo(Previous,Desired,Dt,385.f);
}

struct FStep
{
    float Width, Cycle, Contact;
};

// Centimetres per full left/right cycle. Limit lateral reach independently
// of cadence so the inside foot always has room to close under the hips.
inline FStep Gait(float Speed,bool Side,bool Back,float Chop,float Scale=1.f,float Style=0.f)
{
    // A cycle contains two steps. Warp distance, including on turbo and
    // closeouts, without letting a short lateral clip set the clock.
    const float Run=FMath::SmoothStep(3.f,8.f,Speed);
    const float Walk=FMath::SmoothStep(1.5f,4.f,Speed);
    const float Sprint=FMath::SmoothStep(4.f,7.f,Speed);
    const float Steps=2.12f+.98f*Walk+.65f*Sprint+.06f*Chop-.04f*Style;
    const float Cycle=FMath::Max(72.f*Scale*(1-.08f*Chop),200.f*Speed/FMath::Min(Steps,2.2f+1.9f*Walk));
    const float Reach=Side ? 12.f : Back ? 21.f : 25.f+5*Run;
    return {(Side?22.f:Back?15.f:11.f)*Scale+Style,Cycle,FMath::Min(.43f,2*Reach/Cycle)};
}

inline float Advance(float Phase,float Metres,float CycleCm,float Dt)
{
    return FMath::Frac(Phase+FMath::Min(Metres*100.f/CycleCm,2.05f*Dt));
}

inline float NearestPlant(float Phase,float Beat)
{
    return FMath::Abs(FMath::FindDeltaAngleDegrees(Phase*360,Beat*360))>90.f ? .5f : 0.f;
}

// Phase correction uses a bounded forward increment. A possession change
// can begin half a cycle away from the sim beat. Never reverse a planted leg.
inline float Synchronize(float Old,float Next,float Beat,float Dt)
{
    const float Step=FMath::Frac(1.f+Next-Old);
    const float Error=FMath::FindDeltaAngleDegrees(Next*360,Beat*360)/360;
    const float Change=FMath::Clamp(Step+Error,Step*.65f,2.05f*Dt);
    return FMath::Frac(Old+Change);
}

inline float Pitch(float Speed,float Acceleration)
{
    const float Cruise=FMath::Lerp(3.f,17.f,FMath::SmoothStep(.7f,3.3f,Speed));
    // The motor reaches about 10 m/s^2 on the sustained launch. Avoid leaning
    // into the small velocity corrections of an established walk.
    const float Drive=FMath::SmoothStep(3.f,7.f,Acceleration)*FMath::SmoothStep(.6f,2.f,Speed);
    return FMath::Lerp(FMath::Clamp(Cruise+Acceleration*.9f,2.f,34.f),34.f,Drive);
}
}

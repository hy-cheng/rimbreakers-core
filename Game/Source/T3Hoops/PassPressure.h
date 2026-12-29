#pragma once
#include "CoreMinimal.h"
#include "HeightGroups.h"

struct FPassRelease
{
    FVector2D Hand{}, Error{};
    int CloseMask=0, LockMask=0;
    float ErrorChance=0, Lift=0;
    static constexpr float TipPoseS=.24f;
    // Finish the swipe and bring the hands back before securing the loose ball.
    static constexpr float TipRecoveryS=TipPoseS+.15f;
    // On an overhead jump outlet the ball starts above standing hands.
    // A leaping defender keeps the full interception window.
    static constexpr float OverheadLift=.8f;
    static constexpr float StandingWindup=.20f;
    static constexpr int MismatchInches=8;
    bool Standing=false;
    bool ToSeal=false; // Receiver's route is consumed when the ball leaves the passer.
    float Arc(float U) const { return Standing ? .43f*FMath::Sin(PI*U) : 0.f; }
    static constexpr bool Mismatch(int Passer,int Defender)
    {
        return CourtHeight::Large(Passer) && CourtHeight::Small(Defender) &&
               Passer-Defender>=MismatchInches;
    }
    // A raised direct pass clears short standing hands near the passer.
    // Retain normal reach downcourt and for any jumping defender.
    float StandingWindow(int Passer,int Defender,bool Jump,float EarliestU) const
    {
        return Standing && Mismatch(Passer,Defender) && !Jump ? FMath::Max(EarliestU,.48f) : EarliestU;
    }
    float OutletWindow(bool Jump,float EarliestU) const
    {
        return Jump ? EarliestU : FMath::Max(EarliestU,.84f);
    }
    bool Close(int J) const { return J>=0 && J<6 && (CloseMask & (1<<J)); }
    bool TipOnly(int J,double TravelM) const { return Close(J) || TravelM<=2.; }
    // Allow the ball to leave the hand before testing the defender. A timed
    // swipe or raised hand can meet it sooner than a passive reach.
    float Earliest(int J,int Guard,bool Active,float FlightS) const
    {
        if (!Close(J)) return 0;
        const float Delay=Active ? .025f : .095f-.00055f*Guard;
        return Delay/FMath::Max(.001f,FlightS);
    }
    float Radius(int J,float Reach,bool Active,bool Reaching=false) const
    {
        // A guard holding containment can obstruct the pocket, but must
        // commit to a poke, swipe or jump to extend across a wide outlet.
        if (Close(J) && (LockMask & (1<<J)) && Active && !Reaching)
            return FMath::Min(Reach,.72f);
        // At release, an idle defender can obstruct a throw through the body.
        // Reaching across the passing lane requires an active hand.
        return Close(J) && !Active ? FMath::Min(Reach*.62f,.33f) : Reach;
    }
};

struct FPassSpill
{
    FVector Velocity{};
    int Passer=-1;
    // Non-pass deflections share the flight, never the passer's turnover accounting.
    bool Bounced=false, Footrace=false, Stripped=false;
    bool FailedPickup=false; // Last owns a loss only on opponent recovery or out.
    double Restitution=.56, Retention=.78;
    float RollDecel=3.2f, RollRadians=0;
    bool Moving() const { return Footrace || Active(); }
    bool Active() const { return Passer>=0; }
    // True on floor contact beyond an enabled baseline, including a bounce within the tick.
    bool Step(FVector2D& Position,float& Height,float Gravity,float Dt,double Baseline=0);
};

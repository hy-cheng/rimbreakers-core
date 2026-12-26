#pragma once
#include "CoreMinimal.h"

// A rating describes ability, independent of preference or the chosen Ultimate.
// Values come from Hidden on the player's row and never reach the UI. An omitted
// block is neutral.
struct FHiddenRatings
{
    int CatchShoot=50;
    int PullUp=50;
    int Contact=50;
    int Security=50;
    int Accuracy=50;
    int Vision=50;
    int Screening=50;
    int Navigation=50;
    int Rebounding=50;
    int RimHelp=50;
    int Transition=50;
    int Composure=50;

    int Close=50;
    int Mid=50;
    int Long=50;
    int Deep=50;
    // Finish and Range as loaded. Only later changes to them move the zone values.
    int BaseFinish=-1;
    int BaseRange=-1;
    int CourtInches=0;
    int Zone(int Ability, int Current, int Base) const
    {
        return Base<0 ? Current : FMath::Clamp(Ability+Current-Base,0,100);
    }
    float DeepScale() const { return 1.f-.55f*Edge(Deep); }

    static float Edge(int Value) { return (Value-50)*.02f; }
    bool ScreenSpecialist() const { return Screening>=90; }
    bool RunsAhead() const { return Transition>=95; }
    bool PaintAnchor() const { return RimHelp>=90; }
    bool ArcTarget() const { return CatchShoot>=90; }

    float ShotAdjustment(bool Close,bool Catch,float Contest,bool Late) const
    {
        // Only contested inside attempts depend on contact finishing.
        const float Base=Close ? 0.f : Catch ? 5.f*Edge(CatchShoot) : 4.f*Edge(PullUp);
        return Base + (Close ? 7.f*Edge(Contact)*Contest : 0.f) +
            (Late ? 3.f*Edge(Composure) : 0.f);
    }
    float PassErrorScale() const { return 1.f-.24f*Edge(Accuracy)-.10f*Edge(Security); }
    // Calibrated around an ordinary 65 passer. Delivery and interception
    // are priced once, without an additional tax for a forward's rig.
    float PassSpeed() const { return 1.f+.0025f*(Accuracy-65); }
    float PickExposureM() const { return .002f*(65-Accuracy); }
    float LobError() const { return 1.f+.004f*(65-Accuracy); }
    float ScreenEdge(const FHiddenRatings& Defender) const
    {
        return 7.f*Edge(Screening)-6.f*Edge(Defender.Navigation);
    }
};

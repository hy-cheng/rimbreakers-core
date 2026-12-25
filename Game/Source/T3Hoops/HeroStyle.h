#pragma once
#include "CoreMinimal.h"

// Preferences rank legal choices. Physical responses are
// shared by the controller, the AI and its forecasts.
struct FHeroStyle
{
    enum ESpot { Any, Rim, Block, Elbow, Wing, Corner, Top };
    enum EDefense { Balanced, Press, Deny, Hedge, Drop, Switch };
    FName Id;
    ESpot Spot=Any;
    EDefense Defense=Balanced;
    float Burst=1, Stop=1, Turn=1;
    float Drive=1, Moves=1, Feed=1, Lob=1;
    float Inside=1, Pullup=1, Arc=1;
    float Reach=1, Cut=1, Relocate=1;

    enum ERelease { Standard, Quick, Midrange } Release=Standard;

    static const FHeroStyle& Get(FName Id);
};

#pragma once
#include "CoreMinimal.h"

// Preferences rank legal choices. Physical responses are
// shared by the controller, the AI and its forecasts.
// Values come from Style on the player's row. An omitted style is neutral.
struct FHeroStyle
{
    enum ESpot { Any, Rim, Block, Elbow, Wing, Corner, Top };
    enum EDefense { Balanced, Press, Deny, Hedge, Drop, Switch };
    ESpot Spot=Any;
    EDefense Defense=Balanced;
    // AI willingness to sprint, independent of ability and stamina.
    int OffensiveEffort=70;
    int DefensiveEffort=70;
    // Movement
    float Burst=1;
    float Stop=1;
    float Turn=1;
    // Ball decisions
    float Drive=1;
    float Moves=1;
    float Feed=1;
    float Lob=1;
    // Shot choices
    // Percent of possessions allowing ordinary dunks when physically eligible.
    int Dunk=100;
    float Inside=1;
    float Pullup=1;
    float Arc=1;
    // Off-ball
    float Reach=1;
    float Cut=1;
    float Relocate=1;

    enum ERelease { Standard, Quick, Midrange };
    ERelease Release=Standard;
};

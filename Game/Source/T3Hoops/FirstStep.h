#pragma once

// Additional drive over a forward Turbo launch. Time is in simulation seconds.
namespace FirstStep
{
    constexpr double Full=.35, End=.70, Rearm=1.20, FuelPremium=.25;
    constexpr double Shape(double Age)
    {
        return Age<0 || Age>=End ? 0. : Age<=Full ? 1. : (End-Age)/Full;
    }
    constexpr double Area(double Age)
    {
        return Age<=0 ? 0. : Age<=Full ? Age :
            1.5*Full-.5*(End-Age)*Shape(Age);
    }
    inline bool Ready(double Age,double SpeedSquared)
    {
        return Age>=Rearm && SpeedSquared<2.5*2.5;
    }
    inline double Cost(double Age,double Seconds)
    {
        return Seconds+FuelPremium*(Area(Age+Seconds)-Area(Age));
    }
}

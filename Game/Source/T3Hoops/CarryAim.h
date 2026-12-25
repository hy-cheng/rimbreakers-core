#pragma once

namespace CarryAim
{
    // Only remember who engaged, never a previous stick direction.
    inline bool Directed(int PreviousOwner, int Owner, double LengthSquared)
    {
        const double Minimum = PreviousOwner == Owner ? .03 : .05;
        return LengthSquared >= Minimum * Minimum;
    }
}

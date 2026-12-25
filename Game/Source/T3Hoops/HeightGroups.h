#pragma once

namespace CourtHeight
{
    constexpr bool Small(int Inches) { return Inches>0 && Inches<=72; }
    constexpr bool Large(int Inches) { return Inches>=79; }
    // Same on-court tiers for ball protection and rim defense. Unknown heights stay neutral.
    constexpr int Tier(int Inches) { return Small(Inches) ? -1 : Large(Inches) ? 1 : 0; }
    constexpr int Representative(int Inches)
    {
        return Inches<=0 ? Inches : Small(Inches) ? 70 : Large(Inches) ? 81 : 76;
    }
}

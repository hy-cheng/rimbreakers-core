#pragma once
#include <cmath>

// A missing measurement can use a reference for physical geometry but
// cannot win a matchup against a known player.
namespace CourtHeight
{
    constexpr double InchM=.0254;
    constexpr int Reference=76;
    constexpr int Difference(int A,int B) { return A>0 && B>0 ? A-B : 0; }
    constexpr double Metres(int Inches) { return (Inches>0 ? Inches : Reference)*InchM; }

    // Smoothly distribute a bounded reach or load bonus. Each inch matters
    // and exceptionally tall or short players stay within the tuning budget.
    inline float Share(int Inches)
    {
        const float Delta=float(Difference(Inches,Reference));
        return .5f+.5f*Delta/std::sqrt(Delta*Delta+16.f);
    }
    // Ranking a defender requires a real measurement. A missing height
    // earns no height credit, while the skill terms still apply.
    inline float Credit(int Inches) { return Inches>0 ? Share(Inches) : 0.f; }
}

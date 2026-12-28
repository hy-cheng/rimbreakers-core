#include "CarryAim.h"
#include "ContestedLayup.h"
#include "FirstStep.h"
#include "HeightGroups.h"
#include <cmath>
#include <iostream>
#include <string_view>

// Keep checks active in Release builds.
#define CHECK(expr) do { if (!(expr)) { std::cerr << __FILE__ << ':' << __LINE__ \
    << " failed: " #expr << '\n'; return 1; } } while (false)

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const std::string_view test = argv[1];
    if (test == "launch")
    {
        CHECK(!FirstStep::Ready(1.19, 0));
        CHECK(FirstStep::Ready(1.20, 2.49 * 2.49));
        CHECK(!FirstStep::Ready(1.20, 2.5 * 2.5));
        CHECK(FirstStep::Shape(0.35) == 1);
        CHECK(FirstStep::Shape(0.70) == 0);
        CHECK(std::abs(FirstStep::Shape(.525) - .5) < 1e-12);
        CHECK(std::abs(FirstStep::Area(.525) - .48125) < 1e-12);
        CHECK(std::abs(FirstStep::Cost(0, .5) - .616964285714286) < 1e-12);
        // Midpoint integration is exact on each linear millisecond interval.
        double area = 0;
        for (int ms = 1; ms <= 750; ++ms)
        {
            area += FirstStep::Shape((ms - .5) / 1000.) / 1000.;
            if (ms % 25 == 0)
                CHECK(std::abs(FirstStep::Area(ms / 1000.) - area) < 1e-12);
        }
        // A 350 ms plateau and a 350 ms triangle add 525 ms at 25% premium.
        for (int hz : {30, 60, 120})
        {
            double cost = 0;
            for (int i = 0; i < hz; ++i)
                cost += FirstStep::Cost(double(i) / hz, 1.0 / hz);
            CHECK(std::abs(cost - 1.13125) < 1e-10);
        }
    }
    else if (test == "aim")
    {
        for (int owner = 0; owner < 6; ++owner)
        {
            CHECK(CarryAim::Directed(-1, owner, .05 * .05));
            CHECK(CarryAim::Directed(owner, owner, .03 * .03));
            CHECK(!CarryAim::Directed(owner, owner, .029 * .029));
            CHECK(!CarryAim::Directed(owner, (owner + 1) % 6, .04 * .04));
        }
    }
    else if (test == "height")
    {
        CHECK(CourtHeight::Tier(0) == 0);
        CHECK(CourtHeight::Tier(72) == -1);
        CHECK(CourtHeight::Tier(73) == 0);
        CHECK(CourtHeight::Tier(78) == 0);
        CHECK(CourtHeight::Tier(79) == 0);
        CHECK(CourtHeight::Tier(80) == 1);
        for (int h = 60; h <= 96; ++h)
            CHECK(CourtHeight::Tier(CourtHeight::Representative(h)) == CourtHeight::Tier(h));
    }
    else if (test == "layup")
    {
        using namespace ContestedLayup;
        CHECK(Pick(.49, .25, .10) == ETake::Base);
        CHECK(Pick(.50, .25, .10) == ETake::Reverse);
        CHECK(Pick(.50, -.25, .08) == ETake::Hang);
        CHECK(Pick(.50, -.25, .07) == ETake::Scoop);
        CHECK(Pick(.50, 0, 0) == ETake::Contact);
    }
    else return 2;
    return 0;
}

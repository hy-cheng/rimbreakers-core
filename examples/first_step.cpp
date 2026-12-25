// Show how much Turbo a launch costs relative to steady running.
#include "FirstStep.h"
#include <iomanip>
#include <iostream>

int main()
{
    std::cout << "Seconds   Boost   Cumulative cost (steady sprint seconds)\n";
    std::cout << std::fixed << std::setprecision(3);
    for (int tick = 0; tick <= 60; tick += 6)
    {
        const double age = tick / 60.0;
        std::cout << age << "     " << FirstStep::Shape(age)
                  << "   " << FirstStep::Cost(0, age) << '\n';
    }
}

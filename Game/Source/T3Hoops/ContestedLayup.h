#pragma once

// Visual-only decision for an ordinary layup. Freeze once at gather.
// SideM is the defender offset toward the ball hand (+) or off hand (-).
// HeightM is defender minus finisher effective height in metres.
namespace ContestedLayup
{
enum class ETake : unsigned char { Base, Reverse, Hang, Contact, Scoop };

constexpr ETake Pick(double Contest, double SideM, double HeightM)
{
    if (!(Contest >= .5)) return ETake::Base;
    if (SideM >= .25) return ETake::Reverse;
    if (HeightM >= .08) return ETake::Hang;
    if (SideM <= -.25) return ETake::Scoop;
    return ETake::Contact;
}
}

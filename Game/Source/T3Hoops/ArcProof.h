#pragma once
#include "Match.h"

// Ability shots use the game's shot arc (design/live/BASKETBALL_FIRST.md, 18 Dec). One staging for
// the T3.Ultimate.AbilityArcs apex table and the editor -ArcProof side-view stills, so both fly
// the same shots: each ability, and a regular jumper by the same athlete from its release spot.
namespace ArcProof
{
struct FCase
{
    const TCHAR* Key;  // -ArcShot= value
    const TCHAR* Name; // Designer name (design/live)
    const TCHAR* Hero;
    double Range;      // Start distance from the rim
};
TConstArrayView<FCase> Cases();
const FCase* Find(const FString& Key);
// Athlete I holds the ball Range from its rim, square to it. Everyone else is out of reach,
// except Double Helix's required defender.
void Stage(FMatch& M,int I,const FCase& Case);
// Launch the ability, or with Jumper a regular jumper, from where I stands.
bool Launch(FMatch& M,int I,const FCase& Case,bool Jumper);
// Where the ability's ball leaves the hand, for the comparison jumper.
FVector2D ReleaseSpot(const FMatch& M,int I,const FCase& Case);
// The ball has left the shooter's hand.
bool Released(const FMatch& M);
}

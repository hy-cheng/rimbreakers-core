#pragma once
#include "CoreMinimal.h"

enum class EActionBanner : uint8 { Poster, Slam, Three, Rejected, Ankles, Buzzer, LaidOut, Tipped, Stolen, Ultimate, None };

// Snapshot the participants before a loose ball or inbound changes ownership.
struct FActionBanner
{
    EActionBanner Kind = EActionBanner::None;
    int Hero = -1, Other = -1;
    float Started = 0;

    void Poster(int Dunker, int Defender, float Now)
    {
        *this = {EActionBanner::Poster, Dunker, Defender, Now};
    }

    void Basket(int Shooter, int Points, bool Dunk, bool PosterLocked, float Now)
    {
        // Contact already raised the poster. Don't restart its entrance on release.
        if (PosterLocked) return;
        if (Dunk) *this = {EActionBanner::Slam, Shooter, -1, Now};
        else if (Points == 3) *this = {EActionBanner::Three, Shooter, -1, Now};
    }

    void Block(int Blocker, int Shooter, float Now)
    {
        *this = {EActionBanner::Rejected, Blocker, Shooter, Now};
    }
};

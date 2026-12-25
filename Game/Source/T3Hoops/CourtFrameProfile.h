#pragma once
#include "CoreMinimal.h"

// Opt-in, per-match profiling. Store intervals until the horn so sorting and
// reporting cannot stall a live frame. All counters are wall or hardware time.
struct FCourtFrameProfile
{
    void Begin(float Regulation);
    void Sample();
    void Report(FIntPoint Size) const;

private:
    TArray<float> Frame, Game, Render, GPU;
    double Last=0;
};

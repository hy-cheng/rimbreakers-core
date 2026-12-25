#pragma once
#include "Match.h"

#if WITH_EDITOR
// Post-report pose checks only. Use the two lineups in Build/Round7/Contact.txt.
// Stage the same moment for successive frames so the viewport catches up with the rail.
inline FString StageFinishProof(FMatch& Match, int Index)
{
    const int Take = Index / 6;
    const int Beat = Index % 3;
    const bool Pair=Take>=15;
    const int Actor = Pair ? (Take-15)%2 : Take < 3 ? Take : 2;
    Match.PosterVariant=-1;
    Match.PosterLocked=false;
    Match.PosterAge=0;
    const int Team = Actor / 2;
    const double Dir = Team ? -1 : 1;
    const V2 Rim = Match.Rim(Team);
    Match.Team = Team;
    Match.Owner = Match.Caller = Actor;
    Match.Goal = Match.ReboundSpot = Rim;
    Match.Origin = Rim - V2(Dir*5,0);
    Match.StopLeft = Match.Repair = Match.Pop = Match.Notice = Match.After = Match.TickCue = 0;
    Match.BrokenEnd = Match.Leader = -1;
    Match.Resetting = Match.OopFinish = Match.Bank = false;
    Match.Phase = EPlay::Dunk;
    Match.Sky = Take == 3;
    Match.Ultimate = Take < 3;
    for (int J=0; J<4; ++J)
    {
        Match.A[J] = FHooper{};
        Match.A[J].P = Rim - V2(Dir*(3.8+J),J%2 ? 2.5 : -2.5);
        Match.A[J].Face = V2(Dir,0);
    }
    Match.Duration = Match.Ultimate ? FMath::Max(.1f,Match.Data[Actor].UltimateFlightS) : .9f;
    const float U = Beat == 0 ? (Take >= 6 ? .63f : .94f) : 1.f;
    Match.Elapsed = Match.Duration * U;
    Match.Ball = Match.A[Actor].P = Rim - V2(Dir*5*(1-U),0);
    Match.Z = Match.T.RimHeight;
    if (Pair)
    {
        Match.PosterDunker=Actor;
        Match.PosterDefender=2+((Take-15)/2)%2;
        Match.PosterVariant=(Take-15)/4;
        Match.PosterAge=1;
        Match.PosterElapsed=Beat==0?0.f:.18f;
        Match.PosterStart=.63f*Match.Duration;
        Match.PosterSlamAt=.18f;
        Match.PosterDirection=V2(1,0);
        Match.PosterLocked=Beat<2;
        auto& Blocker=Match.A[Match.PosterDefender];
        Blocker.P=Rim-V2(.32,0);
        Blocker.Face=V2(-1,0);
        Blocker.Fallen=Blocker.Down=Match.PosterRecovery=1.4f;
        Match.A[Actor].P=Rim-V2(Beat==0?.55:0.,0);
    }
    if (Take == 5)
    {
        Match.Phase = EPlay::Carry;
        Match.Owner = 0;
        Match.Team = 0;
        Match.A[0].P = Match.Rim(0) - V2(2,0);
        Match.A[1].P = Match.Rim(0) - V2(2.36,.75);
        Match.A[2].P = Match.Rim(0) - V2(3.15,-.5);
        Match.A[3].P = Match.Rim(0) - V2(.95,.85);
        Match.A[3].Down = .57f;
        Match.A[3].Fallen = 1;
        Match.A[3].Pose = "React_Seated";
        Match.Ball = Match.A[0].P + V2(.46,0);
        Match.Z = 1.1f;
    }
    else if (Beat == 2)
    {
        Match.Phase = EPlay::Inbound;
        Match.Ultimate = false;
        Match.A[Actor].LongLanding = Match.Sky;
        Match.A[Actor].Landing = Match.T.LandingBlend * .75f;
        Match.Z -= .25f;
    }
    return FString::Printf(TEXT("Proof-%d-%s-%s"), Take, Index%6 < 3 ? TEXT("Broadcast") : TEXT("Profile"),
                           Beat == 0 ? TEXT("Approach") : Beat == 1 ? TEXT("Contact") : TEXT("Release"));
}
#endif

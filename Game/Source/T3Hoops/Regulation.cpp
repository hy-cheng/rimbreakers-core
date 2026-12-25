#include "Regulation.h"
#include "CourtReport.h"

void FRegulation::Input(FMatch &M)
{
    auto &A = M.A;
    auto &C = M.Script;
    for (int I = 0; I < 4; I++)
    {
        C[I] = {};
        M.Cpu[I] = false;
    }
    int F = Frame;
    // At a settled beat set feet and approach velocities only, never clocks or resources.
    auto Stage = [&](V2 V, V2 N, V2 L, V2 O) {
        if (M.Phase != EPlay::Carry)
            return;
        for (auto &P : A)
            if (!P.Free())
                return;
        A[0].P = V;
        A[1].P = N;
        A[2].P = L;
        A[3].P = O;
        for (auto &P : A)
            P.Velocity = {};
    };
    auto Shot = [&](int I, int At, int Hold, V2 Dir = V2::ZeroVector, bool Turbo = false) {
        if (F == At)
        {
            C[I].Move = Dir;
            C[I].Turbo = Turbo;
            C[I].Shoot = true;
        }
        if (F == At + Hold)
            C[I].Release = true;
    };
    M.Draw = 0;
    M.Carom = .9f;
    if (F < 201)
    {
        if (F == 0 || F == 120 || F == 180)
            Stage({0, 0}, {0, 5}, {1, 0}, {0, 4});
        M.Cpu[2] = M.Cpu[3] = true;
        Shot(0, 1, 5);
        if (F >= 25 && F < 42)
            C[0].Move = V2(0, .55);
        if (F == 120 || F == 180)
            C[0].Flick = V2(0, 1);
        if (F >= 153 && F < 180)
            C[0].Move = V2(0, F < 166 ? -1 : .12);
    }
    else if (F < 600)
    {
        if (F == 300)
        {
            FirstRing = M.Selected;
            C[M.Selected].Pass = true;
            Stage({-1, 4}, {2, 4}, {-6.5, 0}, {0, -4});
        }
        if (F == 305)
            C[2].Flick = {0, 1};
        if (F == 347)
            Stage({-6.35, 0}, {0, 4}, {-5.5, 0}, {0, -4});
        Shot(2, 360, 33, {1, 0});
        if (F==360) C[2].Stance=true; // Post-up fade.
        if (F >= 381 && F <= 393)
            C[0].Palm = true;
        if (F < 410)
            M.NextReceiver = 1;
    }
    else if (F < 1080)
    {
        if (F == 600)
        {
            Stage({.6, 2.2}, {0, 0}, {1.3, 0}, {-3, -3});
            if (A[1].Mark == 3)
                Swap(A[2].P, A[3].P);
        }
        if (F < 746)
            M.Cpu[0] = true;
        if (F >= 660 && F < 680)
            C[A[1].Mark].Move = (A[0].P - A[A[1].Mark].P).GetSafeNormal();
        if (F == 765)
            Stage({4, 0}, {0, 0}, {-3, 3}, {-3, -3});
        if (F == 780)
            C[1].Pass = true;
        if (F == 840)
            C[0].Pass = C[0].Lob = true;
        if (F == 948)
        {
            Stage({5, -4}, {7.9, 0}, {4, 4}, {3, -2});
            A[1].Velocity = {3, 0};
        }
        Shot(1, 948, 12, {1, 0});
        if (F < 975)
            M.NextReceiver = 3;
    }
    else if (F < 1440)
    {
        if (F == 1100)
        {
            Stage({1, 4}, {0, -4}, {-3, 4}, {-7.5, 0});
            A[3].Velocity = {-3, 0};
        }
        Shot(3, 1100, 12, {-1, 0});
        if (F < 1120)
            M.NextReceiver = 0;
    }
    else if (F < 1800)
    {
        if (F == 1459)
            Stage({5.7 - M.Speed(0,true) / 60, 0}, {2, -4},
                  {5.7, 1.45}, {3, 5});
        if (F == 1459)
        {
            // The staged drive begins at a full sprint, one tick before the shot.
            A[0].Velocity = V2(M.Speed(0,true), 0);
            C[0].Move = {1, 0};
            C[0].Turbo = true;
        }
        Shot(0, 1460, 12, {1, 0}, true);
        M.NextReceiver = 2;
    }
    else if (F < 2160)
    {
        if (F == 1800)
        {
            Stage({-5.15, -3.65}, {3, 3}, {0, 0}, {-6, -5});
            if (A[3].Mark == 1)
                Swap(A[0].P, A[1].P);
        }
        if (F < 2010)
            M.Cpu[3] = true;
        if (F == 2020)
            Stage({-4, 0}, {1, 5}, {0, 0}, {-5, 0});
        if (F == 2040)
            C[2].Pass = true;
    }
    else if (F < 2520)
    {
        if (F == 2160)
            Stage({4, 0}, {6, -4}, {0, 3}, {1, -3});
        if (F == 2180)
        {
            C[0].Special = true;
            C[0].Move = {1, 0};
        }
        M.NextReceiver = 2;
    }
    else if (F < 2880)
    {
        if (F == 2520)
            Stage({-4, 1.5}, {-9.5, 0}, {-5.5, 0}, {-8.5, 0});
        Shot(2, 2535, 15);
        M.Draw = 99.99f;
        C[1].Stance = true;
        if (M.Phase == EPlay::Shot && V2::Distance(A[3].P, M.ReboundSpot) > 1.11)
            C[3].Move = (M.ReboundSpot - A[3].P).GetSafeNormal();
    }
    else if (F < 3300)
    {
        if (F == 2880)
            Stage({10.2, .8}, {5.5, 0}, {5, -4}, {9.6, .1});
        Shot(1, 2895, 15);
        if (F < 2950)
            M.Draw = 99.99f;
        C[3].Stance = true;
        if (M.Phase == EPlay::Shot && M.Owner == 1 && M.Duration - M.Elapsed <= .326f && !A[0].Air)
            C[0].Jump = true;
        M.NextReceiver = 2;
    }
    else
    {
        if (F == 3300)
            Stage({-2, 4}, {-8.8, 0}, {-6.5, 0}, {0, -3});
        Shot(2, 3320, 33);
        if (F == 3344)
            C[1].Jump = true;
        if (M.Phase == EPlay::Loose)
            for (int I = 0; I < 4; I++)
                C[I].Move = (M.Goal - A[I].P).GetClampedToMaxSize(1);
    }
}
void FRegulation::Check(const FMatch &M, FName Key, int Actor, float Start, bool Ok, FString Evidence)
{
    if (Seen.Contains(Key))
        return;
    Seen.Add(Key);
    if (!Ok)
        Failed++;
    COURT_REPORT(TEXT("R3 t=%.2f..%.2f id=%d key=%s %s actor=%s owner=%s %s"), Start, M.Live,
           M.Id, *Key.ToString(), Ok ? TEXT("PASS") : TEXT("FAIL"), *M.Data[Actor].Id.ToString(),
           *M.Data[M.Owner].Id.ToString(), *Evidence);
}
void FRegulation::Observe(const FMatch &B, const FMatch &M)
{
    int F = Frame++;
    auto &A = M.A;
    auto Near = [](double X, double Y) { return FMath::Abs(X - Y) < .021; };
    auto GapTo = [&](int I, int J) { return V2::Distance(A[I].P, A[J].P); };
    auto Log = [&](FName Key, int Actor, float Start, bool Good, FString E) {
        Check(M, Key, Actor, Start, Good, E);
    };
    if (F == 6)
        Log("Fake", 0, 0,
            M.Phase == EPlay::Carry && A[0].Lock > 0 && !A[0].Hold && A[0].Fuel == 100 &&
                M.Message == "PUMP FAKE",
            FString::Printf(TEXT("hold=%.3f lock=%.2f fuel=%.1f"), B.A[0].Hold + 1.f / 60, A[0].Lock,
                            A[0].Fuel));
    if (F < 110 && A[2].Route == ERoute::Face && A[2].P.X > A[0].P.X)
        Slide = FMath::Max(Slide, float(FMath::Abs(A[2].Velocity.Y)));
    if (F == 108)
    {
        double Cos = A[2].Face | (A[0].P - A[2].P).GetSafeNormal();
        Log("Face", 2, 0, Slide > .2 && Cos >= .5 && A[2].Plant >= .25,
            FString::Printf(TEXT("slide=%.2f cos=%.3f plant=%.2f"), Slide, Cos, A[2].Plant));
        double Error = V2::Distance(A[3].P, A[1].P + ((A[0].P - A[1].P) * .25).GetClampedToMaxSize(1));
        Log("Deny", 3, 0, A[3].Route == ERoute::Deny && Error <= .25,
            FString::Printf(TEXT("laneError=%.3f"), Error));
    }
    if (F >= 120 && F < 170)
    {
        if (A[2].Broken)
            Stumble = FMath::Max(Stumble, A[2].Lock);
        if (B.A[0].Extra > 0)
            Step += V2::Distance(B.A[0].P, A[0].P);
        if (F == 152)
        {
            const auto& Reads=M.T.DefenderReads;
            const auto* Track=Reads.Beaten.IsEmpty() ? nullptr : Reads.Profiles.Find(Reads.Beaten[0]);
            Log("Break", 0, 2, ensureMsgf(Track,TEXT("Missing regulation break profile")) &&
                Near(M.Odds,45.65) && Near(Stumble,Track->RecoverStart) && Near(Step,.45),
                FString::Printf(TEXT("draw=0 odds=%.2f stumble=%.2f extra=%.3f"), M.Odds, Stumble, Step));
        }
    }
    if (F == 180)
        StartId = B.Id;
    if (F >= 180 && F < 270)
    {
        Flash |= M.Wide(0);
        if (B.Owner == 0 && M.Owner == 2)
        {
            Gap = GapTo(0, 2);
            float At = (F - 180) / 60.f;
            Log("RepeatPoke", 2, 3,
                Flash && Near(M.Odds, 15.65) && Near(At, .32) && M.Message == "STEAL" &&
                    M.Id == StartId + 1 && Gap <= 1.65,
                FString::Printf(TEXT("odds=%.2f wide=%d contact=%.3f gap=%.2f prevId=%d"), M.Odds, Flash, At,
                                Gap, StartId));
            Log("AutoSwitch", M.Selected, 3, GapTo(M.Selected, 2) <= GapTo(M.Selected ^ 1, 2),
                FString::Printf(TEXT("ring=%d gaps=%.2f,%.2f"), M.Selected, GapTo(0, 2), GapTo(1, 2)));
        }
    }
    if (F == 303)
        Log("Switch", M.Selected, 5, M.Selected == (FirstRing ^ 1),
            FString::Printf(TEXT("from=%d to=%d"), FirstRing, M.Selected));
    if (F == 334)
        Log("Replacement", 2, 5, Near(A[2].P.X + 6.5, 1) && Near(A[2].P.Y, 0),
            FString::Printf(TEXT("retreat=%.3f"), A[2].P.X + 6.5));
    if (F == 393)
    {
        Chance = M.ChancePct;
        Observed = M.Fading && Near(M.Distance, 5.75) && M.Phase == EPlay::Shot;
        Log("HandUp", 0, 6.35f, M.Contested && A[0].Palm && !A[0].Air && Near(GapTo(0, 2), 1.6),
            FString::Printf(TEXT("gap=%.3f palm=%.2f contest=%d penalty=%.0f"), GapTo(0, 2), A[0].Palm,
                            M.Contested, M.T.Contest));
    }
    if (F == 500)
        Log("Fade", 2, 6, Observed && Near(Chance, 71) && Near(M.T.FadeReach, .8) && M.Score[1] == 2,
            FString::Printf(TEXT("drift=%.2f pct=%.1f reach=%.2f score=%d"), M.Distance - 5, Chance,
                            M.T.FadeReach, M.Score[1]));
    if (F >= 600 && F < 750)
    {
        Set |= A[0].Route == ERoute::Set;
        Roll |= A[0].Route == ERoute::Roll;
        if (!B.ScreenHit && M.ScreenHit)
            Gap = GapTo(0, A[1].Mark);
        if (F == 749)
            Log("Pick", 0, 10, Set && Roll && M.ScreenHit && Near(Gap, .8),
                FString::Printf(TEXT("set=%d contact=%.3f roll=%d"), Set, Gap, Roll));
    }
    if (M.Phase == EPlay::Pass)
        Peak = FMath::Max(Peak, M.Z);
    if (F == 810 || F == 880)
    {
        bool Lob = F == 880;
        Log(Lob ? "Lob" : "Chest", Lob ? 0 : 1, Lob ? 14 : 13,
            M.Phase == EPlay::Carry && M.Owner == int(Lob) && M.Passer == int(!Lob) &&
                M.PassRate == (Lob ? 10 : 16) && !M.Oop && Near(Peak, Lob ? 3.05 : 1.35),
            FString::Printf(TEXT("speed=%.1f peak=%.2f passer=%d"), M.PassRate, Peak, M.Passer));
        Peak = 0;
    }
    if (F == 948)
        Cost = A[1].Fuel;
    if (F < 1080 && F > 948 && M.Phase == EPlay::Shot && B.Phase == EPlay::Carry)
    {
        LaunchAt = F;
        Chance = M.ChancePct;
        Cost -= A[1].Fuel;
        Observed = M.Scoop && A[1].Finish == EFinish::Lay;
    }
    if (F == 1050)
        Log("Layup", 1, 15.8f,
            Observed && Near(Chance, 79.6) && Near((LaunchAt - 960) / 60.f, .38) && Near(Cost, 0) &&
                M.Score[0] == 2,
            FString::Printf(TEXT("pct=%.2f release=%.3f debit=%.1f score=%d"), Chance,
                            (LaunchAt - 960) / 60.f, Cost, M.Score[0]));
    if (F == 1459)
        Speed = A[0].Velocity.Size() / M.Speed(0);
    if (F == 1100 || F == 1460 || F == 2180)
    {
        Cost = B.A[B.Owner].Fuel;
        StartId = B.Id;
        Cue = false;
    }
    if (M.Phase == EPlay::Dunk)
    {
        if (B.Phase != EPlay::Dunk)
        {
            LaunchAt = F;
            Cost -= A[M.Owner].Fuel;
            Observed = M.Sky      ? A[M.Owner].Used == M.Id
                       : F < 1440 ? A[3].Finish == EFinish::Auto && B.Open(3)
                                  : A[0].Finish == EFinish::Power;
        }
        Cue |= M.Sky && M.Duration - M.Elapsed <= M.T.LandingCue;
    }
    if (B.Phase == EPlay::Dunk && M.Phase == EPlay::Inbound)
    {
        bool Skill = F > 2160, Free = F < 1440;
        float Duration = (F - LaunchAt + 1) / 60.f;
        Log(Skill  ? "Skill"
            : Free ? "AutoDunk"
                   : "TurboDunk",
            B.Owner, LaunchAt / 60.f,
            Observed && Near(Duration, .9) &&
                Near(Cost, Skill  ? 30
                           : Free ? 0
                                  : 20) &&
                M.Score[B.Team] - B.Score[B.Team] == 2 &&
                (Free || (Skill ? Cue && A[0].Used == StartId : Near(Speed, M.T.Sprint))),
            FString::Printf(TEXT("air=%.3f debit=%.1f sprint=%.2f cue=%d used=%d outgoing=%d delta=%d"),
                            Duration, Cost, Speed, Cue, A[B.Owner].Used, StartId,
                            M.Score[B.Team] - B.Score[B.Team]));
    }
    if (F >= 1800 && F < 2010)
    {
        if (A[3].Route == ERoute::Backdoor)
        {
            if (!Plant)
                CutFrom = A[3].P;
            Plant |= A[3].Velocity.IsNearlyZero();
            Run = FMath::Max(Run, float(V2::Distance(CutFrom, A[3].P)));
        }
        if (A[3].Call)
            CallTicks++;
        if (F == 2009)
            Log("Cut", 3, 30, Plant && Run >= 1 && CallTicks >= 30,
                FString::Printf(TEXT("plant=%d run=%.2f signal=%.3f"), Plant, Run, CallTicks / 60.f));
    }
    if (F > 2040 && F < 2150 && B.Phase == EPlay::Pass && M.Phase == EPlay::Carry)
        Log("Pickoff", 0, 34,
            M.Owner == 0 && M.PickU >= .05 && M.PickU <= .95 && M.Id == B.Id + 1 &&
                A[2].Turnovers > B.A[2].Turnovers,
            FString::Printf(TEXT("u=%.3f turnovers=%d prevId=%d"), M.PickU, A[2].Turnovers, B.Id));
    if (F == 2550)
    {
        StartId = M.Id;
        Log("Jumper", 2, 42.25, M.Phase == EPlay::Shot && !M.Fading && !M.Scoop && !M.Perfect && !M.Made,
            FString::Printf(TEXT("hold=%.3f draw=%.2f pct=%.1f"), B.A[2].Hold + 1.f / 60, M.Draw,
                            M.ChancePct));
    }
    if (F == 2577)
    {
        Log("Crash", 3, 42.5,
            A[3].Route == ERoute::Crash && A[0].Route == ERoute::Box && A[1].Route == ERoute::Box,
            FString::Printf(TEXT("routes=%d,%d,%d target=%.2f"), int(A[3].Route), int(A[0].Route),
                            int(A[1].Route), M.ReboundSpot.X));
        Board = A[1].Sealed && M.Leader == 1;
        Rank = A[1].Rank;
        Rival = A[3].Rank;
    }
    if (F == 2650)
        Log("Seal", 1, 42.5,
            Board && Near(Rank, 109) && Near(Rival, 93) && M.Owner == 1 && M.Id == StartId + 1,
            FString::Printf(TEXT("sealLeader=%d rank=%.1f rival=%.1f prevId=%d"), Board, Rank, Rival,
                            StartId));
    if (F == 2910)
    {
        StartId = M.Id;
        Board = false;
    }
    if (F > 2910 && F < 2950 && !B.A[0].Air && A[0].Air)
        Board = B.Leader == 3 && B.A[3].Sealed && A[0].Takeoff >= 0;

    if (F > 2910 && F < 3030 && B.Phase == EPlay::Shot && M.Phase == EPlay::Loose)
    {
        Jump = M.Height(0);
        Board = Board && M.Reserved == 0 && A[3].Rank > A[0].Rank;
    }
    if (F > 2910 && F < 3030 && B.Phase == EPlay::Loose && M.Phase == EPlay::Carry)
    {
        LiftAt = F;
        Observed = A[0].Lay && A[0].Finish == EFinish::Putback && !M.Script[0].Shoot;
        Log("BoardJump", 0, 48.5,
            Board && Near(Jump, 1.25) && M.Owner == 0 && M.Id == StartId && Near(M.Clock, M.T.SecondChance),
            FString::Printf(TEXT("lift=%.3f override=%d clock=%.2f prevId=%d"), Jump, Board, M.Clock,
                            StartId));
    }
    if (F == 3100)
        Log("Putback", 0, 48.5, LiftAt > 0 && Observed && M.Score[0] == 8 && M.Scoop,
            FString::Printf(TEXT("secure=%.3f auto=%d score=%d"), LiftAt / 60.f, Observed, M.Score[0]));
    if (F >= 3300 && B.Phase == EPlay::Shot && M.Phase == EPlay::Loose)
        Log("Block", 1, 55,
            M.Last == 1 && !M.RimHit && M.Message == "BLOCK!" && Near(A[1].Air, .3) &&
                M.BlockGap <= M.OrdinaryReach(1) && M.Score[1] == 4,
            FString::Printf(TEXT("age=%.3f gap=%.3f iron=%d score=%d"), A[1].Air, M.BlockGap, M.RimHit,
                            M.Score[1]));
    if (M.Phase == EPlay::Final || M.OT || F > 3650)
        End(M);
}
void FRegulation::End(const FMatch &M)
{
    Finished = true;
    if(M.Harness)
    {
        Failed=!M.Audit.Summary(M);
        return;
    }
    Check(M, "Horn", M.Owner, 0,
          !M.OT && M.Phase == EPlay::Final && FMath::Abs(M.Live - 60) < .02 && M.Score[0] == 8 &&
              M.Score[1] == 4,
          FString::Printf(TEXT("live=%.3f score=%d-%d OT=%d"), M.Live, M.Score[0], M.Score[1], M.OT));
    int Missing = 0;
    for (FName Key :
         TArray<FName>{"Fake",        "Face",      "Deny",    "Break",   "RepeatPoke", "AutoSwitch", "Switch",
                       "Replacement", "HandUp",    "Fade",    "Pick",    "Chest",      "Lob",        "Layup",
                       "AutoDunk",    "TurboDunk", "Cut",     "Pickoff", "Skill",      "Jumper",     "Crash",
                       "Seal",        "BoardJump", "Putback", "Block",   "Horn"})
        if (!Seen.Contains(Key))
        {
            Missing++;
            Check(M, Key, M.Owner, 0, false,
                  TEXT("expected event absent; check preceding action or possession"));
        }
    COURT_REPORT(TEXT("R3 BASICS %s live=%.0f games=1 missing=%d failed=%d score=%d-%d"),
           Failed ? TEXT("FAIL") : TEXT("PASS"), M.Live, Missing, Failed, M.Score[0], M.Score[1]);
}

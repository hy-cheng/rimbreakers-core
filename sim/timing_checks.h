#pragma once
#include "HoopsData.h"
#include <cmath>

namespace RimParity {
// Completeness is assessed on authored rules, before InitializeMoveTiming scales a match copy.
struct TimingStatus {
    bool DefenderReact = false, StepBack = false, Moves = false, Branches = false, Trio = false;
    int StepMask = 0, Chains = 0, Fumbles = 0, TrioCount = 0;
    bool GameplayReady() const { return DefenderReact && StepBack && Moves && Branches; }
    bool Ready() const { return GameplayReady() && Trio; }
};

inline bool ValidReads(const FDefenderReads& R) {
    if (R.Profiles.Num() != 8 || R.Visual.Num() != 3) return false;
    TSet<FName> Names;
    for (const auto* Pair : {&R.Beaten, &R.TotallyBit, &R.Euro}) {
        if (Pair->Num() != 2) return false;
        for (int I = 0; I < 2; ++I) {
            if (!(*Pair)[I].ToString().EndsWith(I ? "_R" : "_L")) return false;
            Names.Add((*Pair)[I]);
        }
    }
    Names.Add("DefReach_Miss_L");
    Names.Add("DefReach_Miss_R");
    if (Names.Num() != 8) return false;
    for (const auto& P : R.Profiles) {
        const auto& D = P.Value;
        if (!Names.Contains(P.Key) || D.Root.Num() < 2 ||
            !(0 < D.WrongPlantS && D.WrongPlantS < D.RecoverStart && D.RecoverStart < D.RecoverEnd) ||
            D.Root.Num()-1 != std::round(D.RecoverEnd*30)) return false;
    }
    for (const char* Key : {"SwipeMiss_L", "SwipeMiss_R", "ChaseContest"}) {
        const auto* V = R.Visual.Find(Key);
        if (!V || V->Clip != FName(FString("A21_") + Key)) return false;
        if (V->Clip == "A21_ChaseContest") {
            if (!V->Cues.Contains("trail") || V->Cues.FindRef("trail") != 0 ||
                V->Cues.FindRef("extend") != 6.f/30 || V->Cues.FindRef("contact") != 10.f/30 ||
                V->Cues.FindRef("retract") != 17.f/30) return false;
        } else if (V->Cues.FindRef("wrong_plant") != 9.f/30 || V->Cues.FindRef("recover_start") != 12.f/30 ||
                   V->Cues.FindRef("recover_end") != 21.f/30) return false;
    }
    return true;
}

inline bool ValidMoves(const FCourtRules& R) {
    if (R.Spin.Clockwise.Num() != 2 || R.Spin.Counter.Num() != 2 || !(R.HandleMoveTimeScale > 0)) return false;
    for (const char* Move : {"Quick", "Hesitation", "Spin", "Between", "Behind", "Step_Back"}) {
        const bool Legacy = FName(Move) == "Between" || FName(Move) == "Behind" || FName(Move) == "Step_Back";
        for (const char* Suffix : {"_L", "_R", "_L_Repeat", "_R_Repeat"}) {
            const FName Name(FString("OB_") + Move + Suffix);
            const auto* D = R.MoveTiming.Find(Name);
            if (!D || D->DurationS <= 0 || D->Root.IsEmpty() != Legacy) return false;
            if (FName(Move) == "Spin") {
                const auto& Spins = Suffix[1] == 'L' ? R.Spin.Clockwise : R.Spin.Counter;
                if (Spins[Suffix[2] ? 1 : 0] != Name || D->SpinExitM.IsNearlyZero()) return false;
            }
        }
    }
    const auto* Euro = R.MoveTiming.Find("OB_Euro_Step");
    return Euro && Euro->LayTime > 0 && Euro->ReleaseS > 0 && !Euro->Root.IsEmpty();
}

inline bool ValidBranches(const FCourtRules& R, TimingStatus& S) {
    TSet<FName> From, To;
    for (const auto& E : R.HandleBranches) {
        const auto& B = E.Value;
        if (!R.MoveTiming.Contains(B.Source) || B.GuardRoot.Num() < 2 ||
            B.ForwardRoot.Num() != B.GuardRoot.Num() || !(B.DurationS > 0)) return false;
        if (B.Destination.IsNone()) {
            if (!R.FumbleClips.Contains(E.Key) || std::abs(B.DurationS-.7f) > .0001f) return false;
            ++S.Fumbles;
        } else {
            const auto* D = R.MoveTiming.Find(B.Destination);
            if (!D || !(B.ResumeS > 0 && B.ResumeS < (D->ReleaseS > 0 ? D->LayTime : D->DurationS))) return false;
            From.Add(B.Source);
            To.Add(B.Destination);
            ++S.Chains;
        }
    }
    for (const auto& E : R.MoveTiming) {
        if (!E.Key.ToString().StartsWith("OB_")) continue;
        const auto& D = E.Value;
        const auto* B = R.HandleBranches.Find(D.FumbleClip);
        if (!B || !B->Destination.IsNone() || !From.Contains(B->Source) || !To.Contains(B->Source) ||
            !R.FumbleClips.Contains(D.FumbleClip) || D.FumbleDurationS != B->DurationS ||
            !(D.FumbleSpawn.Z > 0 && D.ForwardSpawn.Z > 0 && D.ExitMps.SizeSquared() > 0)) return false;
    }
    return S.Chains >= 12 && S.Fumbles == 7 && R.FumbleClips.Num() == 7;
}

inline constexpr const char* TrioNames[] = {
    "Trio_ScreenSet", "Trio_ScreenRoll", "Trio_ScreenPop", "Trio_FightOver", "Trio_GoUnder",
    "Trio_ScreenBump", "Trio_BoxOut", "Trio_BoxPinned", "Trio_BoxSpinOff", "Trio_HelpStunt",
    "Trio_RotateSlide", "Trio_Closeout", "Trio_VCut", "Trio_Backdoor", "Trio_RelocateJog"
};

inline bool ValidTrio(const FTrioMotion::FProfiles& Rows, const TMap<FName,FMoveTiming>& Tracks) {
    for (const auto* Name : TrioNames)
        if (!Rows.Contains(Name)) return false;
    const auto& Set = Rows.FindChecked("Trio_ScreenSet");
    for (const auto& E : Rows) {
        const auto& D = E.Value;
        const auto* T = Tracks.Find(E.Key);
        if (!T || T->Root.Num() < 2 || D.Plants.Num() != T->Root.Num() ||
            D.Loop != (E.Key == "Trio_RelocateJog") || !T->Root[0].IsZero() ||
            !(0 <= D.ContactS && D.ContactS < D.HoldS && D.HoldS < D.ReleaseS &&
              D.ReleaseS < D.RecoverS() && D.RecoverS() == T->DurationS &&
              D.BlendInS > 0 && D.BlendOutS > 0 && D.BlendInS+D.BlendOutS <= T->DurationS)) return false;
        if (!D.Pair.IsNone()) {
            const auto* P = Rows.Find(D.Pair);
            if (!P || D.Pair == E.Key || P->Pair != E.Key || P->ContactS != D.ContactS ||
                D.ContactS != Set.ContactS) return false;
        }
        if (E.Key == "Trio_ScreenSet" || E.Key == "Trio_BoxOut" || E.Key == "Trio_BoxPinned") {
            const int Start = FMath::RoundToInt(D.HoldS*FTrioTiming::Hz);
            const int End = FMath::RoundToInt(D.ReleaseS*FTrioTiming::Hz);
            for (int I = Start; I <= End; ++I) if (D.Plants[I] != 3) return false;
        }
        if ((E.Key == "Trio_ScreenPop" || E.Key == "Trio_ScreenRoll") && D.Plants[0] != 3) return false;
        if ((E.Key == "Trio_ScreenSet" || E.Key == "Trio_HelpStunt") && !T->Root.Last().IsNearlyZero()) return false;
        if (D.Loop && std::abs(T->Root.Last().Size()-1.6) > .0001) return false;
        if (E.Key == "Trio_RotateSlide" && !T->Root.Last().Equals(FVector2D(-2.3,0))) return false;
        FVector2D Previous{};
        for (int I = 1; I < T->Root.Num(); ++I) {
            const auto Speed = (T->Root[I]-T->Root[I-1])*FTrioTiming::Hz;
            if (!std::isfinite(Speed.Size()) || (E.Key == "Trio_RotateSlide" && Speed.Size() > 3.0001) ||
                (I > 1 && (Speed-Previous).Size()*FTrioTiming::Hz > 30.002)) return false;
            Previous = Speed;
        }
    }
    const auto& A = Rows.FindChecked("Trio_BoxOut");
    const auto& B = Rows.FindChecked("Trio_BoxPinned");
    const auto& C = Rows.FindChecked("Trio_BoxSpinOff");
    const int Contact = FMath::RoundToInt(B.ContactS*FTrioTiming::Hz);
    return A.ContactS == B.ContactS && B.ContactS == C.ContactS && A.HoldS == B.HoldS &&
        B.HoldS == C.HoldS && A.ReleaseS == B.ReleaseS && A.RecoverS() == B.RecoverS() &&
        Set.ContactS == Rows.FindChecked("Trio_ScreenBump").ContactS &&
        Set.Plants[FMath::RoundToInt(Set.ContactS*FTrioTiming::Hz)] == 3 &&
        Tracks.FindChecked("Trio_BoxPinned").Root[Contact].Equals(Tracks.FindChecked("Trio_BoxSpinOff").Root[Contact]);
}

inline TimingStatus CheckTiming(const FCourtRules& R) {
    TimingStatus S;
    S.DefenderReact = ValidReads(R.DefenderReads);
    S.StepBack = R.StepBacks.Num() == 4;
    for (const auto& E : R.StepBacks) {
        const auto& D = E.Value;
        S.StepMask |= 1 << (2*int(D.Staggered) + int(D.LeftPush));
        S.StepBack &= E.Key == D.Clip && !D.Clip.IsNone() && D.Root.Num() >= 2 &&
            D.GuardSocket.Z > 0 && D.ForwardSocket.Z > 0 && D.HopDistanceM > 0 &&
            D.HopStartS >= 0 && D.HopStartS < D.LandS && D.LandS < D.ShotReleaseS &&
            D.ShotReleaseS < D.ContactS && D.ContactS <= D.DurationS;
    }
    S.StepBack &= S.StepMask == 15;
    S.Moves = ValidMoves(R);
    S.Branches = ValidBranches(R,S);
    S.TrioCount = R.Trio.Num();
    S.Trio = ValidTrio(R.Trio, R.MoveTiming);
    return S;
}
} // namespace RimParity

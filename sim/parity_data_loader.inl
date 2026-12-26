#pragma once

// Portable counterpart of ChargeRules.cpp and HoopsData.cpp::ImportMoveTiming.
// All times are authored seconds. FMatch scales its own copy in InitializeMoveTiming.
#include "HoopsData.h"
#include "timing_checks.h"
#include "Json.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <utility>

namespace RimParity {
using Object = TSharedPtr<FJsonObject>;
using Array = TArray<TSharedPtr<FJsonValue>>;

template<class T>
inline bool Read(const FString& Relative, T& Out) {
    FString Text;
    return FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / Relative)) &&
           FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Out);
}

inline Object Design(const char* File) {
    Object Data;
    if (!Read(FString("../design") / File, Data))
        std::fprintf(stderr, "[RimParity] Cannot read design/%s\n", File);
    return Data;
}

inline Object Art(const char* File) {
    FString Path = FString(RIM_DATA_ROOT "ArtSource/Animations/OffenseBasics_v2") / File;
    if (FString(File).StartsWith("TimingV2/")) {
#ifdef RIM_EMBEDDED_DATA
        const FString Portable = FString(RIM_DATA_ROOT) / File;
#else
        const FString Portable = FString("sim/timing_data") / (File + sizeof("TimingV2/") - 1);
#endif
        // A malformed portable table must never be masked by an older bake.
        if (FPaths::FileExists(Portable) || !FPaths::FileExists(Path)) Path = Portable;
    }
    FString Text;
    if (FFileHelper::LoadFileToString(Text, *Path)) {
        Object Data;
        const auto Reader = TJsonReaderFactory<>::Create(Text);
        if (FJsonSerializer::Deserialize(Reader, Data)) {
            Reader->SkipWS();
            if (Reader->Pos == Reader->Text.size()) return Data;
        }
    }
    std::fprintf(stderr, "[RimParity] Missing or malformed %s\n", *Path);
    return nullptr;
}

inline bool Fields(const Object& Data, std::initializer_list<std::pair<const char*, float*>> Members) {
    if (!Data) return false;
    for (auto [Key, Out] : Members)
        if (!Data->TryGetNumberField(Key, *Out) || !FMath::IsFinite(*Out)) return false;
    return true;
}

inline bool Integer(const Object& Data, const char* Key, int32& Out, int Minimum = 1) {
    double Value;
    if (!Data || !Data->TryGetNumberField(Key, Value) ||
        !(Value >= Minimum && Value <= MAX_int32) || int32(Value) != Value) return false;
    Out = int32(Value);
    return true;
}

inline bool Numbers(const Array& A, int Count) {
    if (A.Num() != Count) return false;
    for (const auto& N : A)
        if (!N || N->Type != EJson::Number || !FMath::IsFinite(N->AsNumber())) return false;
    return true;
}

inline bool Window(const Array& A, float& Start, float& End) {
    if (!Numbers(A, 2)) return false;
    Start = A[0]->AsNumber();
    End = A[1]->AsNumber();
    return Start >= 0 && Start < End && FMath::IsFinite(End);
}

inline bool Vector(const Array& A, FVector& V, double Scale = 1.) {
    if (!Numbers(A, 3)) return false;
    V = FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()) * Scale;
    return true;
}

// FBX local left/back centimetres to court right/forward metres.
inline bool Local(const Array& A, FVector& V, double Scale = .01) {
    if (!Vector(A, V, Scale)) return false;
    V.X = -V.X;
    V.Y = -V.Y;
    return true;
}

inline bool Charge(const Object& Root, FChargeRules& C) {
    if (!Root) return false;
    const auto S = Root->GetObjectField("signature");
    const auto U = Root->GetObjectField("ultimate");
    const auto A = Root->GetObjectField("awards");
    const auto Formats = U ? U->GetObjectField("formatScale") : nullptr;
    if (!S || !U || !A || !Formats) return false;

    auto Policy = [](const Object& Data, const char* Key, int Expected = 0) {
        double N;
        return Data->TryGetNumberField(Key, N) && N == Expected;
    };
    auto Flag = [&](const char* Key, bool Expected = false) {
        bool B;
        return Root->TryGetBoolField(Key, B) && B == Expected;
    };
    auto Positive = [](const Object& Data, const char* Key, double& Value) {
        return Data->TryGetNumberField(Key, Value) && FMath::IsFinite(Value) && Value > 0;
    };
    double Refill;
    if (!Positive(U, "refillMultiplier", Refill) || double(float(Refill)) != Refill) return false;
    C.RefillMultiplier = float(Refill);
    return Policy(Root, "schema", 1) && Policy(Root, "start") &&
        Fields(Root, {{"assistWindowS", &C.AssistWindowS}}) && C.AssistWindowS > 0 &&
        Positive(Root, "defenseAvailability", C.DefenseAvailability) && C.DefenseAvailability <= 1 &&
        Positive(Root, "defenseSkillAvailability", C.DefenseSkillAvailability) && C.DefenseSkillAvailability <= 1 &&
        Integer(S, "cost", C.Signature.Cost) && Integer(S, "segments", C.PowerSegments) &&
        C.PowerSegments <= MAX_int32 / C.Signature.Cost &&
        C.Signature.Cost / C.DefenseSkillAvailability + .5 <= MAX_int32 &&
        Positive(S, "awardScale", C.PowerScale) && C.PowerScale <= 1 &&
        Policy(S, "maxPerAthletePerGame") && Policy(S, "maxPerTeamPerGame") &&
        Policy(S, "maxPerAthletePerPossession", 1) && Policy(S, "turboCost") &&
        Integer(U, "cost", C.Ultimate.Cost) && Policy(U, "maxPerAthletePerGame") &&
        Policy(U, "maxPerTeamPerGame") && Positive(Formats, "2", C.PairScale) &&
        Positive(Formats, "3", C.TrioScale) && Integer(U, "screenAssist", C.ScreenAssist) &&
        Integer(U, "support2v2", C.SupportPair) && Integer(U, "support3v3", C.SupportTrio) &&
        Integer(U, "firstTrioMultiplier", C.FirstTrioMultiplier) &&
        Integer(U, "firstTrioByS", C.FirstTrioByS, 0) && Integer(U, "trioPlay", C.TrioPlay) &&
        Integer(U, "trioPlayStartS", C.TrioPlayStartS) && Integer(U, "trioPlayRefillMin", C.TrioPlayRefillMin) &&
        Integer(A, "make", C.Make) && Integer(A, "assist", C.Assist) && Integer(A, "stop", C.Stop) &&
        Integer(A, "defensiveBoard", C.DefensiveBoard) && Integer(A, "offensiveBoard", C.OffensiveBoard) &&
        Integer(A, "contest", C.Contest) && Policy(A, "shared") && Policy(A, "perfect") &&
        Policy(A, "forcedStumble") && Policy(A, "idlePerS") && Flag("highestDefensiveAwardPerMiss", true) &&
        Flag("bankOverflow") && Flag("awardSpecialActions") && Flag("resetAtHalftime") && Flag("resetAtOvertime");
}

inline void Ultimates(RimBridge::RosterTable& Roster) {
    Array Athletes;
    if (!Read("../design/ABILITIES_V2.json", Athletes)) return;
    for (const auto& Item : Athletes) {
        const auto& Athlete = Item->AsObject();
        if (!Athlete) continue;
        const auto Data = Athlete->GetObjectField("UltimateTiming");
        if (!Data) continue;
        FString Key = Athlete->GetStringField("Name");
        if (Key.IsEmpty()) Key = Athlete->GetStringField("Id");
        auto* Row = Roster.FindRow(FName(Key));
        if (!Row) continue;

        FUltimateTiming T;
        T.Clip = FName(Data->GetStringField("Clip"));
        T.Reaction = FName(Data->GetStringField("Reaction"));
        // Each kit supplies a different subset of the markers in UltimateTiming.h.
        bool Valid = !T.Clip.IsNone();
        auto Marker = [&](const char* Name, float& Out) {
            if (Data->HasField(Name))
                Valid &= Data->TryGetNumberField(Name, Out) && FMath::IsFinite(Out) && Out >= 0;
        };
        Marker("HalfSpinStart", T.HalfSpinStart);
        Marker("HalfSpinEnd", T.HalfSpinEnd);
        Marker("Spin1Start", T.Spin1Start);
        Marker("Spin1End", T.Spin1End);
        Marker("Spin2Start", T.Spin2Start);
        Marker("Spin2End", T.Spin2End);
        Marker("Ready", T.Ready);
        Marker("FakeStart", T.FakeStart);
        Marker("FakePeak", T.FakePeak);
        Marker("PivotPlant", T.PivotPlant);
        Marker("StepThrough", T.StepThrough);
        Marker("BallRelease", T.BallRelease);
        Marker("ScoreTime", T.ScoreTime);
        Marker("SpinStart", T.SpinStart);
        Marker("SpinEnd", T.SpinEnd);
        Marker("Takeoff", T.Takeoff);
        Marker("Apex", T.Apex);
        Marker("RimContact", T.RimContact);
        Marker("RimHangEnd", T.RimHangEnd);
        Marker("Land", T.Land);
        Marker("ReactionLand", T.ReactionLand);
        Marker("StartDistanceM", T.StartDistanceM);
        if (Valid) Row->UltimateTiming = T;
    }
}

inline bool Reactions(const Object& Meta, FDefenderReads& Reads) {
    float Hz;
    if (!Fields(Meta, {{"FPS", &Hz}}) || Hz != 30) return false;
    const auto Clips = Meta->GetObjectField("Clips");
    if (!Clips) return false;
    TMap<FName, FDefenderReaction> Profiles;
    for (const auto& Entry : Clips->Values) {
        const auto& Data = Entry.Value->AsObject();
        FDefenderReaction D;
        if (!Fields(Data, {{"RecoverStart", &D.RecoverStart}, {"RecoverEnd", &D.RecoverEnd}}) ||
            !Fields(Data->GetObjectField("Markers"), {{"wrong_plant", &D.WrongPlantS}})) return false;
        if (D.WrongPlantS != std::floor(D.WrongPlantS)) return false;
        D.WrongPlantS /= Hz;
        if (!(D.WrongPlantS > 0 && D.WrongPlantS < D.RecoverStart && D.RecoverStart < D.RecoverEnd)) return false;
        for (const auto& Point : Data->GetArrayField("RootM")) {
            FVector V;
            if (!Vector(Point->AsArray(), V)) return false;
            D.Root.Add(V);
        }
        if (D.Root.Num() < 2 || D.Root.Num() - 1 != std::round(D.RecoverEnd * Hz) ||
            D.Root[0].SizeSquared() != 0 || Profiles.Contains(FName(Entry.Key)) ||
            !(D.Sample(D.WrongPlantS).X * (Entry.Key.EndsWith("_L") ? -1 : 1) > 0)) return false;
        Profiles.Add(FName(Entry.Key), std::move(D));
    }
    for (const auto* Pair : {&Reads.Beaten, &Reads.TotallyBit, &Reads.Euro})
        for (FName Name : *Pair)
            if (!Profiles.Contains(Name)) return false;

    TMap<FName, FDefenderVisual> Visual;
    if (const auto Takes = Meta->GetObjectField("Visual")) {
        for (const auto& Entry : Takes->Values) {
            const auto& Take = Entry.Value->AsObject();
            const auto Marks = Take ? Take->GetObjectField("Markers") : nullptr;
            if (!Marks) return false;
            FDefenderVisual V;
            V.Clip = FName(Take->GetStringField("Clip"));
            if (V.Clip.IsNone()) return false;
            for (const auto& Cue : Marks->Values) {
                float Frame;
                if (!Cue.Value->TryGetNumber(Frame) || !FMath::IsFinite(Frame) ||
                    Frame < 0 || Frame != std::floor(Frame)) return false;
                V.Cues.Add(FName(Cue.Key), Frame / Hz);
            }
            Visual.Add(FName(Entry.Key), std::move(V));
        }
    }
    Reads.Profiles = std::move(Profiles);
    Reads.Visual = std::move(Visual);
    return true;
}

inline void Defenders(const Object& Tune, FCourtRules& Rules) {
    FDefenderReads R;
    if (!Fields(Tune, {{"HandleMargin", &R.HandleMargin}, {"AnkleBreakerPct", &R.AnkleBreakerPct},
                       {"FakeSideSpeedMps", &R.FakeSideSpeedMps}, {"LateralDotMin", &R.LateralDotMin}}) ||
        R.AnkleBreakerPct < 0 || R.AnkleBreakerPct > 100) return;
    auto Pair = [&](const char* Key, TArray<FName>& Out) {
        TArray<FString> Names;
        if (!Tune->TryGetStringArrayField(Key, Names) || Names.Num() != 2) return false;
        for (const auto& Name : Names) Out.Add(FName(Name));
        return !Out.Contains(NAME_None);
    };
    if (!Pair("Beaten", R.Beaten) || !Pair("TotallyBit", R.TotallyBit) || !Pair("Euro", R.Euro)) return;
    if (!Reactions(Art("TimingV2/DefenderReact/profiles.json"), R) || !ValidReads(R)) {
        std::fprintf(stderr, "[RimParity] Invalid TimingV2/DefenderReact/profiles.json\n");
        return;
    }
    Rules.DefenderReads = std::move(R);
}

inline bool StepTracks(const Object& Meta, const Object& Guard, const Object& Forward, FCourtRules& Rules) {
    float Hz;
    if (!Guard || !Forward || !Fields(Meta, {{"FPS", &Hz}}) || Hz != 30) return false;
    const auto Clips = Meta->GetObjectField("Clips");
    if (!Clips || Clips->Values.Num() != 4 || Guard->Values.Num() != 4 || Forward->Values.Num() != 4) return false;
    TMap<FName, FStepBackProfile> Profiles;
    int Variants = 0;
    for (const auto& Entry : Clips->Values) {
        const auto& Data = Entry.Value->AsObject();
        const auto G = Guard->GetObjectField(Entry.Key);
        const auto F = Forward->GetObjectField(Entry.Key);
        FStepBackProfile D;
        if (!G || !F || !Fields(Data, {{"HopStartS", &D.HopStartS}, {"LandS", &D.LandS},
            {"ShotReleaseS", &D.ShotReleaseS}, {"DurationS", &D.DurationS}, {"HopDistanceM", &D.HopDistanceM}})) return false;
        int Contact, Other;
        if (!Integer(G->GetObjectField("markers"), "contact", Contact) ||
            !Integer(F->GetObjectField("markers"), "contact", Other) || Contact != Other) return false;
        D.ContactS = Contact / Hz;
        for (float Time : {D.HopStartS, D.LandS, D.ShotReleaseS, D.DurationS})
            if (std::abs(Time*Hz-std::round(Time*Hz)) > .0001f) return false;
        for (const auto& Bind : {G,F}) {
            const auto Marks = Bind->GetObjectField("markers");
            int Release, End;
            if (!Integer(Marks, "release", Release) || Release != std::round(D.ShotReleaseS*Hz) ||
                !Integer(Marks, "ready", End) || End != std::round(D.DurationS*Hz)) return false;
        }
        if (!(D.HopDistanceM > 0 && D.HopStartS >= 0 && D.HopStartS < D.LandS &&
              D.LandS < D.ShotReleaseS && D.ShotReleaseS < D.ContactS && D.ContactS <= D.DurationS)) return false;
        D.Clip = FName(Entry.Key);
        const FString Foot = Data->GetStringField("PushFoot");
        const FString Landing = Data->GetStringField("Landing");
        if ((Foot != "l" && Foot != "r") || (Landing != "one_two" && Landing != "two_foot")) return false;
        D.LeftPush = Foot == "l";
        D.Staggered = Landing == "one_two";
        Variants |= 1 << (2 * int(D.Staggered) + int(D.LeftPush));
        const auto& Delta = Data->GetArrayField("HopDisplacementM");
        if (!Numbers(Delta, 2) || !Local(G->GetArrayField("release_cm"), D.GuardSocket) ||
            !Local(F->GetArrayField("release_cm"), D.ForwardSocket)) return false;
        D.HopDisplacementM = FVector2D(Delta[0]->AsNumber(), Delta[1]->AsNumber());
        if (D.HopDisplacementM.Y >= 0 || std::abs(D.HopDisplacementM.Size()-D.HopDistanceM) > .0001 ||
            D.GuardSocket.Z <= 0 || D.ForwardSocket.Z <= 0) return false;
        D.GuardSocket -= FVector(D.HopDisplacementM, 0);
        D.ForwardSocket -= FVector(D.HopDisplacementM, 0);
        for (const auto& Sample : G->GetArrayField("root_cm")) {
            FVector V;
            if (!Local(Sample->AsArray(), V)) return false;
            D.Root.Add(V);
        }
        if (D.Root.Num() < 2 || D.Root.Num() - 1 != std::round(D.DurationS * Hz) ||
            D.Root[0].SizeSquared() != 0 || Profiles.Contains(D.Clip) || D.Clip.IsNone()) return false;
        const auto& OtherRoot = F->GetArrayField("root_cm");
        if (OtherRoot.Num() != D.Root.Num()) return false;
        for (int I = 0; I < OtherRoot.Num(); ++I) {
            FVector V;
            if (!Local(OtherRoot[I]->AsArray(), V) || (!I && V.SizeSquared() != 0)) return false;
            if ((I == std::round(D.LandS*Hz) || I == std::round(D.ShotReleaseS*Hz)) &&
                (!FVector2D(V).Equals(D.HopDisplacementM) || !FVector2D(D.Root[I]).Equals(D.HopDisplacementM))) return false;
        }
        Profiles.Add(D.Clip, std::move(D));
    }
    if (Variants != 15) return false;
    Rules.StepBacks = std::move(Profiles);
    return true;
}

inline void Steps(FCourtRules& Rules) {
    const auto Tune = Design("STEP_BACK.json");
    TArray<FString> Left;
    float Stick, Away, Side, Speed;
    if (!Fields(Tune, {{"StickMinimum", &Stick}, {"AwayDot", &Away}, {"SideDeadZone", &Side},
                       {"StaggeredSpeedMps", &Speed}}) || Speed <= 0 ||
        !Tune->TryGetStringArrayField("LeftHanded", Left)) return;
    Rules.StepStickMinimum = Stick;
    Rules.StepAwayDot = Away;
    Rules.StepSideDeadZone = Side;
    Rules.StaggeredSpeedMps = Speed;
    Rules.LeftHanded.Reset();
    for (const auto& Id : Left) Rules.LeftHanded.Add(FName(Id));
    Rules.StepBacks.Reset();
    if (const auto Meta = Art("TimingV2/StepBack/profiles.json")) {
        if (!StepTracks(Meta, Art("TimingV2/StepBack/Guard/shots.json"),
                        Art("TimingV2/StepBack/Forward/shots.json"), Rules))
            std::fprintf(stderr, "[RimParity] Incomplete step-back tracks\n");
    }
}

inline bool RiskBands(const Object& Risk, FCourtRules& Rules) {
    float Gravity, Free;
    if (!Fields(Risk, {{"GravityMps2", &Gravity}, {"FreeFlightS", &Free}}) || Gravity <= 0 || Free < 0)
        return false;
    TArray<FHandleBand> Bands;
    for (const auto& Item : Risk->GetArrayField("Bands")) {
        const auto& B = Item->AsObject();
        FHandleBand Band;
        if (!Integer(B, "From", Band.From, 0) || !Integer(B, "Through", Band.Through) ||
            !Fields(B, {{"StartPct", &Band.StartPct}, {"EndPct", &Band.EndPct}}) ||
            Band.From >= Band.Through || Band.StartPct < 0 || Band.StartPct > 100 ||
            Band.EndPct < 0 || Band.EndPct > 100) return false;
        if (!Bands.IsEmpty() && Band.From != Bands.Last().Through && Band.From - 1 != Bands.Last().Through)
            return false;
        Bands.Add(Band);
    }
    if (Bands.IsEmpty()) return false;
    Rules.HandleBands = std::move(Bands);
    Rules.FumbleGravity = Gravity;
    Rules.FumbleFreeS = Free;
    return true;
}

inline void Gesture(FCourtRules& Rules) {
    const auto Tune = Design("SPIN_GESTURE.json");
    FSpinRules S;
    if (!Fields(Tune, {{"ArcDeg", &S.ArcDeg}, {"MaxS", &S.MaxS}, {"FlickBufferS", &S.FlickBufferS},
        {"ArrowGapS", &S.ArrowGapS}, {"Neutral", &S.Neutral}, {"StraightDeg", &S.StraightDeg},
        {"ReverseToleranceDeg", &S.ReverseToleranceDeg}, {"MaxStepDeg", &S.MaxStepDeg},
        {"MarkCorrectionDeg", &S.MarkCorrectionDeg}}) ||
        S.ArcDeg <= S.StraightDeg || S.ArcDeg > 360 || S.MaxS <= S.FlickBufferS ||
        S.FlickBufferS <= 0 || S.ArrowGapS <= 0 || S.Neutral >= Rules.InputMin ||
        S.MaxStepDeg >= 180 || S.MaxStepDeg < 90) return;
    Rules.Spin = std::move(S);
}

inline bool NormalizedRoot(const Object& Clip, int Last, FMoveTiming& D) {
    const auto& Track = Clip->GetArrayField("root_cm");
    if (Last <= 0 || !Track.IsValidIndex(Last)) return false;
    FVector Start, Finish;
    if (!Vector(Track[0]->AsArray(), Start) || !Vector(Track[Last]->AsArray(), Finish)) return false;
    const FVector2D End(Finish - Start);
    if (End.IsNearlyZero()) return false;
    if (Clip->HasField("spin_direction")) D.SpinExitM = -End * .01;
    for (int K = 0; K <= Last; ++K) {
        FVector Point;
        if (!Vector(Track[K]->AsArray(), Point)) return false;
        const FVector2D Delta(Point - Start);
        D.Root.Add(FVector2D(End | Delta, End ^ Delta) / End.SizeSquared());
    }
    return true;
}

inline bool Move(const Object& Clip, const Object& Data, const Object& Exit, const Object& Offsets,
                 const FString& ExitKey, float Free, bool Legacy, FMoveTiming& D) {
    const auto Marks = Clip->GetObjectField("markers");
    float Ready;
    if (!Data || !Fields(Marks, {{"ready", &Ready}}) || Ready <= 0 ||
        !Fields(Exit, {{"RadiusM", &D.BallRadiusM}, {"Restitution", &D.BounceRestitution}}) ||
        !Vector(Exit->GetArrayField("VelocityMps"), D.ExitMps)) return false;
    const bool Lay = Data->HasField("LayTime");
    if (Lay) {
        if (!Fields(Data, {{"LayTime", &D.LayTime}, {"LaneOpenS", &D.LaneOpenS},
                           {"ClipDurationS", &D.ClipDurationS}}) ||
            D.ClipDurationS <= 0 || D.LaneOpenS <= 0 || D.LaneOpenS >= D.LayTime) return false;
    } else {
        if (!Fields(Data, {{"DurationS", &D.DurationS}, {"BreakResolveS", &D.BreakResolveS}}) ||
            D.DurationS <= 0 || !Window(Data->GetArrayField("FirstExposureS"), D.FirstExposureSStart, D.FirstExposureSEnd) ||
            !Window(Data->GetArrayField("RepeatExposureS"), D.RepeatExposureSStart, D.RepeatExposureSEnd)) return false;
        Data->TryGetNumberField("GatherS", D.GatherS);
    }

    const float Rate = Ready / (Lay ? D.ClipDurationS : D.DurationS);
    const float Span = Lay ? D.LayTime : D.DurationS;
    if (Legacy) {
        // Older clips travel linearly and have only bounce/catch/ready cues.
        D.FumbleS = Marks->GetNumberField("bounce") / Rate;
        D.ChainCancelStartS = Marks->GetNumberField("catch") / Rate;
        D.ChainCancelEndS = D.DurationS;
    } else {
        int Last;
        if (!Integer(Marks, Lay ? "release" : "resolve", Last) || !NormalizedRoot(Clip, Last, D) ||
            !Fields(Data, {{"FumbleS", &D.FumbleS}}) ||
            !Window(Data->GetArrayField("ChainCancelS"), D.ChainCancelStartS, D.ChainCancelEndS)) return false;
        D.bSwitchesHand = Marks->HasField("hand_to_hand");
        if (Lay) D.ReleaseS = D.ClipDurationS * Last / Ready;
        if (D.GatherS > 0) {
            D.SetupBounceS = D.DurationS * Marks->GetNumberField("pound_bounce") / Last;
            if (!(D.SetupBounceS > 0 && D.SetupBounceS < D.GatherS && D.GatherS < D.FirstExposureSStart)) return false;
        }
    }
    if (!(D.FumbleS > 0 && D.FumbleS <= Span && D.ChainCancelStartS > 0 &&
          D.ChainCancelStartS < D.ChainCancelEndS && D.ChainCancelEndS <= Span + UE_KINDA_SMALL_NUMBER)) return false;
    D.SellS = Marks->GetNumberField("sell") / Rate;
    D.BiteAtS = D.FumbleS + (Offsets ? Offsets->GetNumberField(ExitKey) : 0);

    // Provisional values until both rigs validate. Only Branches enables the socket override.
    Local(Clip->GetArrayField("bounce_local_cm"), D.FumbleSpawn);
    D.ForwardSpawn = D.FumbleSpawn;
    if (Clip->GetStringField("hands").EndsWith("l")) D.ExitMps.X *= -1;
    D.FumbleClip = "Fumble";
    D.FumbleDurationS = FMath::Max(Free, Span - D.FumbleS);
    return true;
}

inline bool BranchRoot(const Object& Bind, int End, TArray<FVector2D>& Root) {
    const auto& Samples = Bind->GetArrayField("root_cm");
    if (Samples.Num() - 1 != End) return false;
    for (const auto& Sample : Samples) {
        FVector V;
        if (!Local(Sample->AsArray(), V)) return false;
        Root.Add(FVector2D(V));
    }
    return true;
}

inline bool Branches(const Object& Guard, const Object& Forward, const Object& Clips,
                     const TMap<FName, FName>& FumbleSources, FCourtRules& Rules) {
    if (!Guard || !Forward || Guard->Values.Num() != Forward->Values.Num()) return false;
    TMap<FName, FHandleBranch> Tracks;
    struct FRelease {
        FName Clip;
        FVector GuardSpawn, ForwardSpawn, Velocity;
    };
    TMap<FName, FRelease> Releases;
    for (const auto& Entry : Guard->Values) {
        const auto& G = Entry.Value->AsObject();
        const auto F = Forward->GetObjectField(Entry.Key);
        int End, OtherEnd;
        if (!Integer(G, "end", End) || !Integer(F, "end", OtherEnd) || End != OtherEnd ||
            G->GetStringField("source") != F->GetStringField("source") ||
            G->GetStringField("group") != F->GetStringField("group")) return false;
        FHandleBranch B;
        const FString Source = G->GetStringField("source");
        B.Source = FName(Source);
        const auto* D = Rules.MoveTiming.Find(B.Source);
        const auto Clip = Clips->GetObjectField(Source);
        float Ready;
        if (!D || !Clip || !Fields(Clip->GetObjectField("markers"), {{"ready", &Ready}}) || Ready <= 0 ||
            !BranchRoot(G, End, B.GuardRoot) || !BranchRoot(F, End, B.ForwardRoot)) return false;
        const float Rate = Ready / (D->ReleaseS > 0 ? D->ClipDurationS : D->DurationS);
        B.DurationS = End / Rate;
        const FName Name(Entry.Key);
        if (Name.IsNone() || Tracks.Contains(Name) || !B.GuardRoot[0].IsZero() || !B.ForwardRoot[0].IsZero()) return false;
        const auto Group = G->GetStringField("group");
        if (Group == "Chain") {
            B.Destination = FName(G->GetStringField("destination"));
            int Frame, Other;
            if (!Rules.MoveTiming.Contains(B.Destination) ||
                B.Destination != FName(F->GetStringField("destination")) ||
                !Integer(G, "destination_frame", Frame) || !Integer(F, "destination_frame", Other) ||
                Frame != Other) return false;
            for (const auto& Link : Tracks)
                if (Link.Value.Source == B.Source && Link.Value.Destination == B.Destination) return false;
            B.ResumeS = Frame / Rate;
        } else if (Group == "Fumble") {
            FRelease R;
            R.Clip = Name;
            if (!Local(G->GetArrayField("spawn_cm"), R.GuardSpawn) ||
                !Local(F->GetArrayField("spawn_cm"), R.ForwardSpawn) ||
                !Local(G->GetArrayField("velocity_mps"), R.Velocity, 1.)) return false;
            FVector Other;
            if (!Local(F->GetArrayField("velocity_mps"), Other, 1.) ||
                (Other-R.Velocity).SizeSquared() > 1e-8 || (R.Velocity-D->ExitMps).SizeSquared() > 1e-8 ||
                R.GuardSpawn.Z < D->BallRadiusM || R.ForwardSpawn.Z < D->BallRadiusM ||
                Releases.Contains(B.Source)) return false;
            Releases.Add(B.Source, R);
        } else return false;
        Tracks.Add(Name, std::move(B));
    }

    // Repeats reuse the base release. Legacy moves borrow the matching
    // handed release from LegacyExitSource. Missing releases fail the whole import.
    for (const auto& Source : FumbleSources)
        if (!Releases.Contains(Source.Value)) return false;
    Rules.HandleBranches = std::move(Tracks);
    for (auto& Pair : Rules.MoveTiming) {
        const auto* Release = Releases.Find(FumbleSources.FindRef(Pair.Key));
        if (!Release) continue;
        auto& D = Pair.Value;
        D.FumbleClip = Release->Clip;
        D.FumbleDurationS = Rules.HandleBranches.FindChecked(D.FumbleClip).DurationS;
        D.FumbleSpawn = Release->GuardSpawn;
        D.ForwardSpawn = Release->ForwardSpawn;
        D.ExitMps = Release->Velocity;
        Rules.FumbleClips.Add(D.FumbleClip);
    }
    return true;
}

inline void Handles(const Object& Reads, FCourtRules& Rules) {
    Gesture(Rules);
    const auto Risk = Design("HANDLE_RISK.json");
    const auto Round = Design("ROUND3_TUNING.json");
    if (!RiskBands(Risk, Rules) || !Round) return;
    float Scale;
    if (Fields(Round, {{"HandleMoveTimeScale", &Scale}}) && Scale > 0) Rules.HandleMoveTimeScale = Scale;

    const auto Clips = Art("Guard/clips.json");
    const auto Profiles = Round->GetObjectField("MoveTiming");
    const auto Crossover = Round->GetObjectField("Crossover");
    const auto Offsets = Reads ? Reads->GetObjectField("BiteOffsetS") : nullptr;
    const auto LegacyExit = Risk->GetStringField("LegacyExitSource");
    TArray<FString> LegacyMoves;
    if (!Clips || !Profiles || !Crossover || !Risk->TryGetStringArrayField("LegacyHandles", LegacyMoves)) return;

    TMap<FName, FName> FumbleSources;
    TArray<FName> CW, CCW;
    CW.SetNum(2);
    CCW.SetNum(2);
    for (const auto& Entry : Clips->Values) {
        const auto& Clip = Entry.Value->AsObject();
        if (!Clip) continue;
        FString Source = Entry.Key;
        const bool Repeat = Source.RemoveFromEnd("_Repeat");
        FString Key = Source;
        if (!Key.RemoveFromStart("OB_")) continue;
        if (Clip->GetStringField("group") == "Handle") {
            if (!Key.RemoveFromEnd("_L") && !Key.RemoveFromEnd("_R")) continue;
        } else if (!Profiles->HasField(Key)) continue;

        const auto Profile = Profiles->GetObjectField(Key);
        const bool Legacy = !Profile && LegacyMoves.Contains(Key);
        const FString ExitKey = Legacy ? LegacyExit : Key;
        const auto ExitSource = Profiles->GetObjectField(ExitKey);
        FMoveTiming D;
        if (!ExitSource || !Move(Clip, Legacy ? Crossover : Profile, ExitSource->GetObjectField("FumbleExit"),
                                Offsets, ExitKey, Rules.FumbleFreeS, Legacy, D)) continue;
        const FName Name(Entry.Key);
        const FString Turn = Clip->GetStringField("spin_direction");
        if (Turn == "CW") CW[Repeat] = Name;
        if (Turn == "CCW") CCW[Repeat] = Name;
        if (Legacy) Source = FString("OB_") + LegacyExit + Source.Right(2);
        FumbleSources.Add(Name, FName(Source));
        Rules.MoveTiming.Add(Name, std::move(D));
    }
    if (!CW.Contains(NAME_None)) Rules.Spin.Clockwise = std::move(CW);
    if (!CCW.Contains(NAME_None)) Rules.Spin.Counter = std::move(CCW);
    Rules.FumbleClips.Reset();
    Rules.HandleBranches.Reset();
    if (const auto Guard = Art("TimingV2/Guard/branches.json")) {
        if (!Branches(Guard, Art("TimingV2/Forward/branches.json"), Clips, FumbleSources, Rules))
            std::fprintf(stderr, "[RimParity] Incomplete handle branches\n");
    }
}

// Call after LoadTrio. Never start a parity match with a partial timing set.
inline bool Ready(const FCourtRules& Rules) {
    bool Earned = true;
    if (GConfig) GConfig->GetBool("Match", "EarnedSpecials", Earned, GGameIni);
    return (!Earned || Rules.Specials.PowerSegments > 0) && Rules.Spin.MaxS > 0 &&
           Rules.FumbleGravity > 0 && !Rules.HandleBands.IsEmpty() && CheckTiming(Rules).Ready();
}
} // namespace RimParity

inline RimParity::TimingStatus LoadParityData(FCourtRules& Rules, RimBridge::RosterTable& Roster) {
    FChargeRules Charge;
    if (RimParity::Charge(RimParity::Design("CHARGE.json"), Charge)) {
        Rules.Specials = Charge;
    } else {
        Rules.Specials = {};
        std::fprintf(stderr, "[RimParity] Missing or unsupported CHARGE.json policy\n");
    }
    RimParity::Ultimates(Roster);
    const auto Reads = RimParity::Design("DEFENDER_REACT.json");
    FCourtRules Pending = Rules;
    Pending.DefenderReads = {};
    Pending.StepBacks.Reset();
    Pending.MoveTiming.Reset();
    Pending.HandleBranches.Reset();
    Pending.FumbleClips.Reset();
    Pending.HandleBands.Reset();
    Pending.Spin = {};
    Pending.Trio.Reset();
    RimParity::Defenders(Reads, Pending);
    RimParity::Steps(Pending);
    RimParity::Handles(Reads, Pending);
    const auto Status = RimParity::CheckTiming(Pending);
    if (Status.GameplayReady()) Rules = std::move(Pending);
    else std::fprintf(stderr, "[RimParity] TimingV2 rejected: reactions=%d steps=%d mask=%d moves=%d branches=%d\n",
        Status.DefenderReact, Status.StepBack, Status.StepMask, Status.Moves, Status.Branches);
    return Status;
}

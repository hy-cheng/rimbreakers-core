#pragma once
#include "parity_data_loader.inl"

namespace RimParity {
// Portable subset of FTrioMotion::ReadProfiles. The staging manifest explicitly
// distinguishes reconstructed tracks from a skeleton/root-lock verified UE bake.
inline bool TrioRow(const Object& Row, FTrioTiming& Timing, FMoveTiming& Track) {
    int End;
    if (!Integer(Row, "EndFrame", End) || End != Row->GetArrayField("RootM").Num()-1 ||
        !Row->TryGetBoolField("Loop", Timing.Loop) ||
        !Fields(Row, {{"BlendInS", &Timing.BlendInS}, {"BlendOutS", &Timing.BlendOutS},
                      {"DurationS", &Track.DurationS}})) return false;
    if (Row->HasField("Pair")) {
        Timing.Pair = FName(Row->GetStringField("Pair"));
        if (Timing.Pair.IsNone()) return false;
    }
    const auto Markers = Row->GetObjectField("Markers");
    const auto Plants = Row->GetObjectField("Plants");
    auto Marker = [&](const char* Key, const char* Field, float& Seconds) {
        int Frame;
        return Integer(Markers, Key, Frame, 0) && Frame <= End &&
            Fields(Row, {{Field, &Seconds}}) && std::abs(Seconds-float(Frame)/FTrioTiming::Hz) <= 1e-6f;
    };
    float Recover;
    if (!Plants || !Marker("contact", "ContactS", Timing.ContactS) ||
        !Marker("hold", "HoldS", Timing.HoldS) || !Marker("release", "ReleaseS", Timing.ReleaseS) ||
        !Marker("recover", "RecoverS", Recover) || Recover != Track.DurationS) return false;

    Timing.Plants.SetNumZeroed(End+1);
    for (int Side = 0; Side < 2; ++Side) {
        const auto& Spans = Plants->GetArrayField(Side ? "r" : "l");
        if (Spans.IsEmpty()) return false;
        int Last = -1;
        for (const auto& Item : Spans) {
            const auto& Span = Item->AsArray();
            if (!Numbers(Span, 2)) return false;
            const double A = Span[0]->AsNumber(), B = Span[1]->AsNumber();
            if (!(Last < A && A <= B && B <= End && A == std::floor(A) && B == std::floor(B))) return false;
            for (int Frame = int(A); Frame <= int(B); ++Frame) Timing.Plants[Frame] |= 1 << Side;
            Last = int(B);
        }
    }
    for (const auto& Sample : Row->GetArrayField("RootM")) {
        FVector Point;
        if (!Vector(Sample->AsArray(), Point) || Point.Z != 0) return false;
        Track.Root.Add(FVector2D(Point));
    }
    Track.bSwitchesHand = false;
    Track.ClipDurationS = Track.BreakResolveS = Track.DurationS;
    return true;
}

inline bool TrioProfiles(const Object& Doc, FCourtRules& Rules) {
    if (!Doc || !Rules.Trio.IsEmpty()) return false;
    const auto Clips = Doc->GetObjectField("Clips");
    const auto& Axes = Doc->GetArrayField("Axes");
    int Rate, First;
    if (!Clips || !Integer(Doc, "FPS", Rate) || Rate != FTrioTiming::Hz ||
        !Integer(Doc, "FirstFrame", First, 0) || First != 0 ||
        !Doc->GetStringField("Path").Equals("/Game/Hoops/{bind}/TimingV2/{clip}") ||
        Axes.Num() != 3 || !Axes[0]->AsString().Equals("right") ||
        !Axes[1]->AsString().Equals("forward") || !Axes[2]->AsString().Equals("up")) return false;

    FTrioMotion::FProfiles Pending;
    TMap<FName,FMoveTiming> Tracks;
    for (const auto& Entry : Clips->Values) {
        const auto& Name = Entry.Key.Data;
        if (!Name.starts_with("Trio_") || Name.size() >= 1024 ||
            Name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
            return false;
        const FName Key(Entry.Key);
        if (Pending.Contains(Key) || Rules.MoveTiming.Contains(Key) ||
            !TrioRow(Entry.Value->AsObject(), Pending.FindOrAdd(Key), Tracks.FindOrAdd(Key))) return false;
    }
    if (!ValidTrio(Pending, Tracks)) return false;
    for (auto& E : Tracks) Rules.MoveTiming.Add(E.Key, std::move(E.Value));
    Rules.Trio = std::move(Pending);
    return true;
}

// Wave 2 bridge calls this after LoadParityData and before RimParity::Ready.
inline bool LoadTrio(FCourtRules& Rules) {
    if (TrioProfiles(Art("TimingV2/Trio/profiles.json"), Rules)) return true;
    std::fprintf(stderr, "[RimParity] Invalid or conflicting TimingV2/Trio/profiles.json\n");
    return false;
}
} // namespace RimParity

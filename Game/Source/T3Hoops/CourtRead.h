#pragma once
#include "Match.h"

// Live containment is authoritative. Keep the event only for a brief release
// tail so a one-step stop can be read, and never carry it across possessions.
struct FCourtRead
{
    // Exact event spellings only. Never forward arbitrary gameplay text to the notice strip.
    static FString Notice(const FString& Event,const FString& Ultimate,bool Comic)
    {
        if (Event==TEXT("HALFTIME") || Event==TEXT("FINAL") || Event==TEXT("OVERTIME")) return Event;
        if (Event==TEXT("SUDDEN DEATH")) return TEXT("OVERTIME");
        if (Event==TEXT("ULTIMATE")) return Ultimate;
        if (Event==TEXT("STEAL") || Event==TEXT("RUSH STEAL")) return TEXT("STEAL");
        // OOP is the lob launch. Only a resolved alley may own a notice.
        // Let a dedicated comic call own its play, including queued scores.
        if (Comic) return {};
        if (Event==TEXT("ALLEY-OOP") || Event==TEXT("BUCKET") || Event==TEXT("BUCKET  +2") ||
            Event==TEXT("SLAM") || Event==TEXT("SLAM  +2") ||
            Event==TEXT("SPLASH") || Event==TEXT("SPLASH  +3") ||
            Event==TEXT("POSTER") || Event==TEXT("BLOCK!") ||
            Event==TEXT("LAID OUT!") || Event==TEXT("ANKLE BREAK")) return Event;
        return {};
    }

    int Handler=INDEX_NONE, Defender=INDEX_NONE, Possession=INDEX_NONE;
    float Until=0;
    void Started(int H,int D,int Id,float Now)
    {
        Handler=H; Defender=D; Possession=Id; Until=Now+.55f;
    }
    void Ended(int H,int D,float Now)
    {
        if (Handler==H && Defender==D) Until=FMath::Min(Until,Now+.22f);
    }
    bool Recent(const FMatch& M) const
    {
        return M.Phase==EPlay::Carry && M.Id==Possession && M.Owner==Handler && M.Live<Until;
    }

    // Reserve a lane on the nearest edge. Leave room for both lower skill
    // banners and the action banner, and separate co-linear off-camera players.
    static V2 Edge(V2 Feet,V2 Size,float Top,float Bottom,TArray<FBox2D>& Occupied)
    {
        const V2 Lo(38,Top), Hi(Size.X-38,Size.Y-Bottom);
        const V2 Anchor(FMath::Clamp(Feet.X,Lo.X,Hi.X),FMath::Clamp(Feet.Y,Lo.Y,Hi.Y));
        const bool Side=Feet.X<40 || Feet.X>Size.X-40;
        for (int N=0;N<60;++N)
        {
            const double Offset=((N+1)/2)*(N%2 ? 56. : -56.);
            const V2 At=Anchor+(Side ? V2(0,Offset) : V2(Offset,0));
            if (At.X<Lo.X || At.X>Hi.X || At.Y<Lo.Y || At.Y>Hi.Y) continue;
            const FBox2D Slot(At-V2(27,27),At+V2(27,27));
            if (Occupied.ContainsByPredicate([&](const FBox2D& Box){return Box.Intersect(Slot);})) continue;
            Occupied.Add(Slot);
            return At;
        }
        return Anchor;
    }
};

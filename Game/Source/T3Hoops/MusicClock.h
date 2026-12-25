#pragma once
#include <algorithm>

// Music starts on a simulation tick boundary. A negative timeline offset is
// waiting time before the first sample, never a negative seek into the file.
// That normal marker crossing plays from sample 0: the part of a frame the tick
// boundary falls behind the exact crossing is Late, and it stays in the buzzer
// error. Only a match shorter than the lead-in seeks, once, from tip-off.
struct FRegulationMusicClock
{
    double TimelineOffset=0, StartOffset=0, BedElapsed=0, Late=0;
    bool Playing=false;

    bool Crossing() const { return TimelineOffset<0; }

    bool Advance(double Before,double Live)
    {
        const bool Start=!Playing && Before+TimelineOffset>=0;
        if (Start)
        {
            Late=Crossing() ? Before+TimelineOffset : 0;
            StartOffset=Crossing() ? 0 : Before+TimelineOffset;
            Playing=true;
        }
        if (Playing) BedElapsed+=Live-Before;
        return Start;
    }

    // The real playback position: the offset the player was given plus the time played since.
    double Position() const { return StartOffset+BedElapsed; }

    // Spread sustained mixer lag over the remaining lead-in. Ignore normal
    // callback granularity and never chase a stalled or missing audio device.
    float Rate(double MixerPosition,double Remaining) const
    {
        const double Lag=Position()-MixerPosition;
        if (TimelineOffset>=0 || BedElapsed<1 || Remaining<2 || Lag<.075 || Lag>1)
            return 1.f;
        return float(1.+std::min(.008,(Lag-.05)/std::max(5.,Remaining-5.)));
    }
};

// r13 match music (19 Dec): hook openers until the build-up track starts from its first sample.
struct FMatchMusicPlan
{
    // Regulation seconds the build-up plays before the buzzer: its whole lead-in when the match is
    // long enough, otherwise the match length (the build-up then enters partway, as before).
    static double LeadIn(double Regulation,double Marker) { return std::min(Regulation,Marker); }

    // Whether to start a hook now. The first starts at tip-off; the next one crossfades in ahead of
    // the current hook's end while the build-up is still at least four crossfades away. Otherwise the
    // looping hook carries on until the build-up crossfades in.
    static bool StartHook(bool HaveHook,double Now,double HookStart,double HookLength,double UntilBuildUp,double Crossfade)
    {
        if (UntilBuildUp<=Crossfade) return false;
        if (!HaveHook) return true;
        return Now>=HookStart+HookLength-Crossfade && UntilBuildUp>=4*Crossfade;
    }

    // Fade-in of a hook. Every later hook crossfades. The first one crossfades out the menu track
    // still sounding when the match starts (studio head, 19 Dec: menu fades into the game music),
    // and starts at full volume when there is none.
    static float HookFade(bool First,bool FromMenu,float Crossfade)
    {
        return First && !FromMenu ? 0.f : Crossfade;
    }
};

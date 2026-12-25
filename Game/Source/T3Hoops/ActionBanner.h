#pragma once
#include "CoreMinimal.h"

enum class EActionBanner : uint8 { Poster, Slam, Three, Rejected, Ankles, Buzzer, LaidOut, Tipped, Stolen, Ultimate, None };

// Presentation time is independent of the match clock, possession and shot state.
struct FComicPulse
{
    static constexpr float Enter=.10f, Life=2.f, SolidUntil=Life-.15f, Debounce=.20f;
    static float Opacity(float Elapsed)
    {
        return Elapsed<0 ? 0.f : 1.f-FMath::SmoothStep(SolidUntil,Life,Elapsed);
    }
    static float Pop(float Elapsed)
    {
        const float T=FMath::Clamp(Elapsed/Enter,0.f,1.f)-1;
        return 1+.52f*T*T*(2.8f*T+1.8f);
    }
};

// Snapshot the participants before a loose ball or inbound changes ownership.
struct FActionBanner
{
    EActionBanner Kind = EActionBanner::None;
    int Hero = -1, Other = -1;
    float Started = 0;

    bool QuickStop() const { return Kind==EActionBanner::Tipped || Kind==EActionBanner::Stolen; }

    bool Defensive() const { return QuickStop() || Kind==EActionBanner::Rejected; }

    static FString UltimateTexture(FName Athlete)
    {
        const FString Asset=TEXT("Ult_")+Athlete.ToString().ToLower();
        return FString::Printf(TEXT("/Game/Hoops/Banners/%s.%s"),*Asset,*Asset);
    }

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

// Presentation only. Match snapshots remain untouched when a score waits for
// an ankle breaker, even if the inbound changes possession on the scoring tick.
struct FActionBannerQueue
{
    // At most three calls: ankle breaker, Ultimate payoff, shot at the horn.
    FActionBanner Active, Pending, Tail;
    static constexpr float Enter=.18f, Exit=.15f, BuzzerHold=1.8f;
    float StopAt=-100;
    // Lock the dock once, even through camera cuts.
    float StopDock=0;
    float Dock(float BallX,bool Low)
    {
        if (!StopDock) StopDock=Low ? (BallX<.5f ? .74f : .26f) : .5f;
        return StopDock;
    }
    float StopAlpha(float HudNow) const { return Active.Defensive() ? FComicPulse::Opacity(HudNow-StopAt) : 0; }
    int HornShooter=INDEX_NONE;

    bool HasBuzzer() const
    {
        return Active.Kind==EActionBanner::Buzzer || Pending.Kind==EActionBanner::Buzzer ||
               Tail.Kind==EActionBanner::Buzzer;
    }
    int AnklePossession=INDEX_NONE;

    // Consume the payoff once, after Step. A partner may finish the shot, and
    // the same tick can also publish a normal dunk, block or three.
    int ResolvedAthlete=INDEX_NONE;
    void EndStep(const FActionBanner& Before,const FActionBanner& After,int Possession,float Now,float HudNow=-1)
    {
        if (ResolvedAthlete!=INDEX_NONE)
        {
            Receive({EActionBanner::Ultimate,ResolvedAthlete,-1,Now},Possession);
        }
        if (HornShooter!=INDEX_NONE)
        {
            const FActionBanner Horn{EActionBanner::Buzzer,HornShooter,-1,Now};
            if (ResolvedAthlete==INDEX_NONE) Receive(Horn,Possession);
            else if (Pending.Kind==EActionBanner::Ultimate) Tail=Horn;
            else Pending=Horn;
        }
        else if (ResolvedAthlete==INDEX_NONE && (After.Kind!=Before.Kind || After.Started!=Before.Started ||
                 After.Hero!=Before.Hero || After.Other!=Before.Other))
        {
            if (HudNow>=0 && After.Defensive())
            {
                // A second event from the same contact must not replay the entrance.
                if (Active.Kind!=After.Kind || Active.Hero!=After.Hero || Active.Other!=After.Other ||
                    HudNow-StopAt>=FComicPulse::Debounce)
                {
                    Receive(After,Possession);
                    StopAt=HudNow;
                    StopDock=0;
                }
            }
            else if (After.Kind!=EActionBanner::None || HudNow<0 || !Active.Defensive())
                Receive(After,Possession);
        }
        ResolvedAthlete=HornShooter=INDEX_NONE;
    }

    void Ankle(int Handler,int Defender,int Possession,float Now)
    {
        Active={EActionBanner::Ankles,Handler,Defender,Now};
        AnklePossession=Possession;
        Pending=Tail={};
    }

    void Receive(const FActionBanner& Call,int Possession)
    {
        const bool Score=Call.Kind==EActionBanner::Poster || Call.Kind==EActionBanner::Slam ||
                         Call.Kind==EActionBanner::Three || Call.Kind==EActionBanner::Ultimate ||
                         Call.Kind==EActionBanner::Buzzer;
        if (Active.Kind==EActionBanner::Ankles && AnklePossession==Possession && Score)
        {
            if (Pending.Kind!=EActionBanner::Poster || Call.Kind!=EActionBanner::Slam)
                Pending=Call;
            return;
        }
        Active=Call;
        Pending=Tail={};
    }

    void Advance(float Now,float Lifetime,float HudNow=-1)
    {
        if (Active.Defensive())
        {
            if (HudNow>=0 ? HudNow-StopAt>=FComicPulse::Life : Now>=Active.Started+Lifetime) Active={};
            return;
        }
        if (Active.Kind==EActionBanner::Buzzer) Lifetime=Enter+BuzzerHold+Exit;
        if ((Active.Kind==EActionBanner::Ankles || HasBuzzer()) && Now>=Active.Started+Lifetime)
        {
            Active=Pending;
            Active.Started=Now;
            Pending=Tail;
            Tail={};
            AnklePossession=INDEX_NONE;
        }
    }
};

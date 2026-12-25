#pragma once
#include "CourtControls.h"
#include "PadProbe.h"
#include "PlayerRing.h"

namespace CourtPaint { struct FCompactPaint; }

struct FInputDisplay
{
    bool Visible=true;
    float Hold=1.f,DeniedSeconds=.32f;
    void Load();
    void Toggle();
    // VirtualPad replaces the entire play between non-live cases. Keep device settings.
    void ResetForStage()
    {
        Pending={};
        Previous={};
        Key.Reset();
        Result.Reset();
        At=DeniedAt=-100;
        Kind=EFeedback::Success;
        for (float& T:PowerAt) T=-100;
        for (float& T:UltimateAt) T=-100;
    }

    enum class EFeedback : uint8 { Success, Denied, Ignored };
    FString Key,Result;
    EFeedback Kind=EFeedback::Success;
    float At=-100,DeniedAt=-100;
    int Device=INDEX_NONE,Actor=INDEX_NONE;
    FCourtGlyphs Glyphs{ECourtFamily::Keyboard};
    FPadRaw Raw;
    float PowerAt[2]={-100,-100};
    float UltimateAt[FMatch::MaxPlayers];
    FInputDisplay() { for (float& T:UltimateAt) T=-100; }
    float Blink(float Since) const;
    void Sample(const FPadRaw& State,FCourtGlyphs Family,int Source,int Player,float Now,bool Switched=false);
    void Deny(const FMatch& M,int I,EInputDeny Why,float Now);
    void BeforeStep(const FMatch& M,int I,const FCommands& C,float Now);
    void AfterStep(const FMatch& M,int Selected,float Now);
    void Draw(class UCanvas* Canvas,const FPlayerRingTheme& Theme,float Now,V2 Offset) const;
    bool Showing(float Now) const { return !Result.IsEmpty() && Now-At<Hold; }
private:
    struct FPending
    {
        int Player=INDEX_NONE;
        EPadButton Button=EPadButton::Count;
        FString Prompt;
        float Until=0;
        bool Gathered=false;
    } Pending;
    struct FRead
    {
        int Owner=-1,Player=-1;
        EPlay Phase=EPlay::Final;
        float Notice=0,Air=0,Reach=0;
        bool HadAlley=false;
        int SigSerial=0;
        int Grants=0,FumbleSerial=0,UltimateUses=0;
        V2 Move{};
        float Lay=0,CallWait=0;
        bool CallScreen=false;
    } Previous;
    void DrawPad(CourtPaint::FCompactPaint& P,const FPlayerRingTheme& T,V2 O) const;
    FString Prompt(EPadButton Button,bool Turbo) const;
    void Report(FString Input,FString Action,float Now,EFeedback Feedback=EFeedback::Success);
    void Ignore(FString Why,float Now);
};

// Virtual controller harness. -PadScript=<file> (alias -PadSweep=<file>)
//
// A registered IInputDevice sends gamepad events through the application's
// message handler, the same route the XInput plugin uses, and keyboard cases
// send key events through the same handler. Gameplay is never called to act:
// the harness only stages each case (possession, positions, POWER, Ultimate
// charge) and then observes what the game did with the input.
//
// Script (one case per block, times in seconds from the case start):
//   case <name> offense|defense [dist=6] [angle=0] [open|contested] [power=N] [ult=0|1] [fuel=N] [legal=skill|ult] [kbd] [end=3]
//   (fuel= sets the controlled athlete's turbo, e.g. below a Signature Move's cost; gap=M puts a contested
//    on-ball defender M metres toward the rim; athlete=<id> must be on the human team, else it notes noathlete;
//    hold=S keeps the CPU opponent at the play still for S seconds: the handler on defense, the on-ball
//    defender on offense)
//   (legal= searches the human roster and spots for a legal setup; LS legal holds the stick it found;
//    a button event ending in "legal" waits for the special to be legal before pressing, react=S after the first legal
//    frame; a named stick target takes an optional magnitude, e.g. LS legal 0.28; a button event ending in
//    "set" waits until a CPU defender has the handler contained, noting setpress, or setforced at End-0.4)
//   case <name> live [end=180]  unstaged: no setup at all, follows the selected athlete; if the
//                               first case is live it starts as soon as the court is up (inbound included)
//   note <expected, from CONTROLS.md>
//   0.10 X tap 0.08            buttons: A B X Y LB RB LT RT LS RS Up Down Left Right Start Back
//   0.10 RT down / 1.2 RT up   down|up|tap [seconds]
//   0.20 LS rim                sticks: rim away left right mate handler mark zero | <x> <y> | spin cw|ccw
//                              (mark: toward the nearest opponent; mark_left/right: square to her)
//   expect pumpfake|pose:PumpFake    any one alternative; a trailing * matches a prefix
//   forbid shot:*
// Results: Saved/PadSweep/<script>.tsv (or -PadSweepOut=<file>). -PadSweepExit quits when done.
// -PadTrace=<file> writes one line per frame: real time, frame, case clock, phase, possession,
// selection, positions, the pad state sent, the HUD's resolved FCommands and new observations.
// Case clocks run on real time, so a Start pause inside a case keeps the script moving.
// -PadFeed=<file>: each frame the last line "LX LY RX RY LT RT HeldHex" (HeldHex bit n = EPadButton n:
// A B X Y LB RB LT RT LS RS Up Down Left Right Start Back) replaces the pad state, for a reactive
// external driver. With -PadFeed and no -PadScript the harness runs one unstaged live case.
#include "PadProbe.h"
#include "AIHelpTrace.h"
#include "CourtControls.h"
#include "CourtTiming.h"
#include "Hoops.h"
#include "InputDisplay.h"
#include "CardState.h"
#include "IInputDevice.h"
#include "IInputDeviceModule.h"
#include "Features/IModularFeatures.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Containers/Ticker.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

// A staged input must survive a court tick. The core ticker counts stalls
// that the live court discards, and can run without a HUD tick at all.
static double PadCaseDelta(int TeamSize,bool Live,float WallDt,float PreviousAge,float CourtAge)
{
    return TeamSize==3 && !Live ? FCourtTiming::LiveDelta(CourtAge-PreviousAge) : WallDt;
}

static void ResetPadRail(FMatch& M)
{
    for (int I:M.Players())
    {
        auto& P=M.A[I];
        P.Hot=false;
        P.Chain=0;
        P.Sparks=0;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioPadClock,"T3.Trio.Controls.PadClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioPadClock::RunTest(const FString&)
{
    TestTrue(TEXT("No court sample cannot consume a scripted press"),
        PadCaseDelta(3,false,.9f,1.f,1.f)==0);
    double At=0;
    float Age=0;
    int TapSamples=0, StickSamples=0;
    for (int Frame=0;Frame<36;++Frame)
    {
        const float WallDt=Frame==4 ? 1.f : 1.f/30;
        const float Before=Age;
        Age+=FCourtTiming::LiveDelta(WallDt);
        At+=PadCaseDelta(3,false,WallDt,Before,Age);
        if (At>=.15 && At<.23) ++TapSamples;
        if (At>=.10 && At<.90) ++StickSamples;
    }
    TestTrue(TEXT("LT+B tap survives a hitch between press and release"),TapSamples>=2);
    TestTrue(TEXT("Defensive stick retains the scheduled hold"),StickSamples>=23);
    TestTrue(TEXT("Live feeds retain wall time"),PadCaseDelta(3,true,1.f,0,.03f)==1.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadRailIsolation,"T3.Policy.Transition.PadRailIsolation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPadRailIsolation::RunTest(const FString&)
{
    FMatch M;
    M.Start(0,73,nullptr,180,false,FString(),3);
    for (int I:M.Players())
    {
        M.A[I].Hot=I%2==0;
        M.A[I].Chain=M.T.RailCount-1;
        M.A[I].Sparks=M.T.Sparks;
    }
    ResetPadRail(M);
    for (int I:M.Players())
        TestTrue(TEXT("No previous heat, streak or sparks"),!M.A[I].Hot && !M.A[I].Chain && !M.A[I].Sparks);
    return true;
}
#endif

namespace
{
FString FeedPath()
{
    FString Path;
    FParse::Value(FCommandLine::Get(),TEXT("PadFeed="),Path);
    return Path;
}

FString ScriptPath()
{
    FString Path;
    if (!FParse::Value(FCommandLine::Get(),TEXT("PadScript="),Path))
        FParse::Value(FCommandLine::Get(),TEXT("PadSweep="),Path);
    return Path;
}

struct FPadState
{
    uint32 Held=0;
    float LX=0, LY=0, RX=0, RY=0, LT=0, RT=0;
};

// One virtual XInput-style pad. The sweep writes Want, the platform's input
// pump calls SendControllerEvents and the device emits only the changes.
class FVirtualPad : public IInputDevice
{
public:
    explicit FVirtualPad(const TSharedRef<FGenericApplicationMessageHandler>& InHandler) : Handler(InHandler)
    {
        auto& Mapper=IPlatformInputDeviceMapper::Get();
        User=Mapper.GetPrimaryPlatformUser();
        Device=Mapper.AllocateNewInputDeviceId();
        Mapper.Internal_MapInputDeviceToUser(Device,User,EInputDeviceConnectionState::Connected);
        Live=this;
    }
    virtual ~FVirtualPad() override { if (Live==this) Live=nullptr; }
    static FVirtualPad* Live;
    FPadState Want;
    TArray<TPair<FKey,bool>> Keys; // keyboard events, sent in order

    virtual void Tick(float) override {}
    virtual void SendControllerEvents() override
    {
        static const FName Names[]={FGamepadKeyNames::FaceButtonBottom,FGamepadKeyNames::FaceButtonRight,
            FGamepadKeyNames::FaceButtonLeft,FGamepadKeyNames::FaceButtonTop,FGamepadKeyNames::LeftShoulder,
            FGamepadKeyNames::RightShoulder,FGamepadKeyNames::LeftTriggerThreshold,FGamepadKeyNames::RightTriggerThreshold,
            FGamepadKeyNames::LeftThumb,FGamepadKeyNames::RightThumb,FGamepadKeyNames::DPadUp,FGamepadKeyNames::DPadDown,
            FGamepadKeyNames::DPadLeft,FGamepadKeyNames::DPadRight,FGamepadKeyNames::SpecialRight,FGamepadKeyNames::SpecialLeft};
        static_assert(UE_ARRAY_COUNT(Names)==int(EPadButton::Count));
        // Triggers drive both the analog axis and the threshold button, like XInput.
        uint32 Held=Want.Held;
        Held=(Held&~(FPadRaw::Bit(EPadButton::LT)|FPadRaw::Bit(EPadButton::RT))) |
            (Want.LT>.12f ? FPadRaw::Bit(EPadButton::LT) : 0) | (Want.RT>.12f ? FPadRaw::Bit(EPadButton::RT) : 0);
        auto Axis=[&](const FName& Name,float Value,float& Sent)
        {
            if (Value==Sent && Value==0) return;
            Handler->OnControllerAnalog(Name,User,Device,Value);
            Sent=Value;
        };
        Axis(FGamepadKeyNames::LeftAnalogX,Want.LX,Sent.LX);
        Axis(FGamepadKeyNames::LeftAnalogY,Want.LY,Sent.LY);
        Axis(FGamepadKeyNames::RightAnalogX,Want.RX,Sent.RX);
        Axis(FGamepadKeyNames::RightAnalogY,Want.RY,Sent.RY);
        Axis(FGamepadKeyNames::LeftTriggerAnalog,Want.LT,Sent.LT);
        Axis(FGamepadKeyNames::RightTriggerAnalog,Want.RT,Sent.RT);
        for (int B=0;B<int(EPadButton::Count);++B)
        {
            const uint32 Bit=1u<<B;
            if ((Held&Bit) && !(Sent.Held&Bit)) Handler->OnControllerButtonPressed(Names[B],User,Device,false);
            if (!(Held&Bit) && (Sent.Held&Bit)) Handler->OnControllerButtonReleased(Names[B],User,Device,false);
        }
        Sent.Held=Held;
        for (const auto& Key:Keys)
        {
            const uint32* KeyCode=nullptr; const uint32* CharCode=nullptr;
            FInputKeyManager::Get().GetCodesFromKey(Key.Key,KeyCode,CharCode);
            const int32 Code=KeyCode ? int32(*KeyCode) : 0;
            const uint32 Char=CharCode ? *CharCode : 0;
            if (Key.Value) Handler->OnKeyDown(Code,Char,false); else Handler->OnKeyUp(Code,Char,false);
        }
        Keys.Reset();
    }
    virtual void SetMessageHandler(const TSharedRef<FGenericApplicationMessageHandler>& InHandler) override { Handler=InHandler; }
    virtual bool Exec(UWorld*,const TCHAR*,FOutputDevice&) override { return false; }
    virtual void SetChannelValue(int32,FForceFeedbackChannelType,float) override {}
    virtual void SetChannelValues(int32,const FForceFeedbackValues&) override {}
    virtual bool IsGamepadAttached() const override { return true; }
private:
    TSharedRef<FGenericApplicationMessageHandler> Handler;
    FPlatformUserId User;
    FInputDeviceId Device;
    FPadState Sent;
};
FVirtualPad* FVirtualPad::Live=nullptr;

class FVirtualPadModule : public IInputDeviceModule
{
public:
    virtual TSharedPtr<IInputDevice> CreateInputDevice(const TSharedRef<FGenericApplicationMessageHandler>& Handler) override
    {
        return MakeShared<FVirtualPad>(Handler);
    }
};
}

struct FPadSweep
{
    struct FEvent
    {
        float T=0;
        EPadButton Button=EPadButton::Count;
        bool Down=false, Stick=false, Right=false;
        FString Aim;   // stick target or "x y"
        float Value=1; // trigger depth
        bool WhenLegal=false; // hold the press until the special is legal (a player waiting for the prompt)
        float React=0;        // with WhenLegal: press this long after the first legal frame (human reaction)
        bool WhenSet=false;   // hold the press until a CPU defender has the handler contained (set, in stance)
    };
    struct FCase
    {
        FString Name, Line, Note;
        FName Blocker=NAME_None, Athlete=NAME_None;
        bool Lay=false, Trail=false, Plain=false;
        bool Offense=true, Contested=false, Keyboard=false, Live=false;
        float Dist=6, Angle=0, End=3, GapM=0, RiseS=0;
        int Power=-1, Ult=-1;
        float Fuel=-1; // turbo for the controlled athlete; -1 keeps the full tank
        float Hold=0;  // defense: the CPU handler stands still this long, so the press meets no CPU move
        FString Legal; // "skill" or "ult": stage a setup where that special is legal
        TArray<FEvent> Events;
        TArray<FString> Expect, Forbid;
    };
    TArray<FCase> Cases;
    FString Source, Out;
    int Index=-1, Ctl=INDEX_NONE, Fired=0;
    double Clock=0, Waited=0;
    float PreviousCourtAge=0;
    bool Staged=false, Finished=false;
    TSet<FString> Seen;
    TArray<FString> Rows;
    FString LastMessage, LastReason;
    FName LastPose;
    V2 Start{};
    int Grants=0, Ultimates=0, PassFrom=INDEX_NONE, Lost0=0;
    bool HalfWon=false, Doubled=false;
    V2 LegalMove{};
    bool LegalSetup=false, Settling=false;
    double Settle=0, Shift=0, FirstLegal=-1;
    FString SideNote, SavedReplacement;
    int StageTeam=INDEX_NONE;
    // At an Ultimate press: 1 = the HUD showed the Ultimate ready, 0 = shown charged but not legal, -1 = no comparison.
    int KeyboardTeamSize=3;
    int ReadyPress=-1;
    FDelegateHandle DenyHandle, UltHandle, LockHandle;

    static FPadSweep& Get() { static FPadSweep S; return S; }

    FString Feed;
    // The newest line of the feed file is the whole pad state. A partial write keeps the last state.
    void ReadFeed()
    {
        FVirtualPad* Pad=FVirtualPad::Live;
        FString Text;
        if (Feed.IsEmpty() || !Pad || !FFileHelper::LoadFileToString(Text,*Feed)) return;
        TArray<FString> Lines;
        Text.ParseIntoArrayLines(Lines);
        if (!Lines.Num()) return;
        TArray<FString> W;
        Lines.Last().ParseIntoArrayWS(W);
        if (W.Num()<7) return;
        auto F=[&](int I){ return FMath::Clamp(FCString::Atof(*W[I]),-1.f,1.f); };
        Pad->Want.LX=F(0); Pad->Want.LY=F(1); Pad->Want.RX=F(2); Pad->Want.RY=F(3);
        Pad->Want.LT=FMath::Max(0.f,F(4)); Pad->Want.RT=FMath::Max(0.f,F(5));
        Pad->Want.Held=FParse::HexNumber(*W[6]) & ((1u<<uint32(EPadButton::Count))-1);
    }

    bool LoadFeedOnly()
    {
        Source=Feed;
        FCase& C=Cases.AddDefaulted_GetRef();
        C.Name=TEXT("feed");
        C.Line=TEXT("feed live");
        C.Live=true;
        C.End=1.e9f;
        FParse::Value(FCommandLine::Get(),TEXT("PadTrace="),TracePath);
        if (!FParse::Value(FCommandLine::Get(),TEXT("PadSweepOut="),Out))
            Out=FPaths::ProjectSavedDir()/TEXT("PadSweep/feed.tsv");
        Rows.Add(TEXT("case\tsetup\tinput\tresult\texpected\tobserved"));
        return true;
    }

    bool Load(const FString& Path)
    {
        TArray<FString> Lines;
        if (!FFileHelper::LoadFileToStringArray(Lines,*Path)) return false;
        Source=Path;
        FParse::Value(FCommandLine::Get(),TEXT("PadTrace="),TracePath);
        for (FString Line:Lines)
        {
            Line.TrimStartAndEndInline();
            if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
            TArray<FString> W;
            Line.ParseIntoArrayWS(W);
            if (W[0]==TEXT("case"))
            {
                FCase& C=Cases.AddDefaulted_GetRef();
                C.Name=W.IsValidIndex(1) ? W[1] : TEXT("case");
                C.Line=Line.RightChop(5);
                for (int I=2;I<W.Num();++I)
                {
                    FString K,V;
                    if (!W[I].Split(TEXT("="),&K,&V)) K=W[I];
                    if (K==TEXT("defense")) C.Offense=false;
                    else if (K==TEXT("live")) C.Live=true;
                    else if (K==TEXT("contested")) C.Contested=true;
                    else if (K==TEXT("kbd")) C.Keyboard=true;
                    else if (K==TEXT("dist")) C.Dist=FCString::Atof(*V);
                    else if (K==TEXT("angle")) C.Angle=FCString::Atof(*V);
                    else if (K==TEXT("end")) C.End=FCString::Atof(*V);
                    else if (K==TEXT("power")) C.Power=FCString::Atoi(*V);
                    else if (K==TEXT("ult")) C.Ult=FCString::Atoi(*V);
                    else if (K==TEXT("fuel")) C.Fuel=FCString::Atof(*V);
                    else if (K==TEXT("hold")) C.Hold=FCString::Atof(*V);
                    else if (K==TEXT("legal")) C.Legal=V;
                    else if (K==TEXT("athlete")) C.Athlete=FName(*V);
                    else if (K==TEXT("blocker")) C.Blocker=FName(*V);
                    else if (K==TEXT("gap")) C.GapM=FCString::Atof(*V);
                    else if (K==TEXT("rise")) C.RiseS=FCString::Atof(*V);
                    else if (K==TEXT("lay")) C.Lay=true;
                    else if (K==TEXT("trail")) C.Trail=true;
                    else if (K==TEXT("plain")) C.Plain=true;
                }
                continue;
            }
            if (!Cases.Num()) continue;
            FCase& C=Cases.Last();
            if (W[0]==TEXT("note")) { C.Note=Line.RightChop(5); continue; }
            if (W[0]==TEXT("expect")) { C.Expect.Add(W.IsValidIndex(1) ? W[1] : FString()); continue; }
            if (W[0]==TEXT("forbid")) { C.Forbid.Add(W.IsValidIndex(1) ? W[1] : FString()); continue; }
            if (W.Num()<3) continue;
            FEvent E;
            E.T=FCString::Atof(*W[0]);
            if (W[1]==TEXT("LS") || W[1]==TEXT("RS"))
            {
                if (W[2]==TEXT("down") || W[2]==TEXT("up") || W[2]==TEXT("tap")) { /* thumb click */ }
                else
                {
                    E.Stick=true;
                    E.Right=W[1]==TEXT("RS");
                    // "set": keep the previous stick until the handler is contained (e.g. creep in, then stop).
                    if (W.Num()>3 && W.Last()==TEXT("set")) { E.WhenSet=true; W.Pop(); }
                    E.Aim=W[2]+(W.IsValidIndex(3) ? TEXT(" ")+W[3] : FString());
                    if (W[2]==TEXT("spin"))
                    {
                        // A half circle inside 0.2 s, starting toward the rim.
                        const bool Cw=!W.IsValidIndex(3) || W[3]==TEXT("cw");
                        for (int S=0;S<=6;++S)
                        {
                            FEvent Q=E;
                            Q.T=E.T+S*.03f;
                            Q.Aim=FString::Printf(TEXT("arc %f"),(Cw ? -1 : 1)*PI*S/6);
                            C.Events.Add(Q);
                        }
                        FEvent Z=E; Z.T=E.T+.24f; Z.Aim=TEXT("zero");
                        C.Events.Add(Z);
                        continue;
                    }
                    C.Events.Add(E);
                    continue;
                }
            }
            if (!PadProbe::Parse(W[1],E.Button)) continue;
            for (int K=W.Num()-1;K>=3;--K)
            {
                FString Key,Val;
                if (W[K]==TEXT("legal")) { E.WhenLegal=true; W.RemoveAt(K); }
                else if (W[K]==TEXT("set")) { E.WhenSet=true; W.RemoveAt(K); }
                else if (W[K].Split(TEXT("="),&Key,&Val) && Key==TEXT("react")) { E.React=FCString::Atof(*Val); W.RemoveAt(K); }
            }
            if (W[2]==TEXT("tap"))
            {
                const float Hold=W.IsValidIndex(3) ? FCString::Atof(*W[3]) : .08f;
                E.Down=true; C.Events.Add(E);
                E.Down=false; E.T+=Hold; C.Events.Add(E);
            }
            else { E.Down=W[2]==TEXT("down"); C.Events.Add(E); }
        }
        for (auto& C:Cases) C.Events.StableSort([](const FEvent& A,const FEvent& B){ return A.T<B.T; });
        if (!FParse::Value(FCommandLine::Get(),TEXT("PadSweepOut="),Out))
            Out=FPaths::ProjectSavedDir()/TEXT("PadSweep")/FPaths::GetBaseFilename(Path)+TEXT(".tsv");
        Rows.Add(TEXT("case\tsetup\tinput\tresult\texpected\tobserved"));
        return Cases.Num()>0;
    }

    static ACourtHUD* Hud(APlayerController*& PC)
    {
        if (!GEngine) return nullptr;
        for (const FWorldContext& Context:GEngine->GetWorldContexts())
        {
            UWorld* World=Context.World();
            if (!World || !World->IsGameWorld()) continue;
            PC=World->GetFirstPlayerController();
            if (PC)
                if (ACourtHUD* H=Cast<ACourtHUD>(PC->GetHUD())) return H;
        }
        return nullptr;
    }

    // -PadTrace=<path> -HelpTrace adds a matching <path>.help.tsv file.
    TArray<FString> HelpRows;
    TArray<FString> BlockRows;
    TArray<FString> Fresh, Trace;
    FString TracePath;
    double Real=0, Flushed=0;
    void Note(const FString& Token) { bool Had=false; Seen.Add(Token,&Had); if (!Had) Fresh.Add(Token); }

    // Live cases stage nothing: just take the current selection as the observed athlete.
    void Begin(FMatch& M)
    {
        Ctl=M.Selected;
        LegalSetup=false;
        ReadyPress=-1;
        LegalMove=V2::ZeroVector;
        PassFrom=INDEX_NONE;
        if (!M.IsPlayer(Ctl)) return;
        Start=M.A[Ctl].P;
        LastMessage=M.Message;
        LastReason=M.Reason;
        LastPose=M.A[Ctl].Pose;
        Grants=M.SpecialGrants[Ctl];
    }

    void Log(ACourtHUD& Court,const FString& Case)
    {
        if (TracePath.IsEmpty()) return;
        const FMatch& M=Court.M;
        const FCommands& I=Court.Intent;
        FString Flags;
        auto Flag=[&](bool On,const TCHAR* Name){ if (On) { Flags+=Name; Flags+=TEXT(","); } };
        Flag(I.CallScreen,TEXT("Screen")); Flag(I.Shoot,TEXT("Shoot")); Flag(I.Release,TEXT("Release")); Flag(I.Pass,TEXT("Pass")); Flag(I.Lob,TEXT("Lob"));
        Flag(I.Jump,TEXT("Jump")); Flag(I.Post,TEXT("Post")); Flag(I.Pick,TEXT("Dribble")); Flag(I.Special,TEXT("Special"));
        Flag(I.SpecialUp,TEXT("SpecialUp")); Flag(I.Ultimate,TEXT("Ultimate")); Flag(I.Turbo,TEXT("Turbo"));
        Flag(I.Stance,TEXT("Stance")); Flag(I.Reach,TEXT("Reach")); Flag(I.Pause,TEXT("Pause")); Flag(I.Palm,TEXT("Palm"));
        if (Cases.IsValidIndex(Index) && !Cases[Index].Legal.IsEmpty() && Legal(Court.M,Cases[Index],LegalMove)) Flags+=TEXT("LEGAL,");
        FString Why;
        if (Cases.IsValidIndex(Index) && Cases[Index].Legal==TEXT("ult") && M.IsPlayer(Ctl) && M.IsPlayer(M.Owner) && M.TeamOf(Ctl)!=M.Team)
        {
            // The defensive Ultimate's inputs, so a case that never turns legal says which condition held it back.
            const auto& Q=M.A[Ctl];
            const auto& H=M.A[M.Owner];
            const V2 From=M.Phase==EPlay::Carry ? H.P : M.Origin;
            Why=FString::Printf(TEXT(" ult=free%d,afford%d,hold%.2f,commit%d,lay%d,rising%d,facing%d,gap%.2f,face%.2f/%.2f"),
                Q.Free(),M.CanAfford(Ctl,true),H.Hold,int(H.Committed),int(H.Lay>0),M.Rising(),M.Facing(Q,From),
                V2::Distance(From,Q.P),Q.Face.X,Q.Face.Y);
        }
        const FVirtualPad* Pad=FVirtualPad::Live;
        const V2 P=M.IsPlayer(M.Selected) ? M.A[M.Selected].P : V2::ZeroVector;
        if (!Feed.IsEmpty())
            Why+=FString::Printf(TEXT(" settled=%d half=%.3f,%.3f"),int(CameraSettled(Court)),M.T.Length*.5,M.T.Width*.5);
        Trace.Add(FString::Printf(TEXT("t=%.3f frame=%llu case=%s c=%.3f live=%.2f clock=%.2f phase=%d paused=%d team=%d owner=%d sel=%d pos=%.2f,%.2f ball=%.2f,%.2f pad=%04x ls=%.2f,%.2f rs=%.2f,%.2f lt=%.2f rt=%.2f move=%.2f,%.2f intent=%s new=%s"),
            Real,(unsigned long long)GFrameCounter,*Case,Clock,M.Live,M.Clock,int(M.Phase),M.Paused,M.Team,M.Owner,M.Selected,P.X,P.Y,M.Ball.X,M.Ball.Y,
            Pad ? Pad->Want.Held : 0,Pad ? Pad->Want.LX : 0,Pad ? Pad->Want.LY : 0,Pad ? Pad->Want.RX : 0,Pad ? Pad->Want.RY : 0,
            Pad ? Pad->Want.LT : 0,Pad ? Pad->Want.RT : 0,I.Move.X,I.Move.Y,*Flags,*FString::Join(Fresh,TEXT(","))) + Why);
        Fresh.Reset();
        // Keep the original pad log stable. Each defender has a distinct
        // reach deadline. The first loose sample records the actual exit.
        static const bool LogBlocks=FParse::Param(FCommandLine::Get(),TEXT("BlockTrace"));
        if (LogBlocks)
        {
            if (!Flushed && BlockRows.IsEmpty())
                BlockRows.Add(TEXT("case\tframe\tcase_s\tlive_s\ttrip\tactor\tgather_s\trelease_s\tBlockClose_s\tjump_s\tcalled\tboosted\tcontact\tdeflected\tball_x\tball_y\tball_z\texit_alignment"));
            const bool Contact=M.Swat.Active(M);
            const bool Shot=M.Phase==EPlay::Shot && !M.Ultimate;
            const auto& Hit=Contact ? M.Swat : M.PendingBlock;
            for (int J:M.Players())
            {
                if (Contact ? J!=Hit.Player : !Shot || M.TeamOf(J)==M.Team) continue;
                const bool Guided=Hit.ContactS>0;
                // Gain changes the logical owner on a pin. Trace the visible contact.
                const FVector Shown=Contact && Hit.Counter ? Hit.Point : FVector(M.Ball,M.Z);
                const FVector Exit=Shown-Hit.Point;
                const bool Deflected=Contact && !Hit.Counter && !Exit.IsNearlyZero();
                BlockRows.Add(FString::Printf(TEXT("%s\t%llu\t%.6f\t%.6f\t%d\t%d\t%.6f\t%.6f\t%.6f\t%.6f\t%d\t%d\t%d\t%d\t%.5f\t%.5f\t%.5f\t%.5f"),
                    *Case,(unsigned long long)GFrameCounter,Clock,M.Live,M.Id,J,
                    Shot || Guided ? M.BlockGatherAt : -1.f,Shot || Guided ? M.BlockReleaseAt : -1.f,
                    Shot || Guided ? M.BlockReleaseAt+M.BlockClose[J] : -1.f,M.A[J].Air,
                    int(J==Hit.Player),int(J==Hit.Player && Hit.Boosted),int(Contact && !M.Elapsed),int(Deflected),
                    Shown.X,Shown.Y,Shown.Z,Deflected ? Exit.GetSafeNormal()|Hit.Swing : 0.));
            }
        }
        static const bool TraceHelp = FParse::Param(FCommandLine::Get(), TEXT("HelpTrace"));
        if (TraceHelp)
            HoopsAI::TraceHelpFrame(HelpRows, M, Case, GFrameCounter, Clock, !Flushed && HelpRows.IsEmpty());
        if (Real-Flushed>.1) Flush();
    }
    void Flush()
    {
        if (TracePath.IsEmpty() || !Trace.Num()) return;
        FFileHelper::SaveStringArrayToFile(Trace,*TracePath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
            &IFileManager::Get(),Flushed>0 ? FILEWRITE_Append : FILEWRITE_None);
        if (!BlockRows.IsEmpty())
        {
            FFileHelper::SaveStringArrayToFile(BlockRows, *(TracePath + TEXT(".blocks.tsv")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(),
                Flushed>0 ? FILEWRITE_Append : FILEWRITE_None);
            BlockRows.Reset();
        }
        if (!HelpRows.IsEmpty())
        {
            FFileHelper::SaveStringArrayToFile(HelpRows, *(TracePath + TEXT(".help.tsv")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(),
                Flushed>0 ? FILEWRITE_Append : FILEWRITE_None);
            HelpRows.Reset();
        }
        Trace.Reset();
        Flushed=FMath::Max(Real,.001);
    }

    void Bind(FMatch& M)
    {
        if (DenyHandle.IsValid()) return;
        // Ready means usable now (design/HUD_COMPACT.md, 18 Dec): a press shown ready must not be refused as
        // not legal, and a press shown charged-but-not-legal must not fire.
        DenyHandle=M.UI_InputDenied.AddLambda([this](int32 I,int32 Why){
            if (I!=Ctl) return;
            Note(FString::Printf(TEXT("deny:%d"),Why));
            if (Why==int32(EInputDeny::UltimateNotLegal) && ReadyPress==1) Note(TEXT("readymismatch"));
            ReadyPress=-1;
        });
        M.OnScreenCall.AddLambda([this](int32 I){ if (I==Ctl) Note(TEXT("screen")); });
        UltHandle=M.OnUltimateActivated.AddLambda([this](int32 I){
            if (I!=Ctl) return;
            Note(TEXT("ultimate"));
            if (ReadyPress==0) Note(TEXT("readymismatch"));
            ReadyPress=-1;
        });
        LockHandle=M.OnLockdownStarted.AddLambda([this](int,int D){ if (D==Ctl) Note(TEXT("lockdown")); }); // (handler, defender)
    }

    static FString Finish(EFinish F)
    {
        switch (F)
        {
            case EFinish::Jumper: return TEXT("jumper");
            case EFinish::Fade: return TEXT("fade");
            case EFinish::Lay: return TEXT("layup");
            case EFinish::Auto: return TEXT("auto");
            case EFinish::Power: return TEXT("power");
            case EFinish::Putback: return TEXT("putback");
            case EFinish::StepBack: return TEXT("stepback");
        }
        return TEXT("?");
    }

    // Stage only: possession, spots, POWER and charge. No commands are written.
    // Places one setup. Who is the human athlete to control (INDEX_NONE: the team's first).
    void Place(FMatch& M,const FCase& C,int Who,float Dist,float Angle,bool Contested)
    {
        const int Human=M.Human<0 ? 0 : M.Human;
        const int Mine=Who>=0 ? Who : M.First(Human), Theirs=M.First(1-Human);
        M.Gain(C.Offense ? Mine : Theirs);
        M.Clock=M.T.Possession;
        M.Time=FMath::Max(M.Time,90.f);
        M.Paused=false;
        const V2 Hoop=M.Rim(M.Team);
        const V2 Outward(-FMath::Sign(Hoop.X),0);
        auto Dir=[&](float Deg){ const float R=FMath::DegreesToRadians(Deg); return V2(Outward.X*FMath::Cos(R),FMath::Sin(R)); };
        const int Handler=M.Owner, Off=M.Team;
        // The on-ball defender for defense cases is the controlled athlete.
        Ctl=C.Offense ? Handler : Mine;
        const V2 Ball=Hoop+Dir(Angle)*Dist;
        const V2 ToRim=(Hoop-Ball).GetSafeNormal();
        int OnBall=INDEX_NONE;
        if (!C.Offense) OnBall=Ctl;
        else for (int I:M.Players()) if (M.TeamOf(I)!=Off) { OnBall=I; break; }
        int Mate=0, Guard=0;
        for (int I:M.Players())
        {
            auto& P=M.A[I];
            P.Cancel();
            P.Velocity={};
            P.Lock=P.Stun=P.Down=0;
            P.Fuel=M.T.MaxTurbo;
            // Fresh athlete: no move, gather, jump, reach, bite, chain, guard or stance state carries in
            // from the previous case (stage isolation, a28c047c).
            P.CrossAge=0; P.Extra=0; P.Arm=0; P.Swipe=0; P.Lay=0; P.Air=0; P.Step=0; P.Reach=0; P.Hold=0;
            P.Link={}; P.Bite={}; P.Broken=false; P.GuardState={}; P.Stance=0; P.Plant=0;
            P.Used=-1;
            M.Gestures[I]={};
            M.LateActions[I]={};
            // The handler starts every case in the right hand, as StageBlock does: a hand carried over from
            // the last case turned O_RS_double's first flick into a same-side hesitation.
            if (I==Handler) { P.P=Ball; P.Left=false; }
            else if (M.TeamOf(I)==Off) P.P=Hoop+Dir(Angle+(Mate++ ? -75.f : 75.f))*7.;
            else if (I==OnBall)
                P.P=Contested || !C.Offense ? Ball+ToRim*(C.Offense ? (C.GapM>0 ? C.GapM : 1.1) : 1.6) : Ball-ToRim*4.+V2(ToRim.Y,-ToRim.X)*2.;
            else { ++Guard; P.P=Ball-ToRim*(5.+Guard)+V2(ToRim.Y,-ToRim.X)*(Guard%2 ? 3. : -3.); }
            P.Prev=P.P;
            P.Face=M.TeamOf(I)==Off ? (Hoop-P.P).GetSafeNormal() : (Ball-P.P).GetSafeNormal();
        }
        // No AI intent (plan, read, bait, escape) survives from the previous case.
        for (FIntent& Plan:M.Plans) Plan={};
        M.Ball=Ball;
        if (M.IsPlayer(M.Selected) && M.Selected!=Ctl && M.TeamOf(M.Selected)==Human) M.Cpu[M.Selected]=true;
        M.Selected=Ctl;
        M.Cpu[Ctl]=false;
        if (M.EarnedSpecials() && C.Power>=0)
            M.Economy.Power[Human]=C.Power*M.ChargeRules().Signature.Cost;
        if (C.Ult>=0) M.A[Ctl].Meter=C.Ult ? M.ChargeCost(Ctl,true) : 0;
        if (C.Fuel>=0) M.A[Ctl].Fuel=C.Fuel;
        // hold=S: the CPU opponent at the play stands still for S seconds, so the press meets the staged
        // context and not a CPU move. Defense: the handler (on a28c047c its opening dribble bit the defender
        // from about 0.23 s, so X read busy). Offense: the on-ball defender (a cushion step took O_B_tight's
        // gap past 1.25 m in a paced run).
        if (C.Hold>0)
        {
            const int Still=C.Offense ? OnBall : Handler;
            if (M.IsPlayer(Still)) M.A[Still].Lock=C.Hold;
        }
        // From FirstTrioByS (5f3d63bb) gameplay refills, every frame, any 3v3 athlete who has never used her
        // Ultimate. An explicit empty meter stages "already used once" so it stays empty for the case.
        if (C.Ult==0) M.Economy.Uses[Ctl][1]=FMath::Max(M.Economy.Uses[Ctl][1],1);
        // The sweep tests this pad's inputs. With Auto Ultimates (ade47066) and that guarantee, every other
        // athlete would be charged and fire on her own (No Fly Zone stopping O_RTX_power_dunk on dc885ea5).
        // Stage them empty and spent, as StageBlock already does.
        for (int I:M.Players())
            if (I!=Ctl)
            {
                M.A[I].Meter=0;
                M.Economy.Uses[I][1]=FMath::Max(M.Economy.Uses[I][1],1);
            }
        if (!C.Legal.IsEmpty())
        {
            // A fresh catch with nothing pending: the state a player meets when the prompt lights.
            M.A[Handler].Caught=0;
            M.Grace=0;
        }
    }

    // Whether the controlled athlete may use the case's special right now with this stick.
    bool Legal(FMatch& M,const FCase& C,V2 Move) const
    {
        if (!M.IsPlayer(Ctl)) return false;
        if (C.Legal==TEXT("ult")) return M.CanUltimate(Ctl,Move);
        FCommands Probe;
        Probe.Move=Move;
        Probe.Special=true;
        return M.Signature(Ctl,Probe,1/60.f,true);
    }

    void Stage(FMatch& M,const FCase& C)
    {
        // Reset only independent setups, never an unstaged live game.
        ResetPadRail(M);
        // Stage isolation: every random stream restarts from the case name, so a case's rolls (fumbles,
        // bites, CPU choices) never depend on the cases run before it or on how many frames they took.
        // On a28c047c an earlier case's draws put a fumble on O_RS_double's first half in 1 of 5 runs.
        const int32 Seed=int32(FCrc::StrCrc32(*C.Name)&0x7fffffff);
        M.Rand.Initialize(Seed);
        M.DunkRolls.Initialize(Seed);
        M.HandleRolls.Initialize(Seed);
        M.BiteRolls.Initialize(Seed^0x42495445);
        M.ThreatRolls.Initialize(Seed^0x54485254);
        M.CatchRolls.Initialize(Seed^0x4F4F50);
        LegalSetup=false;
        ReadyPress=-1;
        LegalMove=V2::ZeroVector;
        SideNote.Reset();
        if (!C.Legal.IsEmpty())
        {
            // Legal-activation cases search the human roster and spots for a setup where the special is legal
            // (with one of a few stick directions); deny cases keep their fixed setup.
            const int Human=M.Human<0 ? 0 : M.Human;
            const float Dists[]={C.Dist,1.2f,2.5f,4,5.5f,7,8.5f};
            const float Angles[]={C.Angle,0,35,-35,70,-70};
            for (int K=0;K<M.TeamSize && !LegalSetup;++K)
                for (float D:Dists) { for (float Ang:Angles) { for (int Con=0;Con<2;++Con)
                {
                    Place(M,C,M.First(Human)+K,D,Ang,Con ? !C.Contested : C.Contested);
                    const V2 Me=M.A[Ctl].P, Attack=M.TeamOf(Ctl)==M.Team ? M.Rim(M.Team) : M.Rim(1-M.Team);
                    const V2 F=(Attack-Me).GetSafeNormal();
                    const V2 Moves[]={V2::ZeroVector,F,-F,V2(-F.Y,F.X),V2(F.Y,-F.X),
                        M.IsPlayer(M.Owner) && M.Owner!=Ctl ? (M.A[M.Owner].P-Me).GetSafeNormal() : V2::ZeroVector};
                    for (const V2& Mv:Moves) if (Legal(M,C,Mv)) { LegalSetup=true; LegalMove=Mv; break; }
                    if (LegalSetup) break;
                } if (LegalSetup) break; } if (LegalSetup) break; }
            if (!LegalSetup)
            {
                // Reactive specials (a defensive Ultimate answers a shot or a pass) are never legal in a
                // still setup. Control a teammate whose Ultimate belongs to this side, then wait live.
                int Side=INDEX_NONE;
                if (C.Legal==TEXT("ult"))
                    for (int K=0;K<M.TeamSize && Side<0;++K)
                        if ((M.Data[M.First(Human)+K].UltimatePoints!=0)==C.Offense) Side=M.First(Human)+K;
                Place(M,C,Side,C.Dist,C.Angle,C.Contested);
                if (C.Legal==TEXT("ult")) SideNote=Side>=0 ? TEXT("sideult") : TEXT("nosideult");
            }
        }
        else if (!C.Blocker.IsNone())
        {
            int Who=INDEX_NONE;
            for (int I:M.TeamPlayers(M.Human<0 ? 0 : M.Human))
                if (M.Data[I].Id==C.Blocker) Who=I;
            Place(M,C,Who,C.Dist,C.Angle,false);
            // Keep the possession intact through any initial camera turn.
            for (auto& P:M.ActiveAthletes()) P.Lock=6;
        }
        else
        {
            int Who=INDEX_NONE;
            if (!C.Athlete.IsNone())
                for (int I:M.TeamPlayers(M.Human<0 ? 0 : M.Human))
                    if (M.Data[I].Id==C.Athlete) Who=I;
            Place(M,C,Who,C.Dist,C.Angle,C.Contested);
        }
        Start=M.A[Ctl].P;
        LastMessage=M.Message;
        LastReason=M.Reason;
        // A pose carried in from the previous case (a pass follow-through) is not this case's input.
        LastPose=M.A[Ctl].Pose;
        PassFrom=INDEX_NONE;
        Grants=M.SpecialGrants[Ctl];
    }

    // Stage the final gather tick, never the result or a defender command.
    // HandleShot performs the release on the next normal simulation step.
    void StageBlock(FMatch& M,const FCase& C)
    {
        const int Off=M.Owner;
        auto& H=M.A[Off];
        auto& D=M.A[Ctl];
        const V2 Forward=(M.Rim(M.Team)-H.P).GetSafeNormal();
        for (int I:M.Players())
        {
            auto& P=M.A[I];
            P.Cancel();
            P.Air=P.BlockPeakS=P.Chasing=P.Swipe=P.Reach=P.Arm=P.Stun=P.Down=P.Step=P.PoseTime=0;
            P.NormalJump=P.RearClaw=P.Roof=false;
            P.Blocks={};
            P.Lock=I==Off || I==Ctl ? 0 : C.End;
            P.Velocity={};
            // Preserve an explicit empty meter through the gather reset.
            // A charged Auto defender can answer before the first pad edge.
            P.Meter=I==Ctl && C.Ult!=0 ? M.ChargeCost(Ctl,true) : 0;
            // Keep that empty meter past FirstTrioByS: the first-use guarantee skips an athlete who has used one.
            if (!P.Meter) M.Economy.Uses[I][1]=FMath::Max(M.Economy.Uses[I][1],1);
        }
        M.Swat={};
        M.PendingBlock={};
        M.StopLeft=M.HoldFrame=M.Freeze=0;
        M.ClearLegendary();
        D.P=C.Trail ? H.P-Forward*.69 : M.Rim(M.Team)-Forward*1.5+V2(0,.25);
        if (C.GapM>0) D.P=H.P+Forward*C.GapM;
        D.Prev=D.P;
        D.Face=(H.P-D.P).GetSafeNormal();
        D.Plant=M.T.PlantTime;
        H.Face=H.Lean=Forward;
        H.Left=false;
        H.Finish=C.Lay ? EFinish::Lay : EFinish::Jumper;
        H.Committed=true;
        H.TravelM=0;
        H.PressD=C.Dist;
        if (C.Lay) H.Lay=M.MoveTiming(NAME_None).LayTime;
        else if (C.RiseS>0)
        {
            // Set the remaining wind-up. The CPU still releases through HandleShot.
            auto& Plan=M.Plans[Off];
            Plan.Id=M.Id;
            Plan.Owner=Off;
            Plan.Phase=M.Phase;
            Plan.Selected=M.Selected;
            Plan.FollowFake=false;
            Plan.Hold=M.ShotTarget(Off);
            H.Hold=FMath::Max(M.T.ReadTime,Plan.Hold-C.RiseS);
        }
        else H.Hold=M.ShotLimit(Off);
        M.Ball=H.P;
        M.Z=M.T.Hand;
        Start=D.P;
        Note(TEXT("blocker:")+M.Data[Ctl].Id.ToString());
        Note(TEXT("shooter:")+M.Data[Off].Id.ToString());
        // Nadege's neutral Y automatically becomes Rear Claw from behind.
        // Disable just that replacement for the explicitly named plain pair.
        if (C.Plain && M.Data[Ctl].ReplacesMove=="Jump:RearClaw")
        {
            SavedReplacement=M.Data[Ctl].ReplacesMove;
            M.Data[Ctl].ReplacesMove.Reset();
            Note(TEXT("plainY"));
        }
    }

    // Which FMatch::ContainingDefender condition fails for the nearest defender (diagnostic for setforced).
    FString WhyNotSet(const FMatch& M,bool Coarse=false) const
    {
        if (M.Owner!=Ctl || M.Phase!=EPlay::Carry) return TEXT("noball");
        const int D=M.NearestOpponent(Ctl);
        if (!M.IsPlayer(D)) return TEXT("nodefender");
        const auto& P=M.A[Ctl];
        const auto& Q=M.A[D];
        const auto& R=M.DefenseRules;
        const V2 In=(M.Rim(M.Team)-P.P).GetSafeNormal(), Gap=Q.P-P.P;
        TArray<FString> Why;
        // Coarse (logged every waiting frame): the gap in 0.1 m steps, so the notes stay few.
        Why.Add(Coarse ? FString::Printf(TEXT("%s@%.1f"),*M.Data[D].Id.ToString(),Gap.Size()) :
            FString::Printf(TEXT("%s@%.2f"),*M.Data[D].Id.ToString(),Gap.Size()));
        if (Q.GuardState.RunTarget>=0) Why.Add(TEXT("run"));
        if (Q.Fuel<=0) Why.Add(TEXT("nofuel"));
        if (Q.Down) Why.Add(TEXT("down"));
        if (Q.Air) Why.Add(TEXT("air"));
        if (Q.Lock) Why.Add(TEXT("lock"));
        if (Q.Broken) Why.Add(TEXT("broken"));
        if (Q.Stun) Why.Add(TEXT("stun"));
        if (Q.Whiff) Why.Add(TEXT("whiff"));
        if (Q.Landing) Why.Add(TEXT("landing"));
        if (Q.Fallen) Why.Add(TEXT("fallen"));
        if (Q.Wind) Why.Add(TEXT("wind"));
        if (Q.Step) Why.Add(TEXT("step"));
        if (Q.Sealed) Why.Add(TEXT("sealed"));
        if (!Q.Bite.Clip.IsNone()) Why.Add(TEXT("bite"));
        if (!Q.Stance) Why.Add(TEXT("nostance"));
        if (!M.Facing(Q,P.P)) Why.Add(TEXT("notfacing"));
        if ((Gap|In)<=0) Why.Add(TEXT("behind"));
        if (FMath::Abs(Gap^In)>R.LaneM) Why.Add(Coarse ? FString::Printf(TEXT("lane%.1f"),FMath::Abs(Gap^In)) : FString::Printf(TEXT("lane%.2f"),FMath::Abs(Gap^In)));
        if (Gap.Size()>R.EnterM) Why.Add(FString::Printf(TEXT("gap>%.2f"),R.EnterM));
        if (P.Velocity.Size()>R.SetSpeedMps) Why.Add(Coarse ? FString::Printf(TEXT("fast%.1f"),P.Velocity.Size()) : FString::Printf(TEXT("fast%.2f"),P.Velocity.Size()));
        return FString::Join(Why,TEXT("+"));
    }

    static bool Hesitating(const FHooper& P) { return P.CrossAge>0 && P.MoveClip.ToString().StartsWith(TEXT("OB_Hesitation")); }

    static bool Frozen(const FMatch& M) { return M.LegendaryFrozen() || M.StopLeft>0 || M.HoldFrame>0; }

    bool CameraSettled(ACourtHUD& Court) const
    {
        const FCourtCamera& View=Court.CourtView;
        return !View.IsBehindPlay() || (View.Facing==Court.M.Team && View.Progress>=1);
    }

    void Observe(FMatch& M)
    {
        if (Index>=0 && Index<Cases.Num() && Cases[Index].Live && M.Selected!=Ctl)
        {
            Note(TEXT("swap"));
            Begin(M); // follow the selection in unstaged play
        }
        if (!M.IsPlayer(Ctl)) return;
        const auto& P=M.A[Ctl];
        if (M.Selected!=Ctl) Note(TEXT("swap"));
        if (V2::Distance(P.P,Start)>1) Note(TEXT("move"));
        if (P.Sprinting) Note(TEXT("sprint"));
        if (P.Hold>0) Note(TEXT("hold"));
        if (P.Air>0) Note(TEXT("jump"));
        if (P.Post.Active) Note(TEXT("post"));
        if (P.Reach>0) Note(TEXT("reach"));
        if (P.Stance>0) Note(TEXT("stance"));
        if (P.Palm>0) Note(TEXT("hand"));
        if (P.CrossAge>0) Note(TEXT("dribblemove"));
        if (P.CrossAge>0 && P.GuardState.Burst) Note(TEXT("blowby"));
        if (M.Paused) Note(TEXT("pause"));
        if (M.Alley.Valid()) Note(TEXT("alley"));
        // The thrower is the owner until release; Passer is only set on the catch.
        // A Pass_ pose counts only when it starts in this case: one inherited from the last case is not this input.
        if ((M.Phase==EPlay::Pass && (M.Passer==Ctl || PassFrom==Ctl)) || (P.Pose!=LastPose && P.Pose.ToString().StartsWith(TEXT("Pass_")))) Note(TEXT("pass"));
        PassFrom=M.Phase==EPlay::Pass ? PassFrom : M.Owner;
        if (M.Owner==Ctl && (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk || P.Lay>0))
            Note(TEXT("shot:")+(M.Phase==EPlay::Dunk ? FString(TEXT("dunk")) : Finish(P.Finish)));
        if (M.Phase==EPlay::Dunk && M.Owner==Ctl) Note(TEXT("dunk"));
        if (M.SpecialGrants[Ctl]!=Grants) Note(TEXT("special"));
        if (P.Pose!=LastPose && !P.Pose.IsNone()) Note(TEXT("pose:")+P.Pose.ToString());
        LastPose=P.Pose;
        if (M.Message!=LastMessage && !M.Message.IsEmpty() && M.Actor==Ctl)
        {
            Note(TEXT("event:")+M.Message);
            // The call must name the move that plays: a hesitation (same hand) is not a crossover.
            if (Hesitating(P) && (M.Message==TEXT("CROSSOVER") || M.Message==TEXT("WIDE CROSS"))) Note(TEXT("labelmismatch"));
        }
        if (P.CrossAge>0 && !P.MoveClip.IsNone()) Note(TEXT("clip:")+P.MoveClip.ToString());
        // Dribble outcome: the handler lost the ball, or won the read. A double crossover's second
        // half (StickCross 3) after a won first half must play as its finish (no new read roll).
        if (P.Turnovers>Lost0) Note(TEXT("lostball"));
        if (P.CrossAge>0 && P.Read.Resolved && P.Read.Won && !P.Read.Finish && !Doubled) { HalfWon=true; Note(TEXT("readwon")); }
        if (P.CrossAge>0 && P.StickCross==3 && !Doubled)
        {
            Doubled=true;
            if (HalfWon) Note(P.Read.Finish ? TEXT("finish") : TEXT("unfinished"));
        }
        LastMessage=M.Message;
        if (M.Reason!=LastReason && !M.Reason.IsEmpty()) Note(TEXT("reject:")+M.Reason);
        LastReason=M.Reason;
    }

    static bool Matches(const TSet<FString>& Tokens,const FString& Any)
    {
        TArray<FString> Alt;
        Any.ParseIntoArray(Alt,TEXT("|"));
        for (const FString& A:Alt)
        {
            if (A.EndsWith(TEXT("*")))
            {
                const FString Prefix=A.LeftChop(1);
                for (const FString& S:Tokens) if (S.StartsWith(Prefix)) return true;
            }
            else if (Tokens.Contains(A)) return true;
        }
        return false;
    }

    // World direction to stick, inverting FCameraBasis::World and Poll's Y flip.
    static void StickFor(const FCameraBasis& View,V2 World,float& X,float& Y)
    {
        const V2 Screen=World.GetSafeNormal().GetRotated(-(View.Yaw+90));
        X=Screen.X; Y=-Screen.Y;
    }

    void Apply(ACourtHUD& Court,const FCase& C,const FEvent& E)
    {
        FVirtualPad* Pad=FVirtualPad::Live;
        if (!Pad) return;
        FMatch& M=Court.M;
        KeyboardTeamSize=M.TeamSize;
        const auto& L=FCourtBindings::Get(KeyboardTeamSize);
        if (E.Stick)
        {
            const V2 Me=M.A[Ctl].P, Hoop=M.Rim(M.Team);
            const V2 Attack=M.TeamOf(Ctl)==M.Team ? Hoop : M.Rim(1-M.Team);
            V2 World{};
            TArray<FString> W; E.Aim.ParseIntoArrayWS(W);
            const FString& K=W[0];
            float X=0,Y=0;
            bool Raw=false;
            if (K==TEXT("rim")) World=Attack-Me;
            else if (K==TEXT("away")) World=Me-Attack;
            else if (K==TEXT("left") || K==TEXT("right"))
            { const V2 F=(Attack-Me).GetSafeNormal(); World=K==TEXT("left") ? V2(-F.Y,F.X) : V2(F.Y,-F.X); }
            else if (K==TEXT("mate"))
            {
                int Best=INDEX_NONE;
                for (int J:M.Teammates(Ctl)) if (Best<0 || V2::Distance(M.A[J].P,Me)<V2::Distance(M.A[Best].P,Me)) Best=J;
                if (Best>=0) World=M.A[Best].P-Me;
            }
            else if (K==TEXT("handler")) World=M.A[M.Owner].P-Me;
            else if (K==TEXT("mark")) World=M.A[M.NearestOpponent(Ctl)].P-Me;
            else if (K==TEXT("mark_left") || K==TEXT("mark_right"))
            {   // Square to the nearest opponent (re-aim to circle her): the B context reads dot 0.
                const V2 T=(M.A[M.NearestOpponent(Ctl)].P-Me).GetSafeNormal();
                World=K==TEXT("mark_left") ? V2(-T.Y,T.X) : V2(T.Y,-T.X);
            }
            else if (K==TEXT("legal")) World=LegalMove; // the stick the legal-setup search found (zero: centred)
            else if (K==TEXT("arc"))
                World=(Attack-Me).GetSafeNormal().GetRotated(FMath::RadiansToDegrees(W.IsValidIndex(1) ? FCString::Atof(*W[1]) : 0));
            else if (K!=TEXT("zero")) { Raw=true; X=FCString::Atof(*K); Y=W.IsValidIndex(1) ? FCString::Atof(*W[1]) : 0; }
            if (!Raw && !World.IsNearlyZero()) StickFor(Court.ActiveBasis(),World,X,Y);
            // "<target> <magnitude>": a partial deflection toward a named target (not arc, whose number is an angle).
            if (!Raw && K!=TEXT("arc") && W.IsValidIndex(1) && W[1].IsNumeric())
            { const float Mag=FMath::Clamp(FCString::Atof(*W[1]),0.f,1.f); X*=Mag; Y*=Mag; }
            if (C.Keyboard)
            {
                const auto& D=E.Right ? L.Dribble : L.Move;
                auto Set=[&](const FKey& Key,bool Down){ Pad->Keys.Add({Key,Down}); };
                Set(D.Right,X>.38f); Set(D.Left,X<-.38f); Set(D.Up,Y>.38f); Set(D.Down,Y<-.38f);
                // Release keys not held now: OnKeyUp of an up key is harmless.
                return;
            }
            (E.Right ? Pad->Want.RX : Pad->Want.LX)=X;
            (E.Right ? Pad->Want.RY : Pad->Want.LY)=Y;
            return;
        }
        if (C.Keyboard)
        {
            for (const FCourtBindings::FButton* B:{&L.Shoot,&L.Pass,&L.Jump,&L.Pick,&L.Modifier,&L.Turbo,&L.Secondary(),&L.Ultimate,&L.Pause})
                if (B->Pad==PadProbe::Key(E.Button)) { Pad->Keys.Add({B->Key,E.Down}); return; }
            return;
        }
        if (E.Button==EPadButton::LT) { Pad->Want.LT=E.Down ? E.Value : 0; return; }
        if (E.Button==EPadButton::RT) { Pad->Want.RT=E.Down ? E.Value : 0; return; }
        const uint32 Bit=FPadRaw::Bit(E.Button);
        Pad->Want.Held=E.Down ? Pad->Want.Held|Bit : Pad->Want.Held&~Bit;
    }

    void Release(const FCase* C)
    {
        FVirtualPad* Pad=FVirtualPad::Live;
        if (!Pad) return;
        if (C && C->Keyboard)
        {
            const auto& L=FCourtBindings::Get(KeyboardTeamSize);
            for (const FCourtBindings::FButton* B:{&L.Shoot,&L.Pass,&L.Jump,&L.Pick,&L.Modifier,&L.Turbo,&L.Secondary(),&L.Ultimate})
                Pad->Keys.Add({B->Key,false});
            for (const auto* D:{&L.Move,&L.Dribble})
                for (const FKey* K:{&D->Up,&D->Down,&D->Left,&D->Right}) Pad->Keys.Add({*K,false});
        }
        Pad->Want={};
    }

    void Record(const FCase& C,const FString& Result)
    {
        TArray<FString> Tokens=Seen.Array();
        Tokens.Sort();
        FString Input;
        for (const FEvent& E:C.Events)
            Input+=FString::Printf(TEXT("%.2f %s %s; "),E.T,E.Stick ? (E.Right ? TEXT("RS") : TEXT("LS")) : FPadRaw::Name(E.Button),
                E.Stick ? *E.Aim : (E.Down ? TEXT("down") : TEXT("up")));
        const FString Row=FString::Printf(TEXT("%s\t%s\t%s\t%s\t%s\t%s"),*C.Name,*C.Line,*Input,*Result,
            *(C.Note.IsEmpty() ? FString::Join(C.Expect,TEXT(" & ")) : C.Note),*FString::Join(Tokens,TEXT(" ")));
        Rows.Add(Row);
        UE_LOG(LogTemp,Display,TEXT("PADSWEEP %s"),*Row);
        FFileHelper::SaveStringArrayToFile(Rows,*Out,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    bool Tick(float Dt)
    {
        if (Finished) return true;
        APlayerController* PC=nullptr;
        ACourtHUD* H=Hud(PC);
        if (!H || !FVirtualPad::Live) return true;
        FMatch& M=H->M;
        Bind(M);
        Real+=Dt;
        if (Index<0 && Cases.Num() && Cases[0].Live && !H->Menu && M.Live>0)
        {
            Release(nullptr);
            Index=0;
            Staged=false;
        }
        if (Index<0)
        {
            // Wait for a live court. An inbound the human must start gets A taps.
            Waited+=Dt;
            if (H->Menu || !M.LivePlay() || M.Phase!=EPlay::Carry || M.LegendaryFrozen())
            {
                if (Waited>6 && FMath::Fmod(Waited,2.)<Dt) Apply(*H,FCase(),FEvent{0,EPadButton::A,true});
                else if (Waited>6) Apply(*H,FCase(),FEvent{0,EPadButton::A,false});
                if (Waited>60) { Rows.Add(TEXT("harness\t\t\tFAIL\tlive court\tno live play after 60 s")); Done(); }
                return true;
            }
            Release(nullptr);
            Index=0;
            Staged=false;
        }
        if (Index>=Cases.Num()) { Done(); return true; }
        const FCase& C=Cases[Index];
        if (!Staged)
        {
            // Let the previous case's play settle back into a carry first.
            if (!C.Live && (M.LegendaryFrozen() || M.Phase==EPlay::Final)) return true;
            if (!C.Live && (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk || M.Phase==EPlay::Tell))
            { if ((Waited+=Dt)<6) return true; }
            if (Settling)
            {
                // Behind the Play turns to the new attack end after a change of possession; a stick held through
                // the turn would read inverted. Let the turn finish, then stage again (same team: no second turn).
                Settle+=Dt;
                if ((!CameraSettled(*H) || Frozen(M)) && Settle<4) return true;
                Settling=false;
                H->Inputs.ResetForStage(); // no readout or pending edge carries across a staged case (dabdbbad)
                Stage(M,C);
            }
            else
            {
                Waited=0;
                const int Before=M.Team;
                if (C.Live) Begin(M);
                else
                {
                    H->Inputs.ResetForStage();
                    Stage(M,C);
                }
                // Also wait out a freeze carried over from the last case (a dunk's impact hold or an
                // Ultimate stop): presses during it read as "no action in this state".
                if (!C.Live && (M.Team!=Before || !CameraSettled(*H) || Frozen(M))) { Settling=true; Settle=0; return true; }
            }
            Seen.Reset();
            Lost0=M.IsPlayer(Ctl) ? M.A[Ctl].Turnovers : 0;
            HalfWon=Doubled=false;
            if (!C.Blocker.IsNone())
            {
                if (M.Data[Ctl].Id!=C.Blocker || C.Offense || C.Live || !C.Legal.IsEmpty())
                {
                    Note(TEXT("invalidblockdraft"));
                    Record(C,TEXT("FAIL"));
                    ++Index;
                    return true;
                }
                StageBlock(M,C);
            }
            if (LegalSetup) Note(TEXT("legalsetup"));
            if (!SideNote.IsEmpty()) Note(SideNote);
            // athlete= names a hero on the human team; otherwise the default athlete plays the case.
            if (!C.Athlete.IsNone() && M.IsPlayer(Ctl))
                Note(M.Data[Ctl].Id==C.Athlete ? TEXT("athlete:")+C.Athlete.ToString() : FString(TEXT("noathlete")));
            if (!C.Legal.IsEmpty() && M.IsPlayer(Ctl))
                Note(TEXT("who:")+M.Data[Ctl].Id.ToString()+TEXT(":")+(C.Legal==TEXT("ult") ? M.Data[Ctl].UltimatePrimary : FString(TEXT("skill"))));
            PreviousCourtAge=H->Age;
            Clock=0;
            Fired=0;
            Shift=0;
            FirstLegal=-1;
            StageTeam=M.Team;
            Staged=true;
            return true;
        }
        Clock+=PadCaseDelta(M.TeamSize,C.Live,Dt,PreviousCourtAge,H->Age);
        PreviousCourtAge=H->Age;
        // The reaction clock starts when the special first turns legal in this case (the prompt a player
        // sees), not when the scripted press comes due: a press marked legal fires at max(T, first legal + react).
        if (!C.Legal.IsEmpty() && FirstLegal<0 && Legal(M,C,LegalMove)) FirstLegal=Clock;
        while (Fired<C.Events.Num() && C.Events[Fired].T+Shift<=Clock)
        {
            const FEvent& E=C.Events[Fired];
            // A press marked "legal" waits for the special to be legal, as a player waits for the prompt.
            if (E.WhenLegal && E.Down && M.Team!=StageTeam)
            {
                // Possession changed before the special became legal: drop the press, never fire it on the other side.
                Note(TEXT("legallost"));
                ++Fired;
                continue;
            }
            if (E.WhenLegal && E.Down)
            {
                const bool Now=Legal(M,C,LegalMove);
                if (Now && FirstLegal<0) FirstLegal=Clock;
                const bool Due=FirstLegal>=0 && Clock>=FirstLegal+E.React;
                if (!Due && Clock<C.End-.4) break;
                // legalpress: legal at the actual press after the reaction delay. A press forced at the
                // End-0.4 deadline is marked legalforced instead, even if it happens to be legal then.
                Note(Now && Due ? TEXT("legalpress") : TEXT("legalforced"));
                Shift=FMath::Max(Shift,Clock-E.T); // later events keep their spacing from this press
            }
            // A press marked "set" waits until the game itself has the handler contained by a set defender
            // (FMatch::ContainingDefender: in stance, facing, in the lane, within EnterM, handler slow), the
            // state a blow-by needs. setpress: contained at the press; setforced: never, pressed at End-0.4.
            if (E.WhenSet && (E.Down || E.Stick))
            {
                const bool Set=M.Owner==Ctl && M.ContainingDefender(Ctl)>=0;
                if (!Set && Clock<C.End-.4) { Note(TEXT("setwait:")+WhyNotSet(M,true)); break; }
                Note(Set ? TEXT("setpress") : TEXT("setforced"));
                if (!Set) Note(TEXT("setwhy:")+WhyNotSet(M));
                Shift=FMath::Max(Shift,Clock-E.T);
            }
            if (!C.Blocker.IsNone() && E.Down && (E.Button==EPadButton::Y || E.Button==EPadButton::RB || E.Button==EPadButton::LB))
            {
                if (M.Phase==EPlay::Shot && M.Elapsed>=M.BlockClose[Ctl] && M.Rising())
                    Note(TEXT("latepress"));
                UE_LOG(LogTemp,Display,TEXT("BLOCK PRESS case=%s actor=%d live=%.5f release=%.5f BlockClose=%.5f age=%.5f"),
                    *C.Name,Ctl,M.Live,M.BlockReleaseAt,M.BlockReleaseAt+M.BlockClose[Ctl],M.Elapsed);
            }
            if (E.Down && E.Button!=EPadButton::Count && PadProbe::Key(E.Button)==FCourtBindings::Get(M.TeamSize).Ultimate.Pad && M.IsPlayer(Ctl))
            {
                // The card the player saw (last completed HUD tick) against the same check on this frame.
                // Compare outcomes only when both agree, so a one-frame change of situation is not blamed.
                const FCardState& Shown=H->CompactHUD.Cards[Ctl];
                const FCardState Now(M,Ctl,H->Intent.Move);
                Note(Shown.CanFire ? FString(TEXT("ready:1")) : Shown.Full ?
                    TEXT("ready:0:")+Shown.Blocker.Replace(TEXT(" "),TEXT("_")) : FString(TEXT("ready:empty")));
                if (Shown.Full && !Shown.CanFire && Shown.Blocker.IsEmpty()) Note(TEXT("noreason"));
                ReadyPress=Shown.Full && Now.Full && Shown.CanFire==Now.CanFire ? int(Now.CanFire) : -1;
            }
            Apply(*H,C,C.Events[Fired++]);
        }
        ReadFeed();
        Observe(M);
        if (!C.Blocker.IsNone())
        {
            if (M.Phase==EPlay::Shot) Note(M.Scoop ? TEXT("release:lay") : TEXT("release:jumper"));
            if (M.PendingBlock.Player==Ctl && M.PendingBlock.Boosted && M.PendingBlock.StartS>=M.BlockClose[Ctl])
                Note(TEXT("boostcall"));
            if (M.Swat.Active(M) && M.Swat.Player==Ctl)
            {
                if (!M.Elapsed) Note(TEXT("contact"));
                if (M.Swat.Counter) Note(TEXT("secured"));
                else if (M.Elapsed>0 && FVector::Dist(FVector(M.Ball,M.Z),M.Swat.Point)>.001)
                    Note(TEXT("deflected"));
            }
        }
        // What the player was shown: the HUD's resolved-action readout (InputDisplay).
        if (H->Inputs.Showing(H->Age) && (H->Inputs.Actor==Ctl || H->Inputs.Actor==INDEX_NONE))
        {
            Note(TEXT("shown:")+H->Inputs.Key+TEXT(">")+H->Inputs.Result.Replace(TEXT(" "),TEXT("_")));
            if (M.IsPlayer(Ctl) && Hesitating(M.A[Ctl]) && (H->Inputs.Result==TEXT("CROSSOVER") || H->Inputs.Result==TEXT("WIDE CROSS")))
                Note(TEXT("labelmismatch"));
            // All four deny codes stamp DeniedAt with the readout (red or grey "ignored: <reason>").
            if (H->Inputs.DeniedAt==H->Inputs.At) Note(TEXT("denyshown"));
        }
        Log(*H,C.Name);
        if (Clock<C.End) return true;
        bool Pass=true;
        for (const FString& E:C.Expect) Pass&=Matches(Seen,E);
        for (const FString& F:C.Forbid) Pass&=!Matches(Seen,F);
        Record(C,Pass ? TEXT("PASS") : TEXT("FAIL"));
        if (!SavedReplacement.IsEmpty())
        {
            M.Data[Ctl].ReplacesMove=SavedReplacement;
            SavedReplacement.Reset();
        }
        Release(&C);
        if (M.Paused) { Apply(*H,FCase(),FEvent{0,EPadButton::Start,true}); }
        ++Index;
        Staged=false;
        Waited=0; // each case waits out the previous play from zero
        return true;
    }

    void Done()
    {
        Finished=true;
        Flush();
        int Passed=0;
        for (const FString& Row:Rows) Passed+=Row.Contains(TEXT("\tPASS\t"));
        Rows.Add(FString::Printf(TEXT("SUMMARY\t%s\t\t%s\t%d/%d\t"),*Source,
            Passed==Cases.Num() ? TEXT("PASS") : TEXT("FAIL"),Passed,Cases.Num()));
        FFileHelper::SaveStringArrayToFile(Rows,*Out,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        UE_LOG(LogTemp,Display,TEXT("PADSWEEP done %d/%d -> %s"),Passed,Cases.Num(),*Out);
        if (FParse::Param(FCommandLine::Get(),TEXT("PadSweepExit"))) FPlatformMisc::RequestExit(false);
    }
};

namespace
{
FVirtualPadModule GVirtualPad;
FDelayedAutoRegisterHelper GVirtualPadRegistration(EDelayedRegisterRunPhase::EndOfEngineInit,[]
{
    const FString Path=ScriptPath();
    FPadSweep::Get().Feed=FeedPath();
    if (Path.IsEmpty() && FPadSweep::Get().Feed.IsEmpty()) return;
    if (Path.IsEmpty() ? !FPadSweep::Get().LoadFeedOnly() : !FPadSweep::Get().Load(Path))
    {
        UE_LOG(LogTemp,Error,TEXT("PADSWEEP could not read %s"),*Path);
        return;
    }
    IModularFeatures::Get().RegisterModularFeature(IInputDeviceModule::GetModularFeatureName(),&GVirtualPad);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float Dt){ return FPadSweep::Get().Tick(Dt); }));
});
}

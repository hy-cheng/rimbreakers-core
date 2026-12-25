#include "InputDisplay.h"
#include "CourtPaint.h"

using namespace CourtPaint;
namespace
{
using Button=EPadButton;
FString ButtonText(const FCourtGlyphs& Device,Button B)
{
    const auto& Map=FCourtBindings::Get();
    switch (B)
    {
    case Button::A: return Map.Pass.Label(Device);
    case Button::B: return Map.Pick.Label(Device);
    case Button::X: return Map.Shoot.Label(Device);
    case Button::Y: return Map.Jump.Label(Device);
    case Button::LB:
    case Button::RB: return (PadProbe::Key(B)==Map.Ultimate.Pad ? Map.Ultimate : Map.Screen).Label(Device);
    case Button::LT: return Map.Modifier.Label(Device);
    case Button::RT: return Map.Turbo.Label(Device);
    case Button::Start: return Map.Pause.Label(Device);
    case Button::Back: return Device.IsSony() ? TEXT("SHARE") : TEXT("BACK");
    case Button::LS: return Device.Key(TEXT("LS"));
    case Button::RS: return Device.Key(TEXT("RS"));
    default: return TEXT("D-PAD");
    }
}
}

void FInputDisplay::Load()
{
    const TCHAR* Section=TEXT("InputDisplay");
    GConfig->GetBool(Section,TEXT("Enabled"),Visible,GGameIni);
    GConfig->GetFloat(Section,TEXT("ActionSeconds"),Hold,GGameIni);
    GConfig->GetFloat(Section,TEXT("DenySeconds"),DeniedSeconds,GGameIni);
    GConfig->GetBool(Section,TEXT("ShowInputs"),Visible,GGameUserSettingsIni);
    if (FParse::Param(FCommandLine::Get(),TEXT("ShowInputs"))) Visible=true;
}

void FInputDisplay::Toggle()
{
    Visible=!Visible;
    GConfig->SetBool(TEXT("InputDisplay"),TEXT("ShowInputs"),Visible,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

float FInputDisplay::Blink(float Since) const
{
    if (Since<0 || Since>=DeniedSeconds) return 0;
    return FMath::Sin(PI*Since/DeniedSeconds);
}

FString FInputDisplay::Prompt(EPadButton B,bool Turbo) const
{
    const FString Name=ButtonText(Glyphs,B);
    if (Turbo && B==Button::B && !Raw.Down(Button::LT)) return ButtonText(Glyphs,Button::RT)+TEXT("+")+Name;
    if (Turbo && (B==Button::X || B==Button::A)) return ButtonText(Glyphs,Button::RT)+TEXT("+")+Name;
    if ((B==Button::A || B==Button::X || B==Button::B || B==Button::Y) && Raw.Down(Button::LT)) return ButtonText(Glyphs,Button::LT)+TEXT("+")+Name;
    return Name;
}

void FInputDisplay::Report(FString Input,FString Action,float Now,EFeedback Feedback)
{
    Key=MoveTemp(Input);
    Result=MoveTemp(Action);
    At=Now;
    Kind=Feedback;
    Pending={};
}

void FInputDisplay::Ignore(FString Why,float Now)
{
    Report(Pending.Prompt,FString::Printf(TEXT("(ignored: %s)"),*Why),Now,EFeedback::Ignored);
}

void FInputDisplay::Sample(const FPadRaw& State,FCourtGlyphs Family,int Source,int Player,float Now,bool Switched)
{
    Raw=State;
    Device=Source;
    Actor=Player;
    Glyphs=Family;
    for (Button B:{Button::RB,Button::LB,Button::X,Button::A,Button::B,Button::Y,
                   Button::LS,Button::RS,Button::Back,Button::Left,Button::Right,Button::Up,Button::Down})
    {
        if (!Raw.Tapped(B)) continue;
        Pending={Player,B,Prompt(B,Raw.Down(Button::RT)),Now+.18f};
        if (Player<0) Ignore(TEXT("no controlled player"),Now);
        else if (B==Button::A && Switched) Report(Pending.Prompt,TEXT("SWITCH"),Now);
        else if (B>=Button::LS) Ignore(TEXT("unassigned"),Now);
        break;
    }
}

void FInputDisplay::Deny(const FMatch& M,int I,EInputDeny Why,float Now)
{
    if (!M.IsPlayer(I)) return;
    const bool Trio=M.TeamSize==3;
    const auto& Layout=FCourtBindings::Get(M.TeamSize);
    if (Trio && (Why==EInputDeny::SkillNoPower || Why==EInputDeny::SkillNotLegal)) return;
    const bool Uncharged=Why==EInputDeny::UltimateNotCharged;
    const bool Ultimate=Uncharged || Why==EInputDeny::UltimateNotLegal ||
        (Why==EInputDeny::NotControlled && Pending.Player==I && Pending.Button!=Button::Count && PadProbe::Key(Pending.Button)==Layout.Ultimate.Pad);
    // A defensive switch can change the active seat between the press and the reply.
    Actor=I;
    if (Ultimate)
    {
        UltimateAt[I]=Now;
        FString Reason;
        if (Uncharged) Reason=TEXT("NOT CHARGED");
        else
        {
            const bool Attack=M.TeamOf(I)==M.Team;
            const bool Scores=M.Data[I].UltimatePoints!=0;
            if (Why==EInputDeny::UltimateNotLegal && Attack!=Scores)
                Reason=Scores ? TEXT("OFFENSE ONLY") : TEXT("DEFENSE ONLY");
            else
                Reason=M.UltimateBlocker(I,Previous.Player==I ? Previous.Move : V2::ZeroVector).ToUpper();
        }
        if (Reason.IsEmpty()) Reason=TEXT("NOT AVAILABLE");
        Report(Layout.Ultimate.Label(Glyphs),Reason,Now,EFeedback::Denied);
    }
    else if (!Trio && Why==EInputDeny::SkillNoPower)
    {
        PowerAt[M.TeamOf(I)]=Now;
        Report(Layout.Skill.Label(Glyphs),TEXT("NO POWER"),Now,EFeedback::Denied);
    }
    else
    {
        if (Why!=EInputDeny::NotControlled) Pending.Prompt=Layout.Skill.Label(Glyphs);
        else if (Pending.Player!=I) Pending.Prompt=TEXT("INPUT");
        Ignore(M.Selected==I && M.RejectTime>0 && !M.Reason.IsEmpty() ? M.Reason.ToLower() :
            Why==EInputDeny::NotControlled ? TEXT("no control") : TEXT("not legal here"),Now);
    }
    DeniedAt=At;
}

// Take a read-only snapshot around the real Step. A pass wind-up or held shot
// can finish several ticks after the button edge, including a change of owner.
void FInputDisplay::BeforeStep(const FMatch& M,int I,const FCommands& C,float Now)
{
    Previous={};
    if (!M.IsPlayer(I)) return;
    const auto& P=M.A[I];
    Previous={M.Owner,I,M.Phase,M.Notice,P.Air,P.Reach,M.Alley.Valid(),P.SigSerial,M.SpecialGrants[I],P.LastFumble.Serial,M.Economy.Uses[I][true],C.Move,P.Lay,P.CallWait,C.CallScreen};
    if (M.TeamSize==3 && M.TeamOf(I)==M.Team)
    {
        const auto& Layout=FCourtBindings::Get(3);
        // A previous confirmation can outlive the next shoulder press.
        if ((C.ScreenEdge || (C.Pass && C.OopHeld)) && Result==TEXT("SCREEN"))
        {
            Key.Reset();
            Result.Reset();
        }
        if (C.Pass && C.OopHeld)
            Pending={I,Button::A,Layout.AlleyLabel(Glyphs,TEXT("+")),Now+.18f};
        else if (C.CallScreen)
            Pending={I,Button::RB,Layout.Screen.Label(Glyphs),Now+.18f};
        else if (C.ScreenEdge && Pending.Button==Button::RB && M.Owner==I)
            Pending={}; // The physical press only arms a delayed call.
        if (C.Pass && Pending.Button==Button::A)
        {
            if (!C.OopHeld) Pending.Prompt=Prompt(Button::A,false);
            return;
        }
    }
    if (Pending.Player!=I) return;
    if (M.TeamOf(I)!=M.Team && C.Stance) Pending.Prompt=ButtonText(Glyphs,Pending.Button);
    else if ((Pending.Button==Button::A && C.Pass) || (Pending.Button==Button::X && (C.Shoot || C.Reach)))
        Pending.Prompt=Prompt(Pending.Button,C.Turbo);
}

void FInputDisplay::AfterStep(const FMatch& M,int Selected,float Now)
{
    const int I=Previous.Player;
    if (!M.IsPlayer(I)) return;
    const auto& P=M.A[I];
    if (M.TeamSize==3 && Previous.CallScreen && Pending.Player==I &&
        Pending.Button==Button::RB && P.CallWait>Previous.CallWait)
        return Report(Pending.Prompt,TEXT("SCREEN"),Now);
    const bool NewMessage=M.Actor==I && M.Notice>Previous.Notice;
    // Beat can replay on the relay finish after the player has switched receivers.
    if (M.SpecialGrants[I]!=Previous.Grants)
    {
        const auto& Data=M.Data[I];
        // A same-step counter replaces Star. The original actor still owns the spend.
        const bool Trio=M.TeamSize==3;
        const auto& Layout=FCourtBindings::Get(M.TeamSize);
        const bool Manual=Pending.Player==I && Pending.Button!=Button::Count && PadProbe::Key(Pending.Button)==Layout.Ultimate.Pad;
        const bool Super=M.EarnedSpecials() ? M.Economy.Uses[I][true]>Previous.UltimateUses :
            (M.Star==I ? M.SuperPop : Manual);
        if (Super) Report(Manual ? Layout.Ultimate.Label(Glyphs) : FString(TEXT("AUTO")),
            Manual && Trio ? FString(TEXT("ULT")) : (FString(TEXT("ULTIMATE: "))+Data.UltimateName).ToUpper(),Now);
        else if (!Trio) Report(Layout.Skill.Label(Glyphs),(FString(TEXT("SKILL: "))+Data.SignatureName).ToUpper(),Now);
        return;
    }
    if (P.SigSerial!=Previous.SigSerial && Pending.Player==I)
    {
        Report(Pending.Prompt,SigMoves::Label(P.LastSig),Now);
        return;
    }
    if (NewMessage && (M.Message==TEXT("BETWEEN THE LEGS") || M.Message==TEXT("BEHIND THE BACK") || M.Message==TEXT("SPIN") || M.Message==TEXT("CROSSOVER") ||
        M.Message==TEXT("WIDE CROSS") || M.Message==TEXT("HESITATION") || M.Message==TEXT("STEP BACK") ||
        M.Message==TEXT("IN AND OUT") || M.Message==TEXT("PUSH CROSS") || M.Message==TEXT("DOUBLE CROSSOVER")))
    {
        // The optional right stick requests the same moves as B.
        const bool Stick=P.StickCross || M.Message==TEXT("DOUBLE CROSSOVER");
        Report(Stick ? ButtonText(Glyphs,Button::RS) : Pending.Button==Button::B ? Pending.Prompt : ButtonText(Glyphs,Button::B),M.Message,Now);
        return;
    }
    if (Pending.Player!=I) return;
    auto Done=[&](const TCHAR* Action){Report(Pending.Prompt,Action,Now);};
    switch (Pending.Button)
    {
    case Button::A:
        if (Previous.Owner==I && !Previous.HadAlley && M.Alley.Valid())
            return Done(M.Alley.PosterMark>=0 ? TEXT("POSTER CHECK") : TEXT("OOP"));
        if (Previous.Owner==I && Previous.Phase!=EPlay::Pass && M.Phase==EPlay::Pass) return Done(TEXT("PASS"));
        if (Selected!=I && M.IsPlayer(Selected)) return Done(TEXT("SWITCH"));
        if (P.Throw.Left>0) return;
        break;
    case Button::X:
        // RollHandle clears Lay and locks the athlete before the HUD sees the loose ball.
        if (Previous.Owner==I && P.LastFumble.Serial>Previous.FumbleSerial)
            return Done(TEXT("FUMBLE"));
        // Release and contact can resolve inside one Step, skipping the visible flight phase.
        if (Previous.Owner==I && Previous.Phase!=EPlay::Loose && M.Phase==EPlay::Loose &&
            !M.Swat.Counter && M.Swat.Active(M))
            return Done(TEXT("BLOCKED"));
        // A counter can transfer possession straight from Carry to Carry.
        // Resolve the pending shot before the generic timeout or reach checks.
        if (Previous.Owner==I && M.TeamOf(I)!=M.Team)
        {
            if (M.Stopped==I && M.IsPlayer(M.Stopper) && (M.StopLeft>0 || M.SuperPop))
                return Report(Pending.Prompt,TEXT("INTERRUPTED: ")+M.Data[M.Stopper].UltimateName.ToUpper(),Now);
            return Done(TEXT("INTERRUPTED"));
        }
        if (Previous.Owner==I && Previous.Phase!=M.Phase)
        {
            if (M.Phase==EPlay::Dunk) return Done(P.Finish==EFinish::Power ? TEXT("POWER DUNK") : TEXT("DUNK"));
            if (M.Phase==EPlay::Shot)
            {
                if (Pending.Gathered && P.Finish==EFinish::Lay) { Pending={}; return; }
                return Done(P.Finish==EFinish::Lay ? TEXT("LAYUP") : TEXT("JUMPER"));
            }
        }
        // A gather is an accepted action even if it lasts longer than the readout.
        // Preserve its edge for a later fumble, block or counter, never a timeout.
        if (Previous.Owner==I && Previous.Lay<=0 && P.Lay>0 && !Pending.Gathered)
        {
            Pending.Gathered=true;
            Key=Pending.Prompt;
            Result=TEXT("LAYUP");
            Kind=EFeedback::Success;
            At=Now;
            return;
        }
        if (Pending.Gathered)
        {
            if (P.Lay<=0) Pending={};
            return;
        }
        if (NewMessage && M.Message==TEXT("PUMP FAKE")) return Done(TEXT("PUMP FAKE"));
        if (P.Reach>Previous.Reach) return Done(TEXT("REACH"));
        // The drive can own X well before the gather starts. Follow its buffer through takeoff.
        if (Previous.Owner==I && M.Phase==EPlay::Carry && P.RimPress>0) return;
        if (P.Hold>0 || P.Lay>0 || (Previous.Owner==I && M.Phase==EPlay::Tell)) return;
        break;
    case Button::Y:
        if (P.Post.Active) return Done(TEXT("POST UP"));
        if (P.Air>Previous.Air) return Done(TEXT("JUMP"));
        break;
    case Button::B:
        if (P.Link.Queued) return;
        if (P.CrossAge) return Done(TEXT("DRIBBLE"));
        break;
    default: break;
    }
    if (Now<Pending.Until || M.LateActions[I].Buffered) return;
    if (M.Selected==I && M.RejectTime>0 && !M.Reason.IsEmpty()) Ignore(M.Reason.ToLower(),Now);
    else Ignore(!M.LivePlay() ? TEXT("dead ball") : P.Down>0 ? TEXT("down") : !P.Free() ? TEXT("busy") :
        M.Owner!=I && M.TeamOf(I)==M.Team ? TEXT("off ball") : TEXT("no action in this state"),Now);
}

void FInputDisplay::DrawPad(CourtPaint::FCompactPaint& P,const FPlayerRingTheme& T,V2 O) const
{
    const auto PadWhite=FColor::White;
    const FColor Rim(150,173,201),Keycap(38,52,72),Shell(18,26,40),Ink(7,12,21);
    const auto Active=T.Lime;
    // The two round grips overlap the convex centre, with the thumb zones clear of the readout.
    auto Pt=[&](float X,float Y){ return O+V2(X,Y); };
    auto Box=[&](V2 C,float W,float H,float Radius,FColor Color,float Alpha=1.f){
        P.Fill(RoundPath(C-V2(W,H)*.5,{W,H},Radius),Color,Alpha);
    };
    auto Dot=[&](V2 C,float R,FColor Color){Box(C,R*2,R*2,R,Color);};
    auto Body=[&](float Edge,float Y,FColor Color){
        Box(Pt(0,77+Y),207+Edge,83+Edge,36,Color);
        for (int Sign:{-1,1})
        {
            const V2 Side=Pt(Sign*85,76+Y);
            Dot(Side,39+Edge*.5f,Color);
            const V2 Base=Pt(Sign*106,126+Y);
            Dot(Base,21+Edge*.5f,Color);
            P.Fill({Side+V2(-36-Edge*.5,2),Side+V2(36+Edge*.5,2),
                Base+V2(21+Edge*.5,5),Base+V2(-21-Edge*.5,5)},Color);
            Dot(Pt(Sign*34,108+Y),26+Edge*.5f,Color);
        }
    };
    Body(7,4,Ink);
    Body(4,0,Rim);
    Body(0,0,Shell);
    struct FCaption { FString Word; V2 Point; float Height; FColor Color; };
    TArray<FCaption,TInlineAllocator<20>> Captions;
    auto Text=[&](FString Word,V2 Center,float H,FColor Color){
        Captions.Add(FCaption{MoveTemp(Word),Center,H,Color});
    };
    auto Held=[&](Button B){return Raw.Down(B) || Raw.Tapped(B);};
    auto Cap=[&](Button B,V2 C,float W,float H,FString Word){
        const bool On=Held(B);
        Box(C,W+2,H+2,H*.45f,On ? PadWhite : Rim);
        Box(C,W,H,H*.45f,On ? Active : Keycap);
        const float Size=FMath::Min(H*.85f,W*1.46f/FMath::Max(1,Word.Len()));
        Text(Word,C,Size,On ? Ink : PadWhite);
    };
    for (int Sign:{-1,1})
    {
        const Button Trigger=Sign<0 ? Button::LT : Button::RT;
        const Button Shoulder=Sign<0 ? Button::LB : Button::RB;
        const float Depth=FMath::Clamp(Sign<0 ? Raw.LT : Raw.RT,0.f,1.f);
        const V2 C=Pt(Sign*78,10);
        Box(C,62,20,8,Depth>0 ? PadWhite : Rim);
        Box(C,60,18,7,Keycap);
        if (Depth>0) Box(C+V2(0,9*(1-Depth)),58,18*Depth,3,Active);
        Text(ButtonText(Glyphs,Trigger),C,14,Depth>.55f ? Ink : PadWhite);
        Cap(Shoulder,Pt(Sign*78,32),72,17,ButtonText(Glyphs,Shoulder));
    }
    const bool Sony=Glyphs.IsSony();
    const V2 Hat=Sony ? Pt(-83,72) : Pt(-34,108);
    for (int J=0;J<4;++J)
    {
        const V2 D=V2(0,-1).GetRotated(90.f*J);
        const Button Dirs[]={Button::Up,Button::Right,Button::Down,Button::Left};
        const Button Face[]={Button::Y,Button::B,Button::A,Button::X};
        const bool On=Held(Dirs[J]);
        Box(Hat+D*11,J%2 ? 15 : 12,J%2 ? 12 : 15,2,On ? Active : Rim);
        const V2 C=Pt(83,72)+D*19;
        const Button B=Face[J];
        FString Word=ButtonText(Glyphs,B);
        if (!Glyphs.IsPad() && Word.StartsWith(TEXT("SPACE"))) Word=TEXT("SPC");
        Dot(C,12,Held(B) ? PadWhite : Rim);
        Dot(C,11,Held(B) ? Active : Keycap);
        const FColor FaceInk=Held(B) ? Ink : PadWhite;
        if (Sony)
        {
            // Outline the Sony glyphs so missing font fallback never produces tofu.
            if (B==Button::A)
            {
                P.Line({C-V2(5,5),C+V2(5,5)},FaceInk,2);
                P.Line({C+V2(-5,5),C+V2(5,-5)},FaceInk,2);
            }
            else if (B==Button::Y) P.Line({C+V2(0,-7),C+V2(7,5),C+V2(-7,5),C+V2(0,-7)},FaceInk,2);
            else P.Line(RoundPath(C-V2(6,6),{12,12},B==Button::B ? 6 : 1),FaceInk,2);
        }
        else Text(Word,C,FMath::Min(17.f,30.f/FMath::Max(1,Word.Len())),FaceInk);
    }
    for (int Sign:{-1,1})
    {
        const bool Left=Sign<0;
        const V2 C=Left && !Sony ? Pt(-83,72) : Pt(Sign*34,108);
        const Button B=Left ? Button::LS : Button::RS;
        const V2 Stick=V2(Left ? Raw.LX : Raw.RX,Left ? -Raw.LY : -Raw.RY).GetClampedToMaxSize(1);
        Dot(C,21,Held(B) ? Active : Rim);
        Dot(C,18,Ink);
        Dot(C,14,Keycap);
        Dot(C+Stick*13,6,Held(B) || !Stick.IsNearlyZero(.1) ? Active : PadWhite);
        if (!Glyphs.IsPad()) Text(Left ? TEXT("WASD") : TEXT("ARROWS"),C+V2(0,-25),10,PadWhite);
        else Text(ButtonText(Glyphs,B),C+V2(0,12),9,Held(B) ? Active : Rim);
    }
    Cap(Button::Back,Pt(-23,63),36,15,Glyphs.IsPad() ? ButtonText(Glyphs,Button::Back) : TEXT("-"));
    Cap(Button::Start,Pt(23,63),36,15,ButtonText(Glyphs,Button::Start));
    Box(Pt(0,83),26,3,1,Active);
    P.Flush();
    for (auto& L:Captions) P.Label(L.Word,L.Point,L.Height,L.Color);
}

void FInputDisplay::Draw(UCanvas* Canvas,const FPlayerRingTheme& T,float Now,V2 Offset) const
{
    if (!Visible && (DeniedAt!=At || !Showing(Now))) return;
    FCompactPaint P(Canvas);
    const V2 O=V2(960,Canvas->SizeY/P.S-197)+Offset;
    const auto PadWhite=FColor::White;
    const FColor Rim(150,173,201),Ink(7,12,21);
    auto Pt=[&](float X,float Y){ return O+V2(X,Y); };
    auto Box=[&](V2 C,float W,float H,float Radius,FColor Color,float Alpha=1.f){
        P.Fill(RoundPath(C-V2(W,H)*.5,{W,H},Radius),Color,Alpha);
    };
    if (Visible) DrawPad(P,T,O);
    if (!Showing(Now)) return;

    const auto Color=Kind==EFeedback::Denied ? T.Alert : Kind==EFeedback::Ignored ? Rim : PadWhite;
    const float W=FMath::Clamp((Key.Len()+Result.Len())*12.f+86,245.f,600.f);
    const float Size=FMath::Min(21.f,(W-58)*1.6f/FMath::Max(1,Key.Len()+Result.Len()));
    const float Left=FMath::Max(54.f,Key.Len()*Size*.62f+20);
    const V2 C=Pt(0,174),Arrow=C+V2(Left-W*.5+10,0);
    Box(C,W,35,8,Ink,.96f);
    Box(C+V2(-W*.5+3,0),4,24,2,Color);
    P.Line({Arrow-V2(8,0),Arrow+V2(8,0)},Color,2);
    P.Line({Arrow+V2(2,-6),Arrow+V2(8,0),Arrow+V2(2,6)},Color,2);
    P.Flush();
    P.Label(Key,C+V2((Left-W)*.5+4,0),Size,PadWhite);
    P.Label(Result,C+V2(Left*.5+12,0),Size,Color);
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputReadoutTest,"T3.HUD.InputReadout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInputReadoutTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.LocalTeams=true;
    M.Selected=0;
    for (int I:M.Players()) M.Cpu[I]=false;
    M.Economy.Enabled=true;
    FInputDisplay D;
    FPadRaw State;
    State.Pressed=State.Held=FPadRaw::Bit(EPadButton::RB);
    D.Sample(State,{ECourtFamily::Xbox},1,0,1);
    M.Script[0].CallScreen=true;
    D.BeforeStep(M,0,M.Script[0],1);
    M.Step(1.f/60,{});
    D.AfterStep(M,0,1);
    M.Script[0]={};
    TestTrue(TEXT("Screen call acknowledges the right bumper"),D.Key==TEXT("RB") && D.Result==TEXT("SCREEN"));
    TestTrue(TEXT("Readout holds for one second"),D.Showing(1.99f) && !D.Showing(2));
    State.Pressed=State.Held=FPadRaw::Bit(EPadButton::LB);
    D.Sample(State,{ECourtFamily::PlayStation},1,0,2);
    D.Deny(M,0,EInputDeny::UltimateNotCharged,2);
    TestTrue(TEXT("Only the uncharged athlete pulses"),D.Key==TEXT("L1") && D.UltimateAt[0]==2 && D.UltimateAt[1]<0);
    M.Data[3].UltimatePoints=2;
    D.Deny(M,3,EInputDeny::UltimateNotLegal,2.2f);
    TestTrue(TEXT("A scoring Ultimate on defense gives a short denial"),
        D.Result==TEXT("OFFENSE ONLY") && D.At==D.DeniedAt && D.Actor==3 &&
        D.Kind==FInputDisplay::EFeedback::Denied && D.UltimateAt[3]==D.At && D.Key==TEXT("L1"));
    M.Live=1;
    M.Data[1].UltimatePoints=2;
    M.A[1].Meter=M.ChargeCost(1,true);
    M.Selected=1;
    M.RejectTime=.5f;
    M.Reason=TEXT("STALE SHOT REASON");
    D.Sample(State,{ECourtFamily::Xbox},1,1,2.4f);
    D.Deny(M,1,EInputDeny::UltimateNotLegal,2.4f);
    TestTrue(TEXT("Off-ball LB uses the live blocker and blinks the denied chip"),
        D.Result==TEXT("NEEDS BALL") && D.Key==TEXT("LB") && D.UltimateAt[1]==D.At &&
        D.Kind==FInputDisplay::EFeedback::Denied && D.Blink(2.56f-D.UltimateAt[1])>.99f);
    M.A[1].Lock=.4f;
    D.Sample(State,{ECourtFamily::Xbox},1,1,2.6f);
    D.Deny(M,1,EInputDeny::NotControlled,2.6f);
    TestTrue(TEXT("Busy LB still gives a visible denial"),D.Result==TEXT("BUSY") &&
        D.Key==TEXT("LB") && D.UltimateAt[1]==D.At && D.Kind==FInputDisplay::EFeedback::Denied);
    M.A[1].Lock=M.RejectTime=0;
    M.Selected=0;
    State.Pressed=FPadRaw::Bit(EPadButton::A);
    State.Held=State.Pressed|FPadRaw::Bit(EPadButton::RB);
    D.Sample(State,{ECourtFamily::Xbox},1,0,3);
    M.Gain(0);
    FCommands C;
    C.OopHeld=C.Lob=C.Pass=true;
    D.BeforeStep(M,0,C,3);
    M.Phase=EPlay::Pass;
    D.AfterStep(M,0,3);
    TestTrue(TEXT("RB+A fallback reports the actual pass"),D.Key==TEXT("RB+A") && D.Result==TEXT("PASS"));
    State.Pressed=State.Held=FPadRaw::Bit(EPadButton::X);
    D.Sample(State,{ECourtFamily::Xbox},1,0,4);
    M.Gain(0);
    D.BeforeStep(M,0,{},4);
    M.Phase=EPlay::Shot;
    D.AfterStep(M,0,4);
    TestTrue(TEXT("Released jumper is recognised"),D.Key==TEXT("X") && D.Result==TEXT("JUMPER"));
    M.Gain(0);
    State.Held|=FPadRaw::Bit(EPadButton::RT);
    D.Sample(State,{ECourtFamily::Xbox},1,0,4.1f);
    M.A[0].Hold=.5f;
    D.BeforeStep(M,0,{},4.6f);
    M.Gain(4);
    M.Stopped=0;
    M.Stopper=4;
    M.StopLeft=.2f;
    M.Data[4].UltimateName=TEXT("No Fly Zone");
    D.AfterStep(M,0,4.62f);
    TestTrue(TEXT("Counter interrupts an accepted held drive even when both phases are Carry"),
        D.Key==TEXT("RT+X") && D.Result==TEXT("INTERRUPTED: NO FLY ZONE"));
    State.Held=State.Pressed;
    M.StopLeft=0;
    D.Sample(State,{ECourtFamily::Keyboard},0,0,5);
    D.BeforeStep(M,0,{},5);
    D.AfterStep(M,0,5.25f);
    TestTrue(TEXT("Unconsumed edge has a reason"),D.Kind==FInputDisplay::EFeedback::Ignored &&
        D.Result.StartsWith(TEXT("(ignored: ")) && D.Key==FCourtBindings::Get().Shoot.Label(D.Glyphs));
    M.Gain(0);
    State.Held|=FPadRaw::Bit(EPadButton::RT);
    D.Sample(State,{ECourtFamily::Xbox},1,0,30.12f);
    C={};
    C.Turbo=C.Shoot=true;
    D.BeforeStep(M,0,C,30.12f);
    M.A[0].RimPress=.13f;
    D.AfterStep(M,0,30.33f);
    TestTrue(TEXT("Buffered drive survives the generic timeout"),!D.Showing(30.33f));
    D.BeforeStep(M,0,{},30.459f);
    M.A[0].RimPress=-1;
    M.A[0].Hold=.01f;
    D.AfterStep(M,0,30.459f);
    D.BeforeStep(M,0,{},30.611f);
    M.A[0].Hold=0;
    M.A[0].Finish=EFinish::Power;
    M.Phase=EPlay::Dunk;
    D.AfterStep(M,0,30.611f);
    TestTrue(TEXT("Buffered RT+X reports the finish on takeoff"),D.Showing(30.611f) &&
        D.Key==TEXT("RT+X") && D.Result==TEXT("POWER DUNK") && D.Kind==FInputDisplay::EFeedback::Success);
    // One RT+X edge, then a Euro gather that loses the ball before Shot.
    M.Gain(0);
    M.Live=46;
    auto& Handler=M.A[0];
    Handler.RimPress=0;
    D.Sample(State,{ECourtFamily::Xbox},1,0,46.116f);
    D.BeforeStep(M,0,C,46.116f);
    Handler.Hold=.01f;
    D.AfterStep(M,0,46.116f);
    D.BeforeStep(M,0,{},47.003f);
    Handler.Hold=0;
    Handler.MoveClip=TEXT("OB_Euro_Step");
    const float LossAt=M.MoveTiming(Handler.MoveClip).FumbleS;
    Handler.Lay=LossAt-.001f;
    D.AfterStep(M,0,47.003f);
    TestTrue(TEXT("Gather acknowledges the press before ball release"),D.Showing(47.003f) &&
        D.Key==TEXT("RT+X") && D.Result==TEXT("LAYUP"));
    FInputDisplay Reset=D;
    Reset.BeforeStep(M,0,{},49.f);
    const float Gather=Handler.Lay;
    Handler.Lay=0;
    Reset.AfterStep(M,0,49.f);
    TestTrue(TEXT("A reset after a long gather cannot revive X as ignored"),
        !Reset.Showing(49.f) && Reset.Kind==FInputDisplay::EFeedback::Success);
    Handler.Lay=Gather;
    for (auto& Band:M.T.HandleBands) Band.StartPct=Band.EndPct=100;
    D.BeforeStep(M,0,{},47.976f);
    TestTrue(TEXT("Euro loses the ball at the authored marker"),M.RollHandle(0,Handler.Lay,LossAt));
    D.AfterStep(M,0,47.976f);
    TestTrue(TEXT("Accepted layup resolves as a fumble"),D.Key==TEXT("RT+X") &&
        D.Result==TEXT("FUMBLE") && D.Kind==FInputDisplay::EFeedback::Success);
    D.Sample(State,{ECourtFamily::Xbox},1,0,48.f);
    D.BeforeStep(M,0,{},48.f);
    D.AfterStep(M,0,48.25f);
    TestTrue(TEXT("Fresh press during recovery is genuinely busy"),D.Kind==FInputDisplay::EFeedback::Ignored &&
        D.Result==TEXT("(ignored: busy)"));
    M.Gain(0);
    Handler.Lock=0;
    Handler.Hold=.5f;
    D.Sample(State,{ECourtFamily::Xbox},1,0,116.513f);
    C={};
    C.Turbo=C.Release=true;
    D.BeforeStep(M,0,C,117.545f);
    Handler.Hold=0;
    M.Phase=EPlay::Shot;
    FBlockContact Hit;
    Hit.Player=M.First(1);
    Hit.Point=FVector(Handler.P,2.4);
    Hit.Resolve(M);
    D.AfterStep(M,0,117.545f);
    TestTrue(TEXT("Same-step release and block resolves RT+X"),M.Swat.Active(M) &&
        D.Key==TEXT("RT+X") && D.Result==TEXT("BLOCKED") && D.Kind==FInputDisplay::EFeedback::Success);
    D.Sample(State,{ECourtFamily::Xbox},1,0,118.f);
    D.BeforeStep(M,0,{},118.f);
    D.AfterStep(M,0,118.25f);
    TestTrue(TEXT("Loose-ball press cannot replay a previous block"),D.Kind==FInputDisplay::EFeedback::Ignored);

    FInputDisplay Reactive;
    auto Grant=[&](float Time)
    {
        Reactive.BeforeStep(M,0,{},Time);
        M.Star=0;
        M.SuperPop=true;
        M.SpendSpecial(0,true);
        Reactive.AfterStep(M,0,Time);
    };
    Grant(120);
    TestTrue(TEXT("Automatic grant without a sample never invents a keyboard press"),
        Reactive.Key==TEXT("AUTO") && Reactive.Result.StartsWith(TEXT("ULTIMATE: ")));
    State.Pressed=State.Held=FPadRaw::Bit(EPadButton::LB);
    Reactive.Sample(State,{ECourtFamily::Xbox},1,1,121);
    Grant(121);
    TestEqual(TEXT("Another player's LB cannot claim an automatic grant"),Reactive.Key,FString(TEXT("AUTO")));
    Reactive.Sample(State,{ECourtFamily::Xbox},1,0,122);
    Grant(122);
    TestEqual(TEXT("Early manual fire keeps the pressed glyph"),Reactive.Key,FString(TEXT("LB")));
    TestEqual(TEXT("Left bumper names the action"),Reactive.Result,FString(TEXT("ULT")));
    const float PressAt=Reactive.At;
    M.Pop=0;
    Reactive.BeforeStep(M,0,{},122.75f);
    M.Beat(0,true);
    Reactive.AfterStep(M,1,122.75f);
    TestTrue(TEXT("Spotlight relay finish preserves LB attribution and timestamp across swap"),
        Reactive.Key==TEXT("LB") && Reactive.At==PressAt);
    Reactive.Sample(State,{ECourtFamily::Xbox},1,0,123);
    Reactive.ResetForStage();
    Reactive.BeforeStep(M,0,{},124);
    Reactive.AfterStep(M,0,124);
    TestFalse(TEXT("A new stage cannot inherit an LB timeout"),Reactive.Showing(124));
    Reactive.BeforeStep(M,0,{},125);
    M.SpendSpecial(0,true);
    M.Star=M.First(1);
    M.SpendSpecial(M.Star,true);
    M.SuperPop=true;
    Reactive.AfterStep(M,0,125);
    TestTrue(TEXT("A same-step counter preserves the original automatic Ultimate"),
        Reactive.Key==TEXT("AUTO") && Reactive.Result==(FString(TEXT("ULTIMATE: "))+M.Data[0].UltimateName).ToUpper());
    return true;
}
#endif

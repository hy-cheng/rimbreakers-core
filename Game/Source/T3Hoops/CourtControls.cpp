#include "CourtControls.h"
#include "StickCurve.h"
#include "GameFramework/PlayerController.h"

const FCourtBindings& FCourtBindings::Get(int TeamSize)
{
    auto Load=[](bool Three) {
        auto Keys=[](const TCHAR* Action,int Count) {
            FString Value;
            GConfig->GetString(TEXT("CourtControls"),Action,Value,GInputIni);
            TArray<FString> Names;
            Value.ParseIntoArray(Names,TEXT(","));
            TArray<FKey> Out;
            for (const FString& Name:Names) Out.Emplace(FName(*Name.TrimStartAndEnd()));
            ensureMsgf(Out.Num()>=Count,TEXT("Missing CourtControls binding for %s"),Action);
            Out.SetNum(FMath::Max(Count,Out.Num()));
            return Out;
        };
        auto Button=[&](const TCHAR* Action) {
            const auto K=Keys(Action,2);
            return FButton{K[0],K[1],K.IsValidIndex(2) ? K[2] : FKey()};
        };
        auto Directions=[&](const TCHAR* Action) {
            const auto K=Keys(Action,6);
            return FDirections{K[0],K[1],K[2],K[3],K[4],K[5]};
        };
        FCourtBindings Map;
        Map.Move=Directions(TEXT("Move"));
        Map.Dribble=Directions(TEXT("Dribble"));
        Map.Shoot=Button(TEXT("Shoot"));
        Map.Pass=Button(TEXT("Pass"));
        Map.Jump=Button(TEXT("Jump"));
        Map.Pick=Button(TEXT("Pick"));
        Map.Pause=Button(TEXT("Pause"));
        Map.Modifier=Button(TEXT("Modifier"));
        Map.Turbo=Button(TEXT("Turbo"));
        Map.Screen=Button(TEXT("Screen"));
        Map.Trio=Three;
        Map.Skill=Button(TEXT("Skill"));
        Map.Ultimate=Button(Three ? TEXT("TrioUltimate") : TEXT("Ultimate"));
        return Map;
    };
    static const FCourtBindings ThreeLayout=Load(true), LegacyLayout=Load(false);
    return TeamSize==3 ? ThreeLayout : LegacyLayout;
}

FString FCourtBindings::SigHint(FName Hero,const FCourtGlyphs& Glyphs) const
{
    const auto Slots=SigMoves::Defaults(Hero);
    FString Hint;
    auto Add=[&](SigMoves::EMove Action,const FButton& Button)
    {
        if (Action==SigMoves::EMove::Empty) return;
        if (!Hint.IsEmpty()) Hint+=TEXT("  /  ");
        Hint+=Modifier.Label(Glyphs)+TEXT("+")+Button.Label(Glyphs)+TEXT(" ")+SigMoves::Label(Action);
    };
    Add(Slots.X,Shoot);
    Add(Slots.A,Pass);
    Add(Slots.B,Pick);
    Add(Slots.Y,Jump);
    return Hint;
}

FString FCourtBindings::FButton::Label(const FCourtGlyphs& Glyphs) const
{
    const FKey& K=Glyphs.IsPad() ? Pad : Key;
    if (K==EKeys::Gamepad_FaceButton_Left) return Glyphs.Key(TEXT("X"));
    if (K==EKeys::Gamepad_FaceButton_Bottom) return Glyphs.Key(TEXT("A"));
    if (K==EKeys::Gamepad_FaceButton_Top) return Glyphs.Key(TEXT("Y"));
    if (K==EKeys::Gamepad_FaceButton_Right) return Glyphs.Key(TEXT("B"));
    if (K==EKeys::Gamepad_LeftTrigger) return Glyphs.Key(TEXT("LT"));
    if (K==EKeys::Gamepad_RightTrigger) return Glyphs.Key(TEXT("RT"));
    if (K==EKeys::Gamepad_LeftShoulder) return Glyphs.Key(TEXT("LB"));
    if (K==EKeys::Gamepad_RightShoulder) return Glyphs.Key(TEXT("RB"));
    if (K==EKeys::LeftControl && Alternate==EKeys::RightControl) return TEXT("CTRL");
    if (K==EKeys::LeftShift && Alternate==EKeys::RightShift) return TEXT("SHIFT");
    if (K==EKeys::Gamepad_Special_Right) return Glyphs.Key(TEXT("START"));
    if (K==EKeys::P && Alternate==EKeys::Escape) return TEXT("P / ESC");
    if (K==EKeys::SpaceBar) return TEXT("SPACE");
    return K.GetDisplayName().ToString().ToUpper();
}

FString FCourtBindings::FDirections::Label(const FCourtGlyphs& Glyphs) const
{
    if (Glyphs.IsPad()) return Glyphs.Key(X==EKeys::Gamepad_LeftX ? TEXT("LS") : TEXT("RS"));
    if (Up==EKeys::Up && Left==EKeys::Left && Down==EKeys::Down && Right==EKeys::Right) return TEXT("ARROWS");
    return (Up.ToString()+Left.ToString()+Down.ToString()+Right.ToString()).ToUpper();
}

FCommands FCourtBindings::Buttons(bool Gamepad,FQuery Held,FQuery Pressed,FQuery Released) const
{
    auto Read=[&](const FButton& B,FQuery Query) {
        return Gamepad ? Query(B.Pad) : Query(B.Key) || (B.Alternate.IsValid() && Query(B.Alternate));
    };
    FCommands C;
    C.Turbo=Read(Turbo,Held);
    C.Stance=Read(Modifier,Held);
    C.ShootHeld=Read(Shoot,Held);
    C.Shoot=Read(Shoot,Pressed);
    C.Release=Read(Shoot,Released);
    C.Pass=Read(Pass,Pressed);
    C.Jump=Read(Jump,Pressed);
    C.Post=Read(Jump,Held);
    C.Pick=Read(Pick,Pressed);
    C.Pause=Read(Pause,Pressed);
    C.OopHeld=Read(AlleyModifier(),Held);
    if (Trio)
    {
        if (Gamepad)
        {
            C.ScreenEdge=Read(Screen,Pressed);
            C.OopHeld|=C.ScreenEdge;
        }
        else C.CallScreen=Read(Screen,Pressed);
    }
    else
    {
        C.SkillHeld=Read(Skill,Held);
        C.Special=Read(Skill,Pressed);
        C.SpecialUp=Read(Skill,Released);
    }
    C.Ultimate=Read(Ultimate,Pressed);
    return C;
}

FCommands FCourtBindings::Poll(APlayerController* PC,bool KeyboardOnly,bool& UsingPad) const
{
    auto Held=[PC](const FKey& K) {
        if (K==EKeys::Gamepad_LeftTrigger && PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)>.25f) return true;
        if (K==EKeys::Gamepad_RightTrigger && PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)>.25f) return true;
        return PC->IsInputKeyDown(K);
    };
    auto Pressed=[PC](const FKey& K){ return PC->WasInputKeyJustPressed(K); };
    auto Released=[PC](const FKey& K){ return PC->WasInputKeyJustReleased(K); };
    auto Keys=[&](const FDirections& K) {
        return V2(Held(K.Right)-Held(K.Left),Held(K.Down)-Held(K.Up)).GetSafeNormal();
    };
    auto Stick=[PC](const FDirections& K) {
        const V2 Raw(PC->GetInputAnalogKeyState(K.X),-PC->GetInputAnalogKeyState(K.Y));
        // Radial dead zone (FStickCurve). The value is kept unscaled here; speed applies the curve.
        return Raw.Size()<FStickCurve::Get().DeadZone ? V2::ZeroVector : Raw.GetClampedToMaxSize(1);
    };
    FCommands C=Buttons(false,Held,Pressed,Released);
    C.Move=Keys(Move);
    C.Flick=Keys(Dribble);
    if (KeyboardOnly) return C;
    const FCommands P=Buttons(true,Held,Pressed,Released);
    const V2 Left=Stick(Move), Right=Stick(Dribble);
    auto Active=[](const FCommands& Input) {
        return Input.Turbo || Input.Stance || Input.Shoot || Input.Pass || Input.Jump ||
            Input.Special || Input.ScreenEdge || Input.CallScreen || Input.Ultimate || Input.Pick || Input.Post || Input.Pause;
    };
    if (Active(P) || !Left.IsNearlyZero() || !Right.IsNearlyZero()) UsingPad=true;
    if (Active(C) || !C.Move.IsNearlyZero() || !C.Flick.IsNearlyZero()) UsingPad=false;
    C.Analog=C.Move.IsNearlyZero() && !Left.IsNearlyZero();
    C.Move=(C.Move+Left).GetClampedToMaxSize(1);
    if (C.Flick.IsNearlyZero()) C.Flick=Right;
    C.Turbo|=P.Turbo;
    C.Stance|=P.Stance;
    C.ShootHeld|=P.ShootHeld;
    C.Shoot|=P.Shoot;
    C.Release|=P.Release;
    C.Pass|=P.Pass;
    C.Jump|=P.Jump;
    C.Post|=P.Post;
    C.Pick|=P.Pick;
    C.Pause|=P.Pause;
    C.Special|=P.Special;
    C.SpecialUp|=P.SpecialUp;
    C.SkillHeld|=P.SkillHeld;
    C.CallScreen|=P.CallScreen;
    C.ScreenEdge=P.ScreenEdge;
    C.OopHeld|=P.OopHeld;
    C.Ultimate|=P.Ultimate;
    return C;
}

void FCourtInput::Cancel(const FMatch& M,V2 Right)
{
    *this={};
    Blocked=Right.Size()>=M.T.Spin.Neutral;
}

void FCourtInput::Decode(FMatch& M,int I,FCommands& C,float Dt,bool Keyboard,const FCameraBasis& View)
{
    const V2 Right=C.Flick;
    if (!M.IsPlayer(I) || M.Paused)
    {
        Cancel(M,Right);
        if (M.IsPlayer(I)) M.ReadStick(I,Right,Dt,Keyboard,C);
        C={};
        return;
    }
    // A new carrier inherits the device, not the previous defender's yaw.
    // Track the visible camera through even a delayed turn, without clearing RS.
    if (M.TeamSize==3 && ((M.Phase==EPlay::Inbound && M.PassReceiver==I) ||
        (M.Phase==EPlay::Carry && I==M.Owner && I==M.PossessionReceiver)))
    {
        Anchor={};
        Previous={};
    }
    const bool Defense=M.TeamOf(I)!=M.Team;
    C.Reach=Defense && C.Shoot;
    C.Shoot&=!Defense;
    C.Post&=!Defense;
    C.Pick&=!Defense;
    const bool Handler=M.TeamSize==3 && !Defense && M.Owner==I;
    // A raw shoulder edge can only arm the timer, even on a mixed input sample.
    C.CallScreen&=Handler && !C.ScreenEdge && !C.Pass;
    PendingScreen.Update(M,I,Handler,C,Dt);
    C.SigHeld=!Defense && C.Stance;
    if (Defense && M.LegendaryFrozen()) C.Pass=false;
    C.Stance&=Defense;
    const bool Alley=M.TeamSize==3 ? C.OopHeld : C.Turbo;
    C.Lob=!Defense && C.Pass && (C.Lob || Alley);
    C.PlainLob=C.Lob && !Alley;
    C.Palm=Defense && Right.Size()>=M.T.InputMin;
    if (Defense)
    {
        C.Move=Move(C.Move,View);
        C.Flick={};
        C.Spin=0;
    }
    // Optional advanced right stick on offense; B stays the context move. A flick is a
    // crossover, a flick back the double crossover, a half-circle the spin (SpinGesture).
    else Read(M,I,C,Right,Dt,Keyboard,View);
    Blocked=Right.Size()>=M.T.Spin.Neutral;
}

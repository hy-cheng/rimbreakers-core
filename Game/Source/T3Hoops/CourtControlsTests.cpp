#include "CourtControls.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Scouting.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtActionsTest,"T3.Controls.BothFormats",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCourtActionsTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (int Size:{2,3})
    for (bool Pad:{true,false})
    {
        FMatch M;
        FCourtInput Device;
        auto Reset=[&]() {
            M.Start(0,119,nullptr,180,false,FString(),Size);
            M.Gain(0);
            M.Live=2;
            Device={};
        };
        Reset();
        auto Input=[&](FKey Key,FKey Other=FKey(),bool Edge=true) {
            auto Active=[&](const FKey& K){ return K==Key || (Other.IsValid() && K==Other); };
            auto Up=[](const FKey&){ return false; };
            auto Pressed=[&](const FKey& K){ return Edge && Active(K); };
            FCommands C=FCourtBindings::Get(Size).Buttons(Pad,Active,Pressed,Up);
            Device.Decode(M,M.Selected,C,Dt,!Pad,{});
            return C;
        };
        const FKey JumpKey=Pad ? EKeys::Gamepad_FaceButton_Top : EKeys::Q;
        const FKey ShotKey=Pad ? EKeys::Gamepad_FaceButton_Left : EKeys::SpaceBar;
        const FKey PassKey=Pad ? EKeys::Gamepad_FaceButton_Bottom : EKeys::E;
        const FKey TurboKey=Pad ? EKeys::Gamepad_RightTrigger : EKeys::LeftShift;
        const FKey Modifier=Pad ? EKeys::Gamepad_LeftTrigger : EKeys::RightControl;
        const FKey PickKey=Pad ? EKeys::Gamepad_FaceButton_Right : EKeys::F;
        TestTrue(TEXT("Pause"),Input(Pad ? EKeys::Gamepad_Special_Right : EKeys::P).Pause);
        if (!Pad) TestTrue(TEXT("Escape pauses too"),Input(EKeys::Escape).Pause);
        TestTrue(TEXT("Attack buttons"),Input(ShotKey).Shoot && Input(PassKey).Pass && !Input(PassKey).Lob);
        const auto Reserved=Input(PassKey,Modifier), Oop=Input(PassKey,Pad && Size==3 ? EKeys::Gamepad_RightShoulder : TurboKey);
        TestTrue(TEXT("Modifier preserves all four offensive edges"),
            Reserved.Pass && Reserved.SigHeld && !Reserved.Lob && !Reserved.Stance &&
            Input(ShotKey,Modifier).Shoot && Input(ShotKey,Modifier).SigHeld &&
            Input(PickKey,Modifier).Pick && Input(PickKey,Modifier).SigHeld &&
            Input(JumpKey,Modifier).Jump && Input(JumpKey,Modifier).SigHeld);
        // The optional right stick still dribbles on offense: a held flick reaches the move.
        bool Flicked=false;
        for (int K=0;K<8;++K)
        {
            FCommands Right;
            Right.Flick=K<7 ? V2(1,0) : V2::ZeroVector;
            Device.Decode(M,0,Right,Dt,!Pad,{});
            Flicked|=!Right.Flick.IsNearlyZero() && !Right.Spin;
        }
        TestTrue(TEXT("Stick flick reaches the dribble"),Flicked);
        Device={};
        TestTrue(TEXT("Alley attempt"),Oop.Pass && Oop.Lob && !Oop.PlainLob && Oop.OopHeld);
        const auto Held=Input(JumpKey,FKey(),false);
        TestTrue(TEXT("Hold for post, jump on edge only"),Held.Post && !Held.Jump && !Held.Pick);
        TestTrue(TEXT("Pick edge only"),Input(PickKey).Pick && !Input(PickKey,FKey(),false).Pick);
        for (const auto& Key:{EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,
            EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_Special_Left})
        {
            const auto U=Input(Key);
            TestFalse(TEXT("Unused in play"),U.Jump || U.Post || U.Pick || U.Pass || U.Shoot ||
                U.Reach || U.Turbo || U.Stance || U.Special || U.Ultimate || U.Pause);
        }
        const auto RB=Input(Pad ? EKeys::Gamepad_RightShoulder : EKeys::R);
        const auto LB=Input(Pad ? EKeys::Gamepad_LeftShoulder : EKeys::T);
        TestTrue(TEXT("Format bumper layout"),Size==3 ? (Pad ? LB.Ultimate && RB.ScreenEdge && !RB.CallScreen : RB.Ultimate && LB.CallScreen) : RB.Special && LB.Ultimate);
        // Turn away before the pass, then release both buttons. The original
        // chord and aimed outlet must still determine the actual throw.
        for (bool InRange:{true,false})
        {
            auto Command=Oop;
            M.A[0].P=M.Rim(0)-V2(4.8,3);
            M.A[1].P=M.Rim(0)-V2(InRange ? 4.2 : 1.,0);
            M.A[1].Fuel=M.T.MaxTurbo;
            M.A[1].Velocity={};
            for (int D:M.Opponents(0)) M.A[D].P=M.Rim(1);
            Command.Move=(M.A[1].P-M.A[0].P).GetSafeNormal();
            M.A[0].Face=-Command.Move;
            if (Size==3) M.A[2].P=M.A[0].P-Command.Move*2.;
            if (!TestEqual(TEXT("Alley eligibility"),M.SolveAlleyOop(0,Command.Move).Valid(),InRange)) return false;
            M.OrientForPass(0,Command,Dt);
            for (int Frame=0;Frame<60 && M.A[0].Throw.Left>0;++Frame) M.OrientForPass(0,{},Dt);
            if (!InRange)
                TestTrue(TEXT("Alley input falls back to a pass out of range"),M.Phase==EPlay::Pass && !M.LobFlight &&
                    !M.Alley.Valid() && M.PassReceiver==1);
            else
                TestTrue(TEXT("Alley input launches the aimed outlet"),M.Alley.Valid() && M.Owner==1);
            Reset();
        }
        const V2 In=M.Rim(0).GetSafeNormal();
        M.A[0].P=M.Rim(0)-In*(M.PostRules.RangeM-.5);
        M.A[0].Face=-In;
        M.Act(0,Input(JumpKey),Dt);
        M.Act(0,Input(JumpKey,FKey(),false),Dt);
        TestTrue(TEXT("Held Y / Q backs down in range"),M.A[0].Post.Active && !M.A[0].Air && !M.A[0].Call);
        M.Act(0,{},Dt);
        TestFalse(TEXT("Release leaves the post"),M.A[0].Post.Active);
        M.A[0].P=M.Rim(0)-In*(M.PostRules.RangeM+1.);
        M.Act(0,Input(JumpKey),Dt);
        TestTrue(TEXT("Y / Q jumps away from paint"),M.A[0].Air>0 && !M.A[0].Post.Active);
        Reset();
        M.A[0].P={};
        M.A[1].P={0,3};
        M.Matchups(0);
        M.Act(0,Input(PickKey),Dt);
        TestTrue(TEXT("Handler dribbles without calling a screen"),!M.A[0].Call && M.A[0].CrossAge>0);
        Reset();
        M.Phase=EPlay::Loose;
        M.RimHit=true;
        M.A[0].P=M.Rim(0);
        M.Act(0,Input(JumpKey),Dt);
        TestTrue(TEXT("Jump off rim"),M.A[0].Air>0 && !M.A[0].Call);
        M.Secure(0);
        TestTrue(TEXT("Inside offensive board becomes putback"),M.Put && M.A[0].Finish==EFinish::Putback);

        M.Gain(Size);
        M.Selected=0;
        M.A[Size].P={};
        M.A[0].P={-1,0};
        M.A[0].Face={1,0};
        M.A[0].Mark=Size;
        M.A[1].P={-2,1};
        if (Size==3) M.A[2].P={-1,-4};
        const auto B=Input(PickKey);
        TestFalse(TEXT("No defensive pick"),B.Pick || B.Pass || B.Shoot || B.Reach || B.Jump ||
            B.Post || B.Stance || B.Turbo || B.Special || B.Ultimate || B.Pause);
        TestTrue(TEXT("Defense buttons"),Input(ShotKey).Reach && !Input(ShotKey).Shoot &&
            Input(Modifier).Stance && Input(JumpKey).Jump);
        auto Turbo=Input(TurboKey);
        M.AssistLockdown(0,Turbo,true);
        TestTrue(TEXT("Held turbo engages G5 lockdown"),M.IsLockedDown(0));
        FCommands Hand;
        Hand.Flick={0,-1};
        Device.Decode(M,0,Hand,Dt,!Pad,{});
        TestTrue(TEXT("Hand up, no switch"),Hand.Palm && !Hand.Pass);
        Hand={};
        Device.Decode(M,0,Hand,Dt,!Pad,{});
        TestFalse(TEXT("Right-stick release never switches"),Hand.Palm || Hand.Pass);
        M.Step(Dt,Input(PassKey));
        TestEqual(TEXT("Neutral takes nearest"),M.Selected,1);
        if (Size==3)
        {
            M.Selected=0;
            auto Switch=Input(PassKey);
            Switch.Move={0,-1};
            M.Step(Dt,Switch);
            TestEqual(TEXT("Directed A or E selects farther defender"),M.Selected,2);
        }
    }
    return true;
}
#endif

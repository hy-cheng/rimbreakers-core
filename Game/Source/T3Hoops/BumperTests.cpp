#include "CourtSeats.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioBumperTest,"T3.Trio.Controls.Bumpers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioBumperTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    const FName Names[]={"camille_laurent","val_kovacs","dani_reyes",
        "ji_yeon_park","amara_okafor","mina_takahashi"};
    for (bool Pad:{false,true})
    {
        FMatch M;
        M.Start(-1,119,Names,180,true,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=M.ControlAt=2;
        M.LocalTeams=true;
        for (int I:M.Players()) M.Cpu[I]=false;
        const V2 Hoop=M.Rim(0), In=Hoop.GetSafeNormal();
        M.A[0].P=M.Ball=Hoop-In*7.;
        M.A[0].Face=In;
        for (int J:M.Opponents(0)) M.A[J].P=M.Ball+In*1.2+V2(0,(J-4)*1.4);
        int Calls=0, Fires=0;
        M.OnScreenCall.AddLambda([&](int32 I){ if (I==0) ++Calls; });
        M.OnUltimateActivated.AddLambda([&](int32 I){ if (I==0) ++Fires; });
        FCourtInput Device;
        auto Read=[&](int I,bool Ultimate,bool Edge=true)
        {
            const FKey Key=Pad ? (Ultimate ? EKeys::Gamepad_LeftShoulder : EKeys::Gamepad_RightShoulder)
                               : (Ultimate ? EKeys::R : EKeys::T);
            auto Down=[&](const FKey& K){ return K==Key; };
            auto Press=[&](const FKey& K){ return Edge && Down(K); };
            FCommands C=FCourtBindings::Get().Buttons(Pad,Down,Press,[](const FKey&){return false;});
            Device.Decode(M,I,C,Dt,!Pad,{});
            return C;
        };
        TestFalse(TEXT("Off-ball teammate cannot call"),Read(1,false).CallScreen);
        TestFalse(TEXT("Defense cannot call"),Read(3,false).CallScreen);
        M.Script[0]=Read(0,false);
        if (Pad)
        {
            TestFalse(TEXT("RB press only arms the call"),M.Script[0].CallScreen);
            for (int Frame=1;Frame<=30;++Frame)
            {
                FCommands Released;
                Device.Decode(M,0,Released,Dt,false,{});
                TestEqual(TEXT("RB tap fires at half a second"),Released.CallScreen,Frame==30);
                M.Script[0]=Released;
            }
        }
        TestTrue(TEXT("RB or T calls only"),M.Script[0].CallScreen && !M.Script[0].Ultimate && !M.Script[0].Special);
        M.Step(Dt,{});
        TestTrue(TEXT("Handler requested one screen"),Calls==1 && M.A[0].Call>0 && Fires==0);
        FCourtSeats::ClearPresses(M);
        TestFalse(TEXT("No replay on substep or hold"),M.Script[0].CallScreen || Read(0,false,false).CallScreen);
        M.A[0].Meter=M.ChargeCost(0,true);
        M.Script[0]=Read(0,true);
        TestTrue(TEXT("LB or R requests only Ultimate"),M.Script[0].Ultimate && !M.Script[0].CallScreen && !M.Script[0].Special);
        TestTrue(TEXT("Charged legal shot"),M.CanUltimate(0,{}));
        M.Step(Dt,{});
        TestTrue(TEXT("One Ultimate and no additional call"),Fires==1 && Calls==1);
    }
    const auto& Layout=FCourtBindings::Get(3);
    TestEqual(TEXT("Xbox alley"),Layout.AlleyLabel({ECourtFamily::Xbox}),FString(TEXT("RB + A")));
    TestEqual(TEXT("Sony alley"),Layout.AlleyLabel({ECourtFamily::PlayStation}),FString(TEXT("R1 + \u2715")));
    TestEqual(TEXT("Keyboard alley"),Layout.AlleyLabel({ECourtFamily::Keyboard}),FString(TEXT("SHIFT + E")));
    for (int Delay:{0,12,30,45})
    {
        const FName Lineup[]={"ji_yeon_park","sina_taufa","mina_takahashi","soraia_vance","amara_okafor","tala_dizon"};
        FMatch M;
        M.Start(0,119,Lineup,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=4;
        M.Selected=0;
        for (int I:M.Players())
        {
            auto& P=M.A[I];
            P.Cancel();
            P.Fuel=M.T.MaxTurbo;
            P.P=M.Rim(1);
            P.Velocity={};
        }
        M.A[0].P=M.Ball=M.Rim(0)-V2(3,4);
        M.A[1].P=M.Rim(0)-V2(5,0);
        M.A[2].P=M.Rim(0)-V2(4,-3);
        FCourtInput Device;
        int Calls=0;
        FCommands Throw;
        for (int Frame=0;Frame<=75;++Frame)
        {
            auto Held=[&](const FKey& K){return K==EKeys::Gamepad_RightShoulder ||
                (Frame==Delay && K==EKeys::Gamepad_FaceButton_Bottom);};
            auto Press=[&](const FKey& K){return Held(K) && (K==EKeys::Gamepad_RightShoulder ? Frame==0 : Frame==Delay);};
            auto C=Layout.Buttons(true,Held,Press,[](const FKey&){return false;});
            Device.Decode(M,0,C,Dt,false,{});
            if (C.CallScreen) ++Calls;
            if (Frame==Delay) Throw=C;
        }
        TestEqual(TEXT("Chord cancels pending screen, long hold never repeats"),Calls,Delay>30 ? 1 : 0);
        TestTrue(TEXT("RB+A requests alley without sprint"),Throw.Pass && Throw.Lob && !Throw.PlainLob && !Throw.Turbo && !Throw.CallScreen);
        Throw.Move=(M.A[1].P-M.A[0].P).GetSafeNormal();
        M.A[0].Face=Throw.Move;
        M.Act(0,Throw,Dt);
        TestTrue(TEXT("Screen chord leads the cutter before delivery"),M.A[0].Throw.Cut && M.PassReceiver==1);
        for (int N=0;N<60 && M.A[0].Throw.Left>0;++N) M.Act(0,{},Dt);
        TestTrue(TEXT("Open catch launches alley"),M.Alley.Valid() && M.Owner==1);
    }
    return true;
}
#endif

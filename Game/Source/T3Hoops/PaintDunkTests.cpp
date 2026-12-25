#include "Match.h"
#include "DunkFlight.h"
#include "SeatLobby.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaintDunkTest,"T3.Trio.PaintDunk",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPaintDunkTest::RunTest(const FString&)
{
    const FName Names[]={"sina_taufa","mina_takahashi","ji_yeon_park","amara_okafor","val_kovacs","tala_dizon"};
    FMatch Base;
    Base.Start(0,119,Names,180,false,FString(),3);
    Base.ConfigureQuickMatch();
    Base.Gain(0);
    Base.Live=4;
    Base.Selected=0;
    for (int I:Base.Players())
    {
        Base.A[I].Cancel();
        Base.A[I].P=Base.Rim(1);
        Base.A[I].Fuel=Base.T.MaxTurbo;
    }
    constexpr float Dt=1.f/60;
#if PLATFORM_WINDOWS
    // XInput X plus the trigger bit set by Poll at >63/255.
    constexpr int RT=0x0800, ButtonX=0x4000;
    // b0018 sweep starts outside the dunk circle. Ramp the stick for
    // 170 ms before X, then follow the buffered press across the boundary.
    for (int Angle:{45,0,80})
    for (int Kind=0;Kind<5;++Kind)
    {
        const FName TeamIds[]={Kind==3 ? FName("ishani_menon") : FName("sina_taufa"),
            "mina_takahashi","ji_yeon_park","amara_okafor","freya_lindqvist","dani_reyes"};
        FMatch M;
        M.Start(0,73,TeamIds,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Selected=0;
        M.Live=4;
        const V2 Dir=V2(1,0).GetRotated(-Angle);
        for (int I:M.Players())
        {
            M.A[I].Cancel();
            M.A[I].P=M.A[I].Prev=M.Rim(1);
            M.A[I].Fuel=M.T.MaxTurbo;
        }
        auto& H=M.A[0];
        H.P=H.Prev=M.Ball=M.Rim(0)-Dir*4.7;
        if (Kind==1 || Kind==2 || Kind==4)
        {
            M.Data[0].Finish=Kind==2 ? 64 : 65;
            M.Data[0].Power=60;
            H.ForwardRig=Kind==2;
            if (Kind==4) H.Fuel=M.T.DunkCost*.5f;
            H.P=M.Rim(0)-Dir*3.4;
            FCommands Edge;
            Edge.Move=Dir;
            Edge.Turbo=Edge.Shoot=true;
            TestTrue(TEXT("Open before speed builds"),M.Choose(0,Edge)==(Kind==4 ? EFinish::Auto : EFinish::Power));
            H.P=M.Ball;
        }
        FSeatLobby Pad;
        Pad.Reset(3);
        Pad.Devices[1].Connected=true;
        Pad.Move(1,-1);
        bool Buffered=false;
        for (int F=0;F<110 && M.Phase==EPlay::Carry && !H.Lay;++F)
        {
            auto& Input=Pad.Devices[1].Input;
            Input=FSeatLobby::XboxButtons(FCourtBindings::Get(3),RT|(F>=21 ? ButtonX : 0),
                F==0 ? RT : F==21 ? ButtonX : 0,0);
            Input.Move=Dir*(F<11 ? 0. : F<13 ? .28 : F<16 ? .67 : 1.);
            Pad.Route(M,Dt);
            for (int I:M.Players()) M.Cpu[I]=false;
            M.Step(Dt,{});
            Buffered|=H.RimPress>0;
            FCourtSeats::ClearPresses(M);
        }
        const bool Rose=M.Phase==EPlay::Dunk && !H.Lay && !M.Scoop;
        UE_LOG(LogTemp,Display,TEXT("OPEN_RTX angle=%d kind=%d finish=%d forward=%d buffered=%d dunk=%d lay=%d"),
            Angle,Kind,int(M.Data[0].Finish),int(H.ForwardRig),int(Buffered),int(Rose),int(H.Lay>0));
        TestTrue(TEXT("Open drive respects eligibility"),Buffered && (Kind==3 ? H.Lay>0 && !Rose : Rose));
    }
    for (bool Traffic:{false,true})
    for (int Hold:{2,40})
    for (int Rating:{65,90})
    {
        auto M=Base;
        FSeatLobby Seats;
        Seats.Reset(3);
        Seats.Devices[1].Connected=true;
        Seats.Move(1,-1);
        M.A[0].P=M.Ball=M.Rim(0)-V2(3.45,0);
        M.A[0].Face=V2(1,0);
        if (Traffic) M.A[3].P=M.Rim(0)-V2(1.45,.2);
        if (Rating==65) M.Data[0].Finish=M.Data[0].Power=65;
        bool Lay=false, Launched=false;
        for (int Frame=0;Frame<45;++Frame)
        {
            auto& Input=Seats.Devices[1].Input;
            Input=FSeatLobby::XboxButtons(FCourtBindings::Get(3),
                RT|(Frame>=1 && Frame<=Hold ? ButtonX : 0),
                Frame==0 ? RT : Frame==1 ? ButtonX : 0,Frame==Hold+1 ? ButtonX : 0);
            Input.Move=V2(1,0);
            Seats.Route(M,Dt);
            for (int I:M.Players()) M.Cpu[I]=false;
            const auto& C=M.Script[0];
            if (Frame==1) TestTrue(TEXT("RT reaches X press"),C.Shoot && C.Turbo && C.ShootHeld);
            if (Frame==2) TestTrue(TEXT("Held X has no second edge"),C.ShootHeld && !C.Shoot && C.Turbo);
            if (Frame==Hold+1) TestTrue(TEXT("X release retains RT"),C.Release && C.Turbo);
            M.Step(Dt,{});
            FCourtSeats::ClearPresses(M);
            Lay|=M.A[0].Lay>0 || M.Scoop;
            Launched|=M.Phase==EPlay::Dunk && M.A[0].Finish==EFinish::Power;
            if (M.Phase!=EPlay::Carry && Frame>=Hold+1) break;
        }
        UE_LOG(LogTemp,Display,TEXT("SINA_RTX traffic=%d hold=%d finish=%d power=%d lay=%d"),
            int(Traffic),Hold,Rating,int(Launched),int(Lay));
        TestTrue(TEXT("Xbox RT+X respects help before speed builds"),Traffic ? Lay && !Launched : !Lay && Launched);
    }
#endif
    for (FName Hero:{FName("sina_taufa"),FName("val_kovacs"),FName("luana_ferraz"),FName("tala_dizon"),FName("james")})
    {
        const FName Roster[]={Hero,"mina_takahashi","ji_yeon_park","amara_okafor","freya_lindqvist","dani_reyes"};
        FMatch Start;
        Start.Start(0,119,Roster,180,false,FString(),3);
        Start.ConfigureQuickMatch();
        Start.Gain(0);
        Start.Live=4;
        Start.Selected=0;
        for (int I:Start.Players())
        {
            Start.A[I].Cancel();
            Start.A[I].P=Start.Rim(1);
            Start.A[I].Fuel=Start.T.MaxTurbo;
        }
        auto Drive=[&](int Seed,float Offset,float Speed,float Fuel,bool Set)
        {
            auto M=Start;
            M.LayRolls.Initialize(Seed);
            auto& H=M.A[0];
            H.P=M.Ball=M.Rim(0)-V2(2.6,0);
            H.Velocity=V2(Speed,0);
            auto& D=M.A[3];
            // Keep the wall at the same separation after the moving gather.
            D.P=H.P+V2(1.05+Speed*M.T.ReadTime,Offset);
            D.Face=V2(-1,0);
            D.Brace=Set;
            D.Plant=Set ? M.T.PlantTime : 0;
            D.Fuel=Fuel;
            // Isolate late help arriving after the initial drive decision.
            // The new lane read can already choose a lay before this point.
            H.Finish=EFinish::Power;
            H.PressD=2.6f;
            H.RunIn=H.Velocity;
            H.P+=H.RunIn*M.T.ReadTime;
            M.CommitGather(0);
            if (H.Finish==EFinish::Power) return 0;
            if (H.Finish==EFinish::Lay && H.Fuel==Start.T.MaxTurbo) return 1;
            return -1;
        };
        TestEqual(TEXT("Open drive"),Drive(119,4,1,Start.T.MaxTurbo,false),0);
        TestEqual(TEXT("Help still moving"),Drive(119,0,1,Start.T.MaxTurbo,false),0);
        TestEqual(TEXT("Outside shoulder"),Drive(119,1,1,Start.T.MaxTurbo,true),0);
        int Wall=0, Fast=0, Spent=0, Invalid=0;
        FRandomStream Seeds(119);
        for (int K=0;K<128;++K)
        {
            const int Seed=Seeds.RandHelper(MAX_int32);
            const int Slow=Drive(Seed,0,.4f,Start.T.MaxTurbo,true);
            const int Run=Drive(Seed,0,3.f,Start.T.MaxTurbo,true);
            const int Tired=Drive(Seed,0,.4f,0,true);
            Invalid+=Slow<0 || Run<0 || Tired<0;
            Wall+=Slow;
            Fast+=Run;
            Spent+=Tired;
        }
        UE_LOG(LogTemp,Display,TEXT("PAINT_WALL hero=%s attempts=128 forced=%d running=%d tiredDefender=%d invalid=%d"),
            *Hero.ToString(),Wall,Fast,Spent,Invalid);
        TestEqual(TEXT("All resolve to a dunk or a no-cost lay"),Invalid,0);
        if (Hero=="james") TestTrue(TEXT("James always dunks"),!Wall && !Fast && !Spent);
        else TestTrue(TEXT("Set help changes a share of finishes"),Wall>=24 && Wall<=106 && Fast>0 && Fast<Wall && Spent<Wall);
    }
    for (int Mode=0;Mode<5;++Mode)
    {
        auto M=Base;
        auto& H=M.A[0];
        const bool Catch=Mode==1, Traffic=Mode>=2, Turbo=Mode==2 || Mode==3;
        H.P=M.Ball=M.Rim(0)-V2(Catch ? 1.5 : 3.4,0);
        H.Velocity=V2(Catch ? 0. : .45,0);
        if (Traffic) M.A[3].P=M.Rim(0)-V2(1.,0);
        if (Mode==3) H.Fuel=0;
        FCommands X;
        X.Shoot=true;
        X.Turbo=Turbo;
        X.Move=Catch ? V2::ZeroVector : V2(1,0);
        if (Catch)
        {
            M.Passer=1;
            M.PassReceiver=0;
            X.ShootHeld=true;
            TestTrue(TEXT("Standing catch"),M.StartCatchFinish(0,&X,Dt));
        }
        else M.Act(0,X,Dt);
        for (int K=0;K<30 && M.Phase==EPlay::Carry && !H.Lay;++K) M.Act(0,{},Dt);
        UE_LOG(LogTemp,Display,TEXT("SINA_PAINT mode=%d dunk=%d power=%d range=%.3f"),
            Mode,int(M.Phase==EPlay::Dunk),int(H.Finish==EFinish::Power),M.Distance);
        if (Traffic)
            TestTrue(TEXT("Slow crowded approach uses a lay"),H.Lay>0 && H.Finish==EFinish::Lay);
        else
            TestTrue(TEXT("Open catch powers up and breakaway still dunks"),M.Phase==EPlay::Dunk && !H.Lay &&
                H.Finish==(Catch ? EFinish::Power : EFinish::Auto) && M.InsideDunkArc(M.Origin) &&
                DunkFlight::Path(M).Top()<=DunkFlight::DunkCeilingM);
    }
    FCommands X;
    X.Shoot=true;
    for (int Power:{64,90})
    {
        auto M=Base;
        auto& H=M.A[0];
        M.Data[0].Power=Power;
        M.Data[0].Finish=Power==64 ? 92 : 68;
        H.P=M.Rim(0)-V2(1.5,0);
        H.Velocity={};
        TestTrue(TEXT("Open strong finisher powers up from rest"),M.Choose(0,X)==EFinish::Power);
        H.Fuel=0;
        TestTrue(TEXT("No unpaid power dunk"),M.Choose(0,X)==EFinish::Auto);
        H.Fuel=M.T.MaxTurbo;
        M.A[3].P=H.P+V2(.85,0);
        M.Data[3].Block=M.Data[3].Power=80;
        H.Velocity=V2(M.T.DriveSpeed*1.5,0);
        TestTrue(TEXT("Power edge matters in traffic"),M.Choose(0,X)==(Power==64 ? EFinish::Lay : EFinish::Auto));
    }
    Base.A[0].P=Base.Rim(0)-V2(3.5,0);
    Base.Data[0].Finish=70;
    Base.Data[0].Power=80;
    TestTrue(TEXT("Power alone qualifies"),Base.Choose(0,X)==EFinish::Auto);
    Base.Data[0].Finish=80;
    Base.Data[0].Power=40;
    TestTrue(TEXT("Finish alone qualifies"),Base.Choose(0,X)==EFinish::Auto);
    Base.A[0].P=Base.Rim(0)-V2(3.55,0);
    TestFalse(TEXT("No extended standing range"),Base.PaintDunk(0,X));
    Base.A[0].P=Base.Rim(0)-V2(1,0);
    Base.A[0].ForwardRig=false;
    Base.Data[0].Finish=64;
    Base.Data[0].Power=90;
    X.Turbo=true;
    X.Move=V2(1,0);
    TestTrue(TEXT("Low Finish guard still lays up"),Base.Choose(0,X)==EFinish::Lay);
    return true;
}
#endif

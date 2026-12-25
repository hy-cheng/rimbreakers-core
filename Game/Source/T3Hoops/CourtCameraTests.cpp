#include "CourtCamera.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "SeatLobby.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBehindPlayInputTest,"T3.Camera.FlipInput",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBehindPlayInputTest::RunTest(const FString&)
{
    FCourtCamera Camera;
    Camera.Load();
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    Camera.Advance(M,0);
    const V2 Up(0,-1);
    FCourtSticks Held,Idle;
    TestTrue(TEXT("Broadcast W"),Idle.Move(Up,FCameraBasis{}).Equals(Up));
    Idle.Move({},Camera.Basis);
    TestTrue(TEXT("Behind the Play W"),Held.Move(Up,Camera.Basis).Equals({1,0}));
    M.Gain(2);
    M.Ball={0,0};
    for (int I=0;I<100;++I)
    {
        Camera.Advance(M,1./60);
        TestTrue(TEXT("Held through swing and settlement"),Held.Move(Up,Camera.Basis).Equals({1,0}));
        TestTrue(TEXT("Fresh mid-swing press"),Idle.Move(Up,Camera.Basis).Equals(Camera.Basis.World(Up)));
        Idle.Move({},Camera.Basis);
    }
    TestTrue(TEXT("First press after idle flip faces new basket"),Idle.Move(Up,Camera.Basis).Equals({-1,0}));
    TestTrue(TEXT("Small deflection retains basis"),Held.Move(Up.GetRotated(40),Camera.Basis).Equals(V2(1,0).GetRotated(40)));
    TestTrue(TEXT("Cumulative change takes new basis"),Held.Move(Up.GetRotated(50),Camera.Basis).Equals(V2(-1,0).GetRotated(50)));
    Held.Move({},Camera.Basis);
    TestTrue(TEXT("Neutral releases hold"),Held.Move(Up,Camera.Basis).Equals({-1,0}));
    Camera.Basis.bHoldInputBasisThroughFlip=false;
    Camera.Basis.Yaw=0;
    TestTrue(TEXT("Disabled hold tracks yaw"),Held.Move(Up,Camera.Basis).Equals({1,0}));
    FSeatLobby Lobby;
    Lobby.Devices[1].Connected=true;
    Lobby.Move(1,1);
    auto& Input=Lobby.Devices[1].Input;
    Input.Move=Up;
    Input.Pass=Input.Lob=true;
    Lobby.Route(M,.02f,Camera.Basis);
    TestTrue(TEXT("Local lob aim"),M.Script[2].Move.Equals({1,0}) && M.Script[2].Lob);
    Input={};
    Input.Flick=Up;
    Lobby.Route(M,.02f,Camera.Basis);
    Input.Flick={};
    Lobby.Route(M,.02f,Camera.Basis);
    TestTrue(TEXT("Flick uses screen direction (optional right stick)"),M.Script[2].Flick.Equals({1,0}));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBehindPlayFramingTest,"T3.Camera.BehindPlayFraming",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBehindPlayFramingTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    FCourtCamera Camera;
    Camera.Load();
    Camera.Advance(M,0);
    M.Gain(2);
    M.Ball={0,0};
    Camera.Advance(M,.1);
    M.Gain(0);
    Camera.Advance(M,.25);
    TestEqual(TEXT("Quick turnover cancelled"),Camera.Facing,0);
    M.Restart(1);
    TArray<FVector> Inbound={FVector(M.Ball,0),FVector(M.Ball,2)};
    Camera.Frame(M,0,16./9.,Inbound);
    const FVector Light(15.45,0,5.5);
    const FVector Axis=FRotator(-Camera.Pitch,Camera.Basis.Yaw,0).Vector();
    TestTrue(TEXT("Finals end lights clear of inbound view"),((Light-Camera.Eye)|Axis)<Camera.ClipPlane(Inbound));
    M.Gain(0);
    M.A[0].P={0,6};
    TArray<FVector> Wing={FVector(0,6,0)};
    Camera.Frame(M,0,16./9.,Wing);
    TestTrue(TEXT("Fixed rail setback"),FMath::IsNearlyEqual(Camera.Eye.X,-double(Camera.SetbackM)));
    TestTrue(TEXT("Wing does not change heading"),Camera.Basis.Yaw==0);
    TestTrue(TEXT("Reference lateral offset"),FMath::IsNearlyEqual(Camera.Eye.Y,6.*Camera.Lateral));
    M.Restart(1,false,true);
    Camera.Advance(M,Camera.ConfirmS);
    TestTrue(TEXT("Inbound triggers swing"),Camera.Progress<1);
    M.Gain(0);
    Camera.Advance(M,Camera.FlipS);
    TestEqual(TEXT("Finish committed swing"),Camera.Facing,1);
    Camera.Advance(M,.25);
    TestEqual(TEXT("Hysteresis at end"),Camera.Facing,1);
    for (int Team:{0,1})
    for (double Aspect:{4./3.,16./9.,21./9.})
    {
        M.Gain(Team*2);
        if (Aspect==16./9.)
        {
            // Just across midcourt, with the opponent guarding straight ahead.
            M.A[M.Owner].P=V2(Team ? -1.5 : 1.5,0);
            TArray<FVector> Handler={FVector(M.A[M.Owner].P,0),FVector(M.A[M.Owner].P,2)};
            Camera.Frame(M,0,Aspect,Handler);
            auto ScreenY=[&](FVector World)
            {
                const FVector Local=FRotator(-Camera.Pitch,Camera.Basis.Yaw,0).UnrotateVector(World-Camera.Eye);
                return .5-.5*Aspect*Local.Z/(Local.X*FMath::Tan(FMath::DegreesToRadians(Camera.FovDeg*.5)));
            };
            TestTrue(TEXT("Lower centre at half court"),FMath::IsWithinInclusive(ScreenY(Handler[0]),.68,.81));
            TestTrue(TEXT("Rim near upper quarter"),FMath::IsWithinInclusive(ScreenY(FVector(M.Rim(Team),M.T.RimHeight)),.15,.29));
        }
        M.Phase=EPlay::Dunk;
        M.A[M.Owner].P=M.Rim(Team);
        TArray<FVector> Points={FVector(M.Rim(Team),M.T.RimHeight+2.5),FVector(M.Rim(Team),0)};
        Camera.Frame(M,0,Aspect,Points);
        TestTrue(TEXT("No intrusion under centre board on close finish"),Camera.Eye.Size2D()>=Camera.RailMinM-UE_SMALL_NUMBER);
        Points.Add(FVector(M.Rim(Team),M.T.RimHeight+1.));
        Camera.Frame(M,0,Aspect,Points);
        for (const FVector& P:Points)
        {
            const FVector Local=FRotator(-Camera.Pitch,Camera.Basis.Yaw,0).UnrotateVector(P-Camera.Eye);
            const double Half=Local.X*FMath::Tan(FMath::DegreesToRadians(Camera.FovDeg*.5));
            TestTrue(TEXT("Clear of near plane"),Local.X>Camera.ClipPlane(Points)+1);
            TestTrue(TEXT("Apex and glass in view"),FMath::Abs(Local.Y)<Half && FMath::Abs(Local.Z)<Half/Aspect);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBehindPlayOrbitTest,"T3.Camera.HorizontalOrbit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBehindPlayOrbitTest::RunTest(const FString&)
{
    for (int End:{0,1})
    for (double Wing:{-3.,3.})
    {
        FCourtCamera Camera;
        Camera.Load(3);
        const V2 Handler(End ? 10. : -10.,Wing);
        const V2 Pivot(Handler.X,Camera.Lateral*Wing);
        TArray<FVector> Points={FVector(Handler,0),FVector(Handler,2)};
        auto Step=[&](int Team,double Dt,bool Shot)
        {
            Camera.FramePlay(Team,true,false,false,Shot,Handler,10.5,3.05,Dt,16./9.,Points);
        };
        Step(1-End,0,false);
        const double Start=Camera.Basis.Yaw, Height=Camera.Eye.Z, Pitch=Camera.Pitch;
        const double Sign=(Wing>0 ? 1. : -1.)*(End ? 1. : -1.);
        const double Dt=1./120;
        double PeakOffset=0;
        for (int I=0;I<360;++I)
        {
            const double Last=Camera.Basis.Yaw;
            const FVector Previous=Camera.Eye;
            // Trigger the normal shot headroom adjustment during the arc.
            const bool Shot=Camera.Progress<1;
            if (Shot) Points[1].Z=7;
            Step(End,Dt,Shot);
            if (Camera.Facing!=End) continue;
            const double Delta=(Camera.Basis.Yaw-Last)*Sign;
            PeakOffset=FMath::Max(PeakOffset,(Pivot.Y-Camera.Eye.Y)*FMath::Sign(Wing));
            TestTrue(TEXT("Fixed orbit height"),FMath::Abs(Camera.Eye.Z-Height)<=.02*Height);
            TestTrue(TEXT("Fixed orbit pitch"),FMath::Abs(Camera.Pitch-Pitch)<=1);
            TestTrue(TEXT("Monotonic yaw, no wrap or cut"),Delta>=0 && Delta<3);
            TestTrue(TEXT("Never passes through pivot"),(V2(Camera.Eye)-Pivot).Size()>9);
            if (Last==Start || Camera.Progress>=1)
                TestTrue(TEXT("Ease at either rail"),Delta<.1 && (Camera.Eye-Previous).Size()<.03);
            if (Camera.Progress>=1) break;
        }
        TestTrue(TEXT("Sweeps opposite the handler"),PeakOffset>10);
        TestTrue(TEXT("Completes half circle"),FMath::IsNearlyEqual((Camera.Basis.Yaw-Start)*Sign,180.));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBehindPlaySixTest,"T3.Camera.SixPlayers",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBehindPlaySixTest::RunTest(const FString&)
{
    TestTrue(TEXT("Pairs default to Broadcast"),FCourtCamera::DefaultMode(2)==ECourtCameraMode::Broadcast);
    TestTrue(TEXT("Triples default to Behind the Play"),FCourtCamera::DefaultMode(3)==ECourtCameraMode::BehindPlay);
    TestTrue(TEXT("Independent saved choices"),FCString::Strcmp(
        FCourtCamera::ConfigKey(2),FCourtCamera::ConfigKey(3))!=0);

    // Two wings per side, a trailing defender, rotating handlers (including
    // slot five) and a finish 2.5 m above the rim. Exercise 22 changes of end.
    FMatch M;
    M.TeamSize=3;
    FCourtCamera Camera;
    Camera.Load(M.TeamSize);
    FCourtSticks Held;
    int Tracked=0,Swings=0,Reversals=0;
    constexpr int Hz=60, Samples=180*Hz;
    constexpr double Aspect=16./9.;
    // Test the complete floor dial, a nearby defender, the ball glow and
    // the attacking rim in both directions on the tighter 16:9 rail.
    float Configured=0;
    TestTrue(TEXT("3v3 boom configured"),GConfig->GetFloat(TEXT("BehindPlay"),TEXT("Setback3M"),Configured,GGameIni));
    TestEqual(TEXT("3v3 uses its configured boom"),Camera.SetbackM,Configured);
    for (int Team:{0,1})
    for (double X:{-2.,2.4})
    {
        const double Sign=Team ? -1. : 1.;
        const V2 Ground(Sign*X,4.);
        Camera.FramePlay(Team,false,false,false,false,Ground,10.5,3.05,0,Aspect,{});
        TestTrue(TEXT("Rail follows handler at boom distance"),
            FMath::IsNearlyEqual((Ground.X-Camera.Eye.X)*Sign,double(Configured)));
        auto Visible=[&](FVector World,double Margin=0.)
        {
            const FVector Local=FRotator(-Camera.Pitch,Camera.Basis.Yaw,0).UnrotateVector(World-Camera.Eye);
            const double Width=Local.X*FMath::Tan(FMath::DegreesToRadians(Camera.FovDeg*.5));
            return FMath::Abs(Local.Y)+Margin<Width && FMath::Abs(Local.Z)+Margin<Width/Aspect;
        };
        TestTrue(TEXT("Attacking basket"),Visible(FVector(Sign*10.5,0,3.05),.3));
        TestTrue(TEXT("Ball and halo"),Visible(FVector(Ground,2.6),.4));
        for (V2 Feet:{Ground,Ground+V2(-Sign,1.)})
        {
            TestTrue(TEXT("Crown and arrow clearance"),Visible(FVector(Feet,2.2),.65));
            for (double Dx:{-.85,.85})
            for (double Dy:{-.85,.85})
                TestTrue(TEXT("Floor ring"),Visible(FVector(Feet+V2(Dx,Dy),0)));
        }
    }
    Camera.Load(M.TeamSize);
    for (int K=0;K<Samples;++K)
    {
        const int Trip=K/(8*Hz);
        const double T=double(K%(8*Hz))/Hz;
        M.Team=Trip%2;
        M.Owner=M.First(M.Team)+Trip%3;
        const double Attack=M.Team ? -1. : 1.;
        const double X=Attack*FMath::Lerp(-10.5,10.5,FMath::SmoothStep(.6,6.8,T));
        M.Phase=T<.65 ? EPlay::Inbound : T>6.8 ? EPlay::Dunk : EPlay::Carry;
        TArray<FVector,TInlineAllocator<2>> Points;
        for (int I:M.Players())
        {
            const bool Handler=I==M.Owner;
            const double Lane=Handler ? 2.5*FMath::Sin(T) : (I%2 ? 6.5 : -6.5);
            const double Lead=Handler ? 0 : (I%3-1)*5.;
            M.A[I].P={FMath::Clamp(X+Lead,-11.5,11.5),Lane};
            if (!Handler) continue;
            Points.Add(FVector(M.A[I].P,0));
            Points.Add(FVector(M.A[I].P,Handler && M.Phase==EPlay::Dunk ?
                2.2+3.35*FMath::Sin((T-6.8)*PI/1.2) : 2.2));
        }
        M.Ball=M.A[M.Owner].P;
        const int OldEnd=Camera.Facing;
        Camera.Frame(M,K ? 1./Hz : 0,Aspect,Points);
        if (OldEnd!=INDEX_NONE && Camera.Facing!=OldEnd) ++Swings;
        if (!Held.Move({0,-1},Camera.Basis).Equals({1,0})) ++Reversals;
        const FRotator Lens(-Camera.Pitch,Camera.Basis.Yaw,0);
        const double NearM=Camera.ClipPlane(Points);
        bool On=Points.Num()==2;
        for (const FVector& P:Points)
        {
            const FVector Projected=Lens.UnrotateVector(P-Camera.Eye);
            const double Width=Projected.X*FMath::Tan(FMath::DegreesToRadians(Camera.FovDeg*.5));
            On&=Projected.X>NearM && FMath::Abs(Projected.Y)<Width && FMath::Abs(Projected.Z)<Width/Aspect;
        }
        if (Camera.Progress>=1 && (FMath::Abs(Camera.Eye.X)>Camera.RailMaxM+UE_SMALL_NUMBER ||
            FMath::Abs(Camera.Eye.Y)>Camera.Lateral*2.51+UE_SMALL_NUMBER))
            return false;
        Tracked+=On;
    }
    AddInfo(FString::Printf(TEXT("COURTVIEW six-player trajectories tracked=%d frames=%d swings=%d reversals=%d"),
        Tracked,Samples,Swings,Reversals));
    TestEqual(TEXT("Exactly one swing per change"),Swings,22);
    TestEqual(TEXT("No held reversals"),Reversals,0);
    TestEqual(TEXT("Handler and apex including entire swing"),Tracked,Samples);
    return true;
}
#endif

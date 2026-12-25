#include "Match.h"
#include "SeatLobby.h"
#include "CompactHUD.h"
#include "InputDisplay.h"
#include "CourtControls.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCutLobTest,"T3.Trio.CutLob",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCutLobTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    const FName Lineup[]={"ji_yeon_park","sina_taufa","mina_takahashi","soraia_vance","amara_okafor","tala_dizon"};
    FMatch Base;
    Base.Start(0,119,Lineup,180,false,FString(),3);
    Base.ConfigureQuickMatch();
    Base.Gain(0);
    Base.Live=4;
    Base.Selected=0;
    for (int I:Base.Players())
    {
        auto& P=Base.A[I];
        P.Cancel();
        P.Fuel=Base.T.MaxTurbo;
        P.P=Base.Rim(1);
        P.Velocity={};
    }
    Base.A[0].P=Base.Ball=Base.Rim(0)-V2(3,4);
    Base.A[1].P=Base.Rim(0)-V2(5,0);
    Base.A[2].P=Base.Rim(0)-V2(4,-3);
    auto Press=[&](FMatch& M,int Target)
    {
        auto Held=[](const FKey& K){return K==EKeys::Gamepad_RightShoulder || K==EKeys::Gamepad_FaceButton_Bottom;};
        auto C=FCourtBindings::Get().Buttons(true,Held,Held,[](const FKey&){return false;});
        C.Move=(M.A[Target].P-M.A[0].P).GetSafeNormal();
        FCourtInput Pad;
        Pad.Decode(M,0,C,Dt,false,{});
        TestTrue(TEXT("RB+A edge"),C.Pass && C.OopHeld && !C.CallScreen && !C.Turbo && C.Lob && !C.PlainLob);
        const double From=V2::Distance(M.A[Target].P,M.Rim(0));
        M.Act(0,C,Dt);
        TestTrue(TEXT("Cut precedes release"),M.Phase==EPlay::Carry && M.Owner==0 &&
            M.A[0].Throw.Cut && M.PassReceiver==Target && V2::Distance(M.A[Target].P,M.Rim(0))<From);
        for (int K=0;K<60 && M.A[0].Throw.Left>0;++K) M.Act(0,{},Dt);
        TestTrue(TEXT("Released once to original target"),M.PassReceiver==Target && M.LobFlight && M.Phase!=EPlay::Carry);
    };
    for (const V2 From:{V2(4,4),V2(5.8,0),V2(.5,-5.6)})
    {
        auto M=Base;
        const V2 Rim=M.Rim(0);
        M.A[0].P=M.Ball=Rim-From;
        M.A[1].P=Rim-From.GetRotated(From.Y<0 ? 40 : -25).GetSafeNormal()*4.2;
        const auto Plan=M.SolveAlleyOop(0,{},1,true);
        if (!TestTrue(TEXT("Rim feed planned"),Plan.Valid() && Plan.RimFeed())) return false;
        M.LaunchAlleyOop(0,1,Plan);
        M.Alley.Chance=1;
        M.AlleyProbe=EAlleyProbe::Running;
        const float Seconds=Plan.ToCatch();
        double Peak=0, Step=0;
        V2 Last=M.A[1].P;
        for (int K=1;K<=120;++K)
        {
            M.Travel(Seconds/120);
            Step=FMath::Max(Step,V2::Distance(Last,M.A[1].P));
            Last=M.A[1].P;
            Peak=FMath::Max(Peak,double(M.Z));
            if (!FVector(M.Ball,M.Z).Equals(Plan.Projectile(K/120.),.001))
                { AddError(TEXT("Live ball left the parabola")); break; }
        }
        const double Gap=FVector::Dist(FVector(M.Ball,M.Z),Plan.Reach(M.Elapsed));
        const double Side=V2::Distance(M.Ball,Rim);
        TestTrue(TEXT("Rim-side handoff"),Seconds>=.549f && Seconds<=.851f && M.AlleyCaught &&
            Gap<.002 && Side>=.55 && Side<=.85 && M.Z>=3.1 && M.Z<=3.35 && Peak>=3.6 && Peak<=4 && Step<.12);
        const double CatchZ=M.Z;
        for (int K=1;K<=60;++K)
        {
            M.Travel((M.Duration-Plan.Apex)/60);
            Step=FMath::Max(Step,V2::Distance(Last,M.A[1].P));
            Last=M.A[1].P;
        }
        const double End=FVector::Dist(FVector(M.Ball,M.Z),FVector(Rim,M.T.RimHeight));
        UE_LOG(LogTemp,Display,TEXT("RIM_FEED from=%.1f,%.1f time=%.4f peak=%.4f side=%.4f height=%.4f gap=%.6f step=%.4f rim=%.6f"),
            From.X,From.Y,Seconds,Peak,Side,CatchZ,Gap,Step,End);
        TestTrue(TEXT("Continuous to cylinder"),End<.002 && Step<.12);
    }
    for (bool Reverse:{false,true})
    {
        auto M=Base;
        M.A[0].Face=(M.A[1].P-M.Ball).GetSafeNormal()*(Reverse ? -1. : 1.);
        Press(M,1);
        TestTrue(TEXT("Stationary cutter launches"),M.Alley.Valid() && M.Phase==EPlay::Dunk && M.Owner==1);
    }
    {
        auto M=Base;
        M.Data[0].Handle=25;
        auto& D=M.A[3];
        D.P=D.Prev=Base.Rim(0)-V2(3.35,1.3);
        D.Face=(Base.Ball-D.P).GetSafeNormal();
        Press(M,1);
        TestTrue(TEXT("Weak throw loses height"),M.Underthrown);
        for (int K=0;K<120 && M.Phase==EPlay::Pass;++K) M.Travel(Dt);
        TestTrue(TEXT("Covered delivery picked or tipped"),M.Owner==3 || (M.Phase==EPlay::Loose && M.A[3].PassHandS>0));
    }
    {
        auto M=Base;
        Press(M,2);
        TestTrue(TEXT("Low Finish still gets lob"),M.Phase==EPlay::Pass && M.LayLob);
        for (int K=0;K<120 && M.Phase==EPlay::Pass;++K) M.Travel(Dt);
        TestTrue(TEXT("Guard meets the same rim feed"),M.A[2].LobLay &&
            FVector(M.Ball,M.Z).Equals(M.LayFeed.Catch,.001) && M.A[2].Lay>M.MoveTiming(M.A[2].MoveClip).LaneOpenS);
        TestTrue(TEXT("Guard gathers the lob into a layup"),M.Owner==2 && M.A[2].Lay>0 && !M.MissedLob);
    }
#if PLATFORM_WINDOWS
    // Use the same XInput mask, seat, edge clearing and match tick as live play.
    constexpr int RB=0x0200, ButtonA=0x1000;
    for (int Target:{1,2})
    for (int Delay:{0,9,12,21})
    {
        auto M=Base;
        FSeatLobby Seats;
        Seats.Reset(3);
        Seats.Devices[1].Connected=true;
        Seats.Move(1,-1);
        M.A[0].P=M.Ball=M.Rim(0)-V2(7.,1.);
        M.A[Target].P=M.Rim(0)-V2(7.65,-1.);
        M.A[3-Target].P=M.Rim(0)-V2(9.,3.);
        for (int I:M.Players()) M.A[I].Prev=M.A[I].P;
        int Screens=0;
        FCompactHUD::FScreenBubble Bubble;
        FInputDisplay Display;
        // Also exercise a prior call still fading when the new gesture starts.
        if (Target==2)
        {
            Bubble.Show(0,.9f);
            Display.Result=TEXT("SCREEN");
            Display.At=.9f;
        }
        float Now=1.f;
        M.OnScreenCall.AddLambda([&](int32 Handler){++Screens; Bubble.Show(Handler,Now);});
        bool Cut=false, Lob=false, Finish=false, Resolved=false;
        for (int Frame=0;Frame<300;++Frame)
        {
            const int Held=Frame<=Delay ? RB|(Frame==Delay ? ButtonA : 0) : 0;
            const int Tap=(Frame==0 ? RB : 0)|(Frame==Delay ? ButtonA : 0);
            Seats.Devices[1].Input=FSeatLobby::XboxButtons(FCourtBindings::Get(3),Held,Tap,
                Frame==Delay+1 ? RB|ButtonA : 0);
            Seats.Route(M,Dt);
            if (Frame==Delay) TestTrue(TEXT("Seat delivers RB+A"),M.Script[0].OopHeld &&
                M.Script[0].Pass && M.Script[0].Lob && M.Script[0].PassTarget==Target);
            Now=1.f+Frame*Dt;
            FPadRaw Raw;
            if (Held&RB) Raw.Held|=FPadRaw::Bit(EPadButton::RB);
            if (Tap&RB) Raw.Pressed|=FPadRaw::Bit(EPadButton::RB);
            if (Tap&ButtonA)
            {
                Raw.Held|=FPadRaw::Bit(EPadButton::A);
                Raw.Pressed|=FPadRaw::Bit(EPadButton::A);
            }
            Display.Sample(Raw,{ECourtFamily::Xbox},1,0,Now);
            Display.BeforeStep(M,0,M.Script[0],Now);
            Bubble.BeforeStep(M,M.Script[0]);
            // Freeze the other commands, not the motion or the match clock.
            for (int I:M.Players()) M.Cpu[I]=false;
            M.Step(Dt,{});
            Display.AfterStep(M,Seats.SelectedFor(1),Now);
            if (!TestTrue(TEXT("No screen signal, summon or visible feedback on any chord frame"),
                !M.Script[0].CallScreen && !Screens && !M.A[0].CallWait && !M.A[0].Call &&
                Bubble.Opacity(Now)==0 && Display.Result!=TEXT("SCREEN"))) return false;
            FCourtSeats::ClearPresses(M);
            Cut|=M.A[0].Throw.Cut && M.PassReceiver==Target;
            Lob|=M.LobFlight && M.A[0].Pose=="Pass_Lob" && M.PassReceiver==Target;
            Finish|=Target==1 ? M.Alley.Valid() && M.Owner==1 : M.A[2].Lay>0 && M.Owner==2;
            if (Finish && (M.Phase==EPlay::Shot || M.Phase==EPlay::Loose || M.Score[0]>0 ||
                M.Phase==EPlay::Inbound)) { Resolved=true; break; }
        }
        UE_LOG(LogTemp,Display,TEXT("RB_A target=%d delay=%d cut=%d lob=%d finish=%d resolved=%d screens=%d"),
            Target,Delay,int(Cut),int(Lob),int(Finish),int(Resolved),Screens);
        TestTrue(TEXT("Frontcourt cut, delivery and finish"),Cut && Lob && Finish && Resolved && !Screens);
    }
#endif
    return true;
}
#endif

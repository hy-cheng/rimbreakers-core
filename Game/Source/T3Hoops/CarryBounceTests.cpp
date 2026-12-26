#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarryBounceTest,"T3.Stride.DribbleContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCarryBounceTest::RunTest(const FString&)
{
    using namespace CarryBounce;
    for (const bool Left : {false,true})
    {
        const FVector2D Rim(1,0), Out(0,Left ? -1. : 1.), Back(-1,0);
        const float Step=1.f/60;
        FTurn Read;
        FBeat Beat{.61f,Left,Left};
        Read.Read(Rim,Rim,true,Beat,Left,Step);
        Beat.Phase=.85f;
        TestTrue(TEXT("Wait through incoming bounce"),Read.Read(Out,Rim,true,Beat,Left,Step));
        TestTrue(TEXT("Waiting alone cannot switch hand"),Read.Move==FTurn::Load && !Read.Keep);
        Beat.Phase=.24f;
        TestTrue(TEXT("Finish the rise"),Read.Read(Out,Rim,true,Beat,Left,Step));
        Beat.Phase=.37f;
        TestFalse(TEXT("Plant into cut on return"),Read.Read(Out,Rim,true,Beat,Left,Step));
        TestTrue(TEXT("Leave for other hand"),Read.Move==FTurn::Split && Read.Left!=Left);
        Beat.Phase=.42f;
        TestTrue(TEXT("Second steer waits for its own bounce"),Read.Read(Rim,Rim,true,Beat,Left,Step));
        Beat.Phase=.01f;
        TestTrue(TEXT("Floor alone is too early"),Read.Read(Rim,Rim,true,Beat,!Left,Step));
        Beat.Phase=.38f;
        TestFalse(TEXT("Use latest input on receipt"),Read.Read(Back,Rim,true,Beat,!Left,Step));
        TestTrue(TEXT("Straight retreat protects outside hand"),Read.Move==FTurn::Retreat && Read.Left!=Left);
        Beat.Phase=.08f;
        Read.Read(Rim,Rim,true,Beat,!Left,Step);
        Beat.Phase=.39f;
        TestFalse(TEXT("Releasing cancels queued drive"),Read.Read({},Rim,true,Beat,!Left,Step));
        TestFalse(TEXT("Idle on receipt"),Read.Active());
        Read={};
        Read.Read(Rim,Rim,true,Beat,Left,Step);
        for (int K=1;K<=6;++K)
        {
            Read.Read(Rim*(6-K)+Out*K,Rim,true,Beat,Left,Step);
            if (Read.Active()) break;
        }
        TestTrue(TEXT("Continuous stick arc earns a split"),Read.Move==FTurn::Split);
        Beat.Phase=.56f;
        Read.Read(Rim+Out*2.,Rim,true,Beat,Left,Step);
        Beat.Phase=.66f;
        Read.Read(Rim+Out*4.,Rim,true,Beat,Left,Step);
        Beat.Phase=.73f;
        TestFalse(TEXT("One roll, one stroke"),Read.Read(Out,Rim,true,Beat,Left,Step));
        Beat.Phase=.01f;
        Read.Read(Out,Rim,true,Beat,!Left,Step);
        Beat.Phase=.40f;
        Read.Read(Out,Rim,true,Beat,!Left,Step);
        TestFalse(TEXT("No second cut on same roll"),Read.Active());
        Read={};
        Read.Read(Rim,Rim,true,Beat,Left,Step);
        for (int K=0;K<60;++K)
            Read.Read(Rim+Out*(K%2 ? .29 : -.29),Rim,true,Beat,Left,Step);
        TestFalse(TEXT("Ignore small aim corrections"),Read.Active());
        Read.Read(Out,Rim,false,Beat,Left,Step);
        TestFalse(TEXT("Open court keeps ordinary travel"),Read.Active());

        // A running Ultimate paid one tick after impact owes a rise.
        // Receiving that ball ends the split, even on a 42-tick approach.
        Beat={.001f,!Left,Left};
        Read.Move=FTurn::Split;
        Read.Low=false;
        bool Palm=Left;
        const float RunHz=Beat.RateToGather(42*Step);
        int LowAt=0,ReturnAt=0;
        for (int K=1;K<=42;++K)
        {
            const float Prior=Beat.Phase;
            Beat.AdvanceAtRate(Step,RunHz,Beat.To,Palm);
            if (Beat.Phase<Prior) LowAt=K;
            if (!ReturnAt && Read.Received(Beat.Phase)) ReturnAt=K;
            TestTrue(TEXT("Run keeps receiving hand"),Palm==Left);
        }
        TestTrue(TEXT("Split received before next low"),ReturnAt==11 && LowAt==28);
        TestTrue(TEXT("High pickup at plant"),FMath::Abs(Beat.Phase-.5f)<.0001f);
    }
    // Only restore a frame penalty when Load actually applied it.
    {
        FMatch M;
        const FName Lineup[]={"james","mina_takahashi","camille_laurent","amara_okafor","ishani_menon","sina_taufa"};
        M.Start(-1,119,Lineup,180,false,FString(),3);
        M.Gain(0);
        M.A[0].P={};
        M.A[3].P={1.65,0};
        M.Dribbling=true;
        M.DribbleBeat={.5f,false,false,2.f};
        auto Splits=[&]()
        {
            M.CarryTurn={};
            FCommands C;
            C.Move={1,0};
            M.ReadCarryTurn(0,C,1.f/60);
            C.Move={0,1};
            M.ReadCarryTurn(0,C,1.f/60);
            return M.CarryTurn.Move==FTurn::Split;
        };
        TestTrue(TEXT("Unpenalized forward starts at 75"),M.DunkOnly(0) && M.A[0].ForwardRig && M.Data[0].Handle==75);
        TestFalse(TEXT("No artificial Handle bonus on the pressure cut"),Splits());
        M.Data[0].Handle=80;
        TestTrue(TEXT("Rated 80 still earns the cut on this frame"),Splits());
    }
    // A won Quick can keep driving after its last authored frame. The
    // rising stroke still has to reach the hand during that extra stride.
    for (bool Left : {false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),3);
        M.Gain(0);
        auto& H=M.A[0];
        H.Face={1,0};
        H.Extra=.14f;
        H.Left=Left;
        H.MoveClip=Left ? TEXT("OB_Quick_L") : TEXT("OB_Quick_R");
        auto& Move=M.HandleBeat;
        Move.Tick(H.MoveClip,.88f,.5f,1.7f,0,!Left,Left);
        Move.At=HandleRhythm::Takes[Move.Row].Last()-.02f;
        M.Travel(1.f/60);
        const float Arrival=M.DribbleBeat.Phase;
        TestTrue(TEXT("Quick completes its returning stroke"),FMath::IsNearlyEqual(Arrival,.32f,.001f));
        for (int K=0;K<7;++K)
        {
            const float Before=M.DribbleBeat.Phase;
            M.Travel(1.f/60);
            TestTrue(TEXT("Bonus stride rolls forward from the final key"),
                M.DribbleBeat.Phase>Before && M.DribbleBeat.Phase<Before+.04f && H.Left==Left);
        }
        TestTrue(TEXT("Won drive receives in time"),M.DribbleBeat.Phase>=.5f);
    }
    struct FBand { float Speed, Min, Max; };
    for (const FBand Band : {FBand{0,1.1f,1.4f},FBand{1.5f,1.15f,1.4f},
                             FBand{4,1.4f,1.7f},FBand{7,1.75f,2.05f}})
    {
        FBeat Beat;
        bool Left=false;
        int Floors=0;
        double Gap=0,MaxStep=0;
        FVector Previous{};
        for (int Frame=0;Frame<1200;++Frame)
        {
            const float Old=Beat.Phase;
            Beat.Advance(1.f/60,Band.Speed,!Left,Left);
            Floors+=Beat.Phase<Old;
            const double Height=116-23*Beat.Push();
            const FVector R(-36,36,Height), L(36,36,Height);
            const FVector Ball=Beat.Center(R,L);
            if (Frame) MaxStep=FMath::Max(MaxStep,FMath::Abs(Ball.X-Previous.X));
            Previous=Ball;
            if (FMath::Abs(Beat.Phase-.5f)<.135f)
                Gap=FMath::Max(Gap,FMath::Abs(FVector::Distance(Ball,Left?L:R)-RadiusCm));
        }
        AddInfo(FString::Printf(TEXT("%.1f m/s %.2f Hz gap %.3f cm"),Band.Speed,Floors/20.,Gap));
        TestTrue(TEXT("Contact gap <= 3 cm"),Gap<=3);
        TestTrue(TEXT("Reference band"),Floors/20.>=Band.Min && Floors/20.<=Band.Max);
        TestTrue(TEXT("Continuous crossover"),MaxStep<7);
    }
    for (float Speed : {0.f,.8f,1.5f,1.8f})
        TestEqual(TEXT("Keep relaxed walking in space"),DriveRate(Speed,3,0),TravelRate(Speed));
    TestTrue(TEXT("First push uses the launch beat"),DriveRate(1,3,1)>=2.24f);
    TestTrue(TEXT("Protect low-to-low in 35 frames"),FMath::IsNearlyEqual(DriveRate(0,1,0),60.f/35,.001f));
    TestTrue(TEXT("Fast pressure stays quicker than an open run"),
        DriveRate(4,1,0)>DriveRate(7,3,0) && DriveRate(4,1,1)<=2.35f);
    for (bool InitialLeft : {false,true})
    {
        FBeat Beat{.70f,InitialLeft,!InitialLeft};
        bool Left=InitialLeft;
        int Floors=0,Last=-1;
        for (int Frame=0;Frame<116;++Frame)
        {
            const float Old=Beat.Phase;
            const float Hz=DriveRate(0,1,0);
            Beat.AdvanceAtRate(1.f/60,Hz,!InitialLeft,Left);
            TestEqual(TEXT("Read the same rate as the moving ball"),Beat.Hz,Hz);
            if (Beat.Phase<Old)
            {
                if (Last>=0) TestEqual(TEXT("Brace preserves the next floor"),Frame-Last,35);
                ++Floors;
                Last=Frame;
            }
            TestEqual(TEXT("Switch hands only on the floor"),Left,Floors ? !InitialLeft : InitialLeft);
        }
        TestTrue(TEXT("Repeated lows under one brace"),Floors>=3);
    }
    TestTrue(TEXT("Protect against right mark"),ChooseLeft(false,2,.6,1,5));
    TestFalse(TEXT("Travel right in space"),ChooseLeft(true,2,.6,4,5));
    for (bool Left : {false,true})
    {
        TestTrue(TEXT("Player travels left"),TravelLeft(Left,-2,5));
        TestFalse(TEXT("Player travels right"),TravelLeft(Left,2,5));
        TestEqual(TEXT("Player travels straight"),TravelLeft(Left,0,5),Left);
        TestEqual(TEXT("Player at rest"),TravelLeft(Left,0,0),Left);
        TestEqual(TEXT("Open run holds"),ChooseLeft(Left,.2,0,4,4),Left);
        TestEqual(TEXT("Turbo holds"),ChooseLeft(Left,0,0,4,7),Left);
        TestEqual(TEXT("Small correction holds"),ChooseLeft(Left,Left ? .9 : -.9,0,4,7),Left);
        TestEqual(TEXT("Cut switches"),ChooseLeft(Left,Left ? 2 : -2,0,4,7),!Left);
        TestEqual(TEXT("Head-on pressure holds"),ChooseLeft(Left,0,0,1,5),Left);
        TestEqual(TEXT("Backpedal holds"),ChooseLeft(Left,0,0,4,-5),Left);
        TestEqual(TEXT("Jog holds"),ChooseLeft(Left,0,0,4,2.5),Left);
    }
    TestTrue(TEXT("Left carry shields right-side reach"),Shielded(true,.7));
    TestFalse(TEXT("Ball-side reach stays legal"),Shielded(false,.7));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarryTransferTest,"T3.Stride.DribbleTransfer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCarryTransferTest::RunTest(const FString&)
{
    // An incoming cut switches to a brace during the handoff. The
    // shoulder changes direction while the ball keeps its own clock.
    for (bool Left : {false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),3);
        M.Gain(0);
        auto& H=M.A[0];
        H.P={};
        H.Face={1,0};
        H.Left=Left;
        const auto& R=M.DefenseRules;
        M.Dribbling=true;
        M.DribbleBeat={.399f,Left,Left,2.05f};
        H.GuardState.Reaction={Left ? R.Cutoff_Decel_L : R.Cutoff_Decel,H.Face,.616667f,3};
        M.Travel(1.f/60);
        TestTrue(TEXT("Late cutoff continues from the incoming palm"),M.Z>.90 && M.ShieldBounce.Carrier==0);
        H.Left=!Left;
        H.GuardState.Reaction={Left ? R.BallProtect_R : R.BallProtect_L,H.Face,0,3};
        M.Selected=0;
        FCommands Drive;
        Drive.Move={1,0};
        // This lateral displacement belongs to the contact, not a cut.
        H.Velocity={0,Left ? -.7 : .7};
        int At=-1,Lows=0;
        for (int I=0;I<76 && Lows<2;++I)
        {
            const V2 Last=M.Ball;
            const auto Before=M.DribbleBeat.Phase;
            H.GuardState.Reaction.Age=I/60.f;
            M.Travel(1.f/60,&Drive);
            TestTrue(TEXT("Ball crosses continuously into the brace"),V2::Distance(M.Ball,Last)<.09);
            if (M.DribbleBeat.Phase<Before)
            {
                if (At>=0) TestTrue(TEXT("Second low follows the brace cadence"),I-At>=33 && I-At<=36);
                TestTrue(TEXT("The floor is real"),M.Z<.32);
                At=I;
                ++Lows;
            }
        }
        TestTrue(TEXT("The brace recoil keeps the receiving hand"),Lows>=2 && H.Left!=Left);
        Drive.Move={0,Left ? -1. : 1.};
        for (int I=0;I<36;++I) M.Travel(1.f/60,&Drive);
        TestTrue(TEXT("A real cut steers the next stroke"),H.Left==Left);
        H.GuardState.Reaction={};
        const auto Before=M.DribbleBeat.Phase;
        M.Travel(1.f/60);
        TestTrue(TEXT("Exit continues from the last shield sample"),M.Dribbling &&
            FMath::Abs(M.DribbleBeat.Phase-Before)<.05f && M.ShieldBounce.Carrier<0);
    }
    // Track the nearest defender through release.
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),3);
        M.Gain(0);
        auto& H=M.A[0];
        H.P={};
        H.Face={1,0};
        H.Left=false;
        H.Velocity={0,1.5};
        for (int J:M.RivalOrder(0)) M.A[J].P={4,-1};
        auto& Mark=M.A[M.PlayerCount()-1];
        Mark.P={.3,.6};
        Mark.Face=(-Mark.P).GetSafeNormal();
        double Largest=0;
        for (int Frame=0;Frame<46;++Frame)
        {
            const V2 Prev=M.Ball;
            M.Travel(1.f/60);
            if (Frame) Largest=FMath::Max(Largest,V2::Distance(Prev,M.Ball));
        }
        TestTrue(TEXT("Nearest threat beats lateral travel"),M.Dribbling && H.Left && M.Ball.Y<0);
        TestTrue(TEXT("No one-frame lateral warp"),Largest<.07);
        TestFalse(TEXT("Shielded flank cannot steal"),M.CanPoke(M.PlayerCount()-1,H.P,0,true));
        Mark.P={4,1};
        for (int Frame=0;Frame<60;++Frame) M.Travel(1.f/60);
        TestTrue(TEXT("Open right lane takes the ball back"),!H.Left && M.Ball.Y>0);
        H.Velocity={};
        M.DribbleBeat={.5f,false,false};
        Mark.P={1.05,-.7};
        Mark.Velocity={0,2.4};
        for (int Frame=0;Frame<26;++Frame)
        {
            Mark.P+=Mark.Velocity/60.;
            M.Travel(1.f/60);
        }
        TestTrue(TEXT("Crossing mark changes hand on first idle impact"),H.Left && M.Ball.Y<0);
        H.Sprinting=true;
        H.Velocity=H.Face*M.Speed(0,true);
        Mark.P={4,1};
        Mark.Velocity={};
        int Impacts=0, Transfers=0;
        for (int Frame=0;Frame<600;++Frame)
        {
            const bool Prior=H.Left;
            const float Prev=M.DribbleBeat.Phase;
            M.Travel(1.f/60);
            if (M.DribbleBeat.Phase<Prev)
            {
                // The first release may already be committed under pressure.
                if (Impacts>0 && Prior!=H.Left) ++Transfers;
                ++Impacts;
            }
            else TestTrue(TEXT("No mid-flight hand flip"),Prior==H.Left);
        }
        TestEqual(TEXT("Stay on the same hand in an open sprint"),Transfers,0);
        TestTrue(TEXT("Full turbo at roster speed"),Impacts>=20 && Impacts<=21);
    }
    return true;
}
#endif

#include "TrioPlay.h"
#include "OffBallStride.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// 7481 level0/ahead0. The original defender turns as the runner
// crosses her position before the jump is due. Exercise real perception,
// replanning, steering and jump payment through the ordinary dunk arc.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransitionDunkChallenge, "T3.Policy.Transition.DunkChallenge",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTransitionDunkChallenge::RunTest(const FString &)
{
    const FName Six[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","val_kovacs"};
    for (int Case=0;Case<3;++Case)
    {
        FMatch M;
        M.Start(0,119,Six,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=4;
        M.Clock=8;
        for (int I:M.Players())
        {
            auto& P=M.A[I];
            P.Cancel();
            P.P=V2(0,I-3);
            P.Velocity={};
            P.Meter=0;
            P.Used=M.Id;
        }
        auto& H=M.A[0];
        auto& D=M.A[3];
        H.P=M.Rim(0)-V2(2.67,.16);
        H.Face=V2(1,.06).GetSafeNormal();
        H.Velocity=H.Face*5.5;
        H.Fuel=Case ? 100 : 50;
        H.Finish=EFinish::Power;
        D.P=M.Rim(0)-V2(1.06,.07);
        D.Face=-H.Face;
        D.Fuel=Case ? 65 : 59;
        // Isolate the funded challenge from dunk eligibility and the virtual poster edge.
        M.Data[0].Finish=65;
        M.Data[0].Power=M.Data[3].Power;
        M.Data[3].Block=92;
        M.T.Defense.BravadoChallengeRate=Case==2 ? 0 : 1;
        M.Launch(0,false);
        constexpr float Dt=1.f/60;
        bool Scheduled=false,Jumped=false;
        for (int Frame=0;Frame<90 && M.Phase==EPlay::Dunk;++Frame)
        {
            if (Scheduled && M.Elapsed>=M.Duration*.5f) D.Face=H.Face;
            M.Step(Dt,{});
            Scheduled|=M.Plans[3].JumpAt>=0;
            Jumped|=D.NormalJump && D.Air>0;
        }
        UE_LOG(LogTemp,Display,TEXT("DUNK_CHALLENGE 3v3 case=%d scheduled=%d jumped=%d"),Case,Scheduled,Jumped);
        TestEqual(TEXT("Funded challenge respects poster refusal"),Jumped,Case!=2);
    }
    return true;
}

// 9b5e transition HelpTrace, first dunk frame, rounded to cm. Match
// the trip as well as the lane: the stable Bravado draw uses possession.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCompensatedDunkRead, "T3.Policy.Transition.CompensatedDunk",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCompensatedDunkRead::RunTest(const FString &)
{
    const FName Six[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    struct FRow { int Trip; V2 Start,Velocity,Defender,Face; float Fuel; bool Decline; };
    const FRow Rows[]={
        {50,{7.73,-.44},{4.33,.69},{9.52,-.47},{-1,.02},58.60f,false},
        {52,{7.85,.56},{5.11,-1.08},{9.59,.45},{-1,.07},64.91f,true},
        {54,{7.97,-1.09},{4.68,2.02},{9.70,-.89},{-.99,-.12},64.68f,false},
        {56,{7.97,1.09},{4.68,-2.02},{9.70,.89},{-.99,.12},64.66f,false},
        {58,{8.13,-1.53},{4.18,2.70},{9.94,-1.24},{-.99,-.16},63.84f,true},
        {60,{8.13,1.54},{4.17,-2.71},{9.95,1.26},{-.99,.15},63.94f,true},
        {62,{7.87,-.56},{5.10,1.09},{9.53,-.46},{-1,-.06},72.61f,true},
        {64,{7.85,.56},{5.11,-1.08},{9.51,.44},{-1,.07},72.25f,false},
        {66,{7.98,-1.09},{4.68,2.02},{9.69,-.90},{-.99,-.11},72.46f,false},
        {68,{7.98,1.09},{4.68,-2.02},{9.67,.91},{-.99,.11},72.35f,true},
        {70,{8.14,-1.53},{4.17,2.71},{9.93,-1.22},{-.98,-.17},73.88f,false}
    };
    for (const FRow& Row:Rows)
    for (int Mode=0;Mode<3;++Mode)
    {
        const bool Edge=Mode!=0;
        FMatch M;
        M.Start(0,73,Six,180,false,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Id=Row.Trip;
        M.Live=4;
        M.Clock=8;
        for (int I:M.Players())
        {
            auto& P=M.A[I];
            P.Cancel();
            P.P=V2(0,I-3);
            P.Velocity={};
            P.Meter=0;
            P.Used=M.Id;
        }
        auto& H=M.A[0];
        auto& D=M.A[3];
        H.P=Row.Start;
        H.Face=Row.Velocity.GetSafeNormal();
        H.Velocity=Row.Velocity;
        H.Fuel=Edge ? 100 : 50;
        H.Hot=Mode==2;
        H.Finish=EFinish::Power;
        D.P=Row.Defender;
        D.Face=Row.Face.GetSafeNormal();
        D.Fuel=Row.Fuel;
        M.Launch(0,false);
        TestEqual(TEXT("Poster threat at launch"),HoopsAI::PosterThreat(M,3),Edge);
        TestEqual(TEXT("Original discretionary matchup"),!HoopsAI::Bravado(M,3),Row.Decline);
        bool Jumped=false;
        for (int Frame=0;Frame<90 && M.Phase==EPlay::Dunk;++Frame)
        {
            M.Step(1.f/60,{});
            Jumped|=D.NormalJump && D.Air>0;
        }
        UE_LOG(LogTemp,Display,TEXT("COMPENSATED_DUNK trip=%d mode=%d jumped=%d"),Row.Trip,Mode,Jumped);
        TestTrue(TEXT("Last defender challenges through actual input"),Jumped);
    }
    return true;
}

// Decoded human_speed.py Pace(119) reaction and X hold pairs in ms.
// Run the real human slot at 60 Hz, not a bot with privileged shot timing.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransitionPushTest, "T3.Policy.Transition.HumanPush",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTransitionPushTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    constexpr int Reaction[] = {241,273,275,260,215,285,227,240};
    constexpr int Hold[] = {974,1036,1047,890,1005,982,983,890};
    constexpr float Dt = 1.f / 60;
    // First and second defender leads along the court in metres. The last
    // two steals are deliberately clear. Other trailing defenders start wide.
    constexpr int Leads[][2] = {{0,-2},{5,2},{3,1},{0,-3},{5,3},{7,4},{-4,-5},{-5,-6}};
    int Eligible = 0, PickedUp = 0, Breaks = 0, Converted = 0;
    for (int Angle : {0, -10, 10, -20, 20, -30, 30})
    for (int Seed : {119, 13, 404, 42, 73, 97})
    for (int Side : {0, 1})
    for (int Case = 0; Case < 8; ++Case)
    {
        FMatch M;
        M.Start(Side, Seed, nullptr, 180, false, FString(), Size);
        M.ConfigureQuickMatch();
        const int H = M.First(Side), D = M.First(1-Side);
        M.Gain(D);
        M.Live = 12;
        const bool Board = Case < 2, Made = Case == 4 || Case == 5;
        // Match VirtualPad's spent-meter controls on guarded attempts.
        // Keep the unguarded steals fully live to exercise first-use credit.
        const bool Spent = Case < 6;
        if (Made) M.Restart(Side, false, true);
        else if (Board) { M.Phase = EPlay::Loose; M.RimHit = true; }
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        const V2 Origin = In * (Board ? -8. : Made ? -6. : -2.) + V2(0, Case % 2 ? 1.4 : -1.);
        for (int I : M.Players())
        {
            auto &P = M.A[I];
            P.Cancel();
            if (Spent && I != H)
            {
                P.Meter = 0;
                M.Economy.Uses[I][true] = 1;
            }
            P.Fuel = M.T.MaxTurbo;
            P.Velocity = {};
            const int K = I % Size;
            const bool Def = M.TeamOf(I) != Side;
            P.Face = Def ? -In : In;
            P.P = M.Bound(Origin + (Def ?
                In * (K < 2 ? Leads[Case][K] : Case >= 6 ? -6 : -2) + V2(0, K == 0 ? -1.4 : K == 1 ? 1.8 : 4.) :
                K == 0 ? V2::ZeroVector : In * 2 + V2(0, K == 1 ? -4. : 4.)));
        }
        M.Gain(H);
        TestEqual(TEXT("Human owns the push"), M.Selected, H);
        int Pickup = -1, Frames = 0, Press = -1;
        double Speed = 0, Paint = -1, Lateral = 0;
        const double Shuffle = M.DefenseRules.LimitSlide(In, V2(0, M.Speed(D, true)), true).Size();
        const double StickSide = M.Speed(H, true) * FMath::Abs(FMath::Sin(FMath::DegreesToRadians(double(Angle))));
        TestTrue(TEXT("An unimpeded angled stick stays inside paid lateral capacity"), StickSide <= Shuffle + .001);
        bool Slowed = false, Clean = false;
        bool Reached = false, Stopped = false;
        bool Beat = false, FirstBeat = false, Open = false, Dunk = false, Launched = false;
        int FirstGuard = -1;
        bool Recovering = false, Locked = false, WonShoulder = false;
        bool FreeGather = false;
        double Trail[FMatch::MaxPlayers] = {};
        // Allow a press inside the six-second window to complete its gather.
        for (int F = 0; F < (Press < 0 ? 360 : Press + 180) &&
            M.Team == Side && M.Owner == H && M.Phase == EPlay::Carry; ++F)
        {
            const V2 At = M.A[H].P, Aim = Unit(Rim - At);
            const double Range = Gap(At, Rim);
            for (int J : M.TeamPlayers(1-Side))
            {
                const auto &Q = M.A[J];
                const V2 Offset = Q.P - At;
                if (Paint < 0 && Gap(Q.P, Rim) <= M.DunkLimits.RimAttackM && (Offset | Aim) > 0)
                    Paint = F * Dt;
                if (Pickup < 0 && Range > M.DunkLimits.RimAttackM && Range <= M.ThreeLine() + M.DefenseRules.EngageM &&
                    (Offset | Aim) > 0 && FMath::Abs(Offset ^ Aim) <= M.T.Gap && Offset.Size() <= M.DefenseRules.EngageM &&
                    Q.Free() && M.Facing(Q, At))
                    Pickup = J;
            }
            if (Press < 0 && Range <= M.ThreeLine() + M.DefenseRules.EngageM)
            {
                Slowed |= M.IsContained(H) || M.A[H].Bowl.SlowLeft > 0;
                if (M.A[H].Sprinting && !Slowed && !M.A[H].CrossAge)
                    Lateral = FMath::Max(Lateral, FMath::Abs(M.A[H].Velocity ^ Aim));
            }
            if (Pickup >= 0 && !M.A[H].Committed && !M.A[H].Hold)
            {
                Reached |= M.IsLockedDown(Pickup);
                Stopped |= M.IsContained(H);
                Speed += M.A[H].Velocity.Size();
                ++Frames;
                Beat |= ((At - M.A[Pickup].P) | Aim) > .2 && (M.A[H].Velocity | Aim) >= 1.5;
                // Keep the full-run result and the same 72-frame pickup
                // window as MatchedPadTrial. A second drive can beat a stop.
                if (Frames <= 72)
                {
                    FirstBeat |= Beat;
                    Clean |= Beat && !Slowed && !Stopped;
                }
            }
            FCommands C;
            C.Analog = true;
            const int Ms = F * 1000 / 60 - Reaction[Case];
            if (Ms >= 0)
            {
                C.Move = Aim.GetRotated(double(Angle)) * (Ms < 40 ? .28 : Ms < 80 ? .67 : 1.);
                C.Turbo = Ms >= 175;
            }
            if (Press < 0 && Range <= 3.4)
            {
                Open = M.Breakaway(H);
                for (int J : M.TeamPlayers(1-Side))
                    Trail[J] = (At - M.A[J].P) | Aim;
                Clean |= Pickup < 0 && !Slowed && Open;
                Press = F;
            }
            C.Shoot = F == Press;
            C.Release = Press >= 0 && (F - Press) == FMath::CeilToInt(Hold[Case] * .06);
            if (Press >= 0 && !M.A[H].Committed && !M.A[H].Hold && !M.A[H].Lay)
                FreeGather = M.Open(H);
            M.Step(Dt, C);
            // Capture G5's first resolved shoulder roll before a switch or
            // second effort. A geometric pickup alone need not cause a roll.
            if (FirstGuard < 0)
            {
                for (int J : M.TeamPlayers(1-Side))
                {
                    const auto &B = M.A[J].Bowl;
                    if (B.Driver != H || !B.Drives) continue;
                    FirstGuard = J;
                    Recovering = B.Recovering;
                    Locked = B.Locked;
                    WonShoulder = B.Shoulder != 0;
                    break;
                }
            }
            Dunk |= M.Phase == EPlay::Dunk && M.Owner == H;
            Launched |= Dunk || (M.Phase == EPlay::Shot && M.Owner == H);
        }
        if (Leads[Case][1] >= 0)
        {
            ++Eligible;
            PickedUp += Pickup >= 0;
        }
        double Fuel = 0;
        for (int J : M.TeamPlayers(1-Side)) Fuel += M.A[J].Fuel / Size;
        const bool OpenLaunch = Launched && M.Breakaway(H);
        const bool RimAttempt = Dunk || (Launched && M.Scoop);
        if (Spent && Beat && Launched)
            TestTrue(TEXT("An escaped turbo press finishes at the rim without pulling up"), RimAttempt);
        const double LaunchX = M.A[H].P.X;
        // Follow the first attempt only. Do not credit a putback or
        // a different possession to the player who pushed the ball.
        const int Before = M.Score[Side];
        for (int F = 0; F < 180 && M.Team == Side && M.Owner == H &&
            (M.Phase == EPlay::Dunk || M.Phase == EPlay::Shot); ++F)
            M.Step(Dt, {});
        const bool Scored = M.Score[Side] > Before;
        if (Case >= 6 && Open)
        {
            ++Breaks;
            Converted += Scored;
        }
        const bool Unfinished = Launched && M.Team == Side && M.Owner == H &&
            (M.Phase == EPlay::Dunk || M.Phase == EPlay::Shot);
        const int Swatter = M.Swat.Player;
        const bool Block = M.IsPlayer(Swatter);
        UE_LOG(LogTemp, Display, TEXT("TRANS PUSH size=%d side=%d case=%d paint=%.3f pickup=%d beat=%d speed=%.3f frames=%d open=%d dunk=%d shot=%d seed=%d fuel=%.2f lock=%d stop=%d firstBeat=%d")
            TEXT(" angle=%d slowed=%d clean=%d scored=%d lateral=%.3f stickSide=%.3f shuffle=%.3f")
            TEXT(" guard=%d recovering=%d locked=%d wonShoulder=%d openLaunch=%d blocker=%d unfinished=%d")
            TEXT(" rim=%d freeRim=%d trail=%.3f boosted=%d launchX=%.3f endX=%.3f phase=%d last=%d iron=%d")
            TEXT(" spent=%d pressed=%d"),
            Size, Side, Case, Paint, Pickup, int(Beat), Speed / FMath::Max(1, Frames), Frames, int(Open), int(Dunk), int(Launched), Seed, Fuel, int(Reached), int(Stopped), int(FirstBeat),
            Angle, int(Slowed), int(Clean), int(Scored), Lateral, StickSide, Shuffle,
            FirstGuard, int(Recovering), int(Locked), int(WonShoulder), int(OpenLaunch), Swatter, int(Unfinished),
            int(RimAttempt), int(RimAttempt && FreeGather), Block ? Trail[Swatter] : 0., int(M.Swat.Boosted),
            LaunchX, M.A[H].P.X, int(M.Phase), M.Last, int(M.RimHit), int(Spent), int(Press >= 0));
    }
    TestTrue(TEXT("Meet at least 70 percent of pushes with two defenders back"), Eligible && 10 * PickedUp >= 7 * Eligible);
    TestTrue(TEXT("Most confirmed open steals finish the first attempt"), Breaks && 2 * Converted > Breaks);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransitionCreditTest, "T3.Policy.Transition.RimCredit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTransitionCreditTest::RunTest(const FString &)
{
    for (bool Covered : {false, true})
    {
        FMatch M;
        M.Start(-1, 73, nullptr, 180, true, FString(), 3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        const V2 Rim = M.Rim(0);
        auto &H = M.A[0];
        H.P = Rim - V2(3, 0);
        H.RimPress = .25f;
        for (int J : M.TeamPlayers(1)) M.A[J].P = H.P - V2(5, J-3);
        if (Covered) M.A[3].P = Rim - V2(1, 0);
        M.Live = M.ChargeRules().TrioPlayStartS - .1f;
        M.ChargeTrioPlay();
        M.Phase = EPlay::Dunk;
        M.Live += .2f;
        M.A[3].P = Rim - V2(1, 0);
        M.ChargeTrioPlay();
        TestEqual(TEXT("Only a defended gather earns rim credit in flight"), M.A[3].Meter > 0, Covered);
        M.A[3].Meter = M.ChargeCost(3, true);
        TestTrue(TEXT("Already earned counter remains funded"), M.CanAfford(3, true));
        M.Phase = EPlay::Loose;
        M.ChargeTrioPlay();
        TestEqual(TEXT("A rebound clears the gather"), M.Economy.RimRunner, -1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransitionInboundTest, "T3.Policy.Transition.Inbound",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTransitionInboundTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    // Retain the opening snap, including its unsampled previous positions.
    const FName Six[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    for (int CaseSeed : {73,404})
    {
        FMatch M;
        M.Start(0,CaseSeed,Six,180,false,FString(),Size);
        M.ConfigureQuickMatch();
        if (M.Team!=1) M.Restart(1);
        TestTrue(TEXT("Amara opens to Ji-yeon"), M.Owner==4 && M.PassReceiver==3);
        const V2 At=M.A[3].P, Forward=M.A[3].Face, Toward=(M.A[4].P-At).GetSafeNormal();
        TestTrue(TEXT("Source pose faces upcourt away from the inbounder"), (Forward|Toward)<-.89);
        for (int SampleIndex : {0,1})
        {
            if (SampleIndex) M.Travel(M.Duration*.95f);
            const auto Pose=OffBall::InboundTarget(M,3,"Idle_Ready",nullptr);
            const double FacingDot=Pose.Facing(M,3)|Toward;
            TestTrue(TEXT("Planted outlet faces the throw with traced hands through arrival"),
                Pose.Ready && Pose.Take=="TT_K17_B05" && FacingDot>.99);
            TestTrue(TEXT("Presenting leaves the live turn and movement unchanged"),
                M.A[3].P==At && M.A[3].Face==Forward && M.A[3].Velocity.IsNearlyZero());
            UE_LOG(LogTemp,Display,TEXT("INBOUND_POSE seed=%d elapsed=%.3f slot=3 sim=%.3f mesh=%.3f take=%s"),
                CaseSeed,M.Elapsed,Forward|Toward,FacingDot,*Pose.Take.ToString());
        }
        M.Travel(M.Duration*.06f);
        TestFalse(TEXT("Opening target releases on receipt"), OffBall::InboundTarget(M,3,"Idle_Ready",nullptr).Ready);
    }
    for (int Side : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), Size);
        M.ConfigureQuickMatch();
        M.Restart(Side);
        const int D = M.First(1 - Side);
        for (int J : M.Players()) M.A[J].Prev = M.A[J].P;
        TestFalse(TEXT("Inbounder keeps the throw"), OffBall::InboundReady(M, M.Owner, nullptr));
        TestFalse(TEXT("Defender keeps the deny"), OffBall::InboundReady(M, D, nullptr));
        for (int I : M.Teammates(M.Owner))
        {
            const V2 Facing = M.A[I].Face;
            TestTrue(TEXT("Open tip outlet shows hands"), OffBall::InboundReady(M, I, nullptr));
            FCommands Pad;
            TestTrue(TEXT("Idle human shows hands"), OffBall::InboundReady(M, I, &Pad));
            TestTrue(TEXT("Idle human presents on either side"),
                OffBall::InboundTarget(M,I,"Idle_Ready",&Pad).Take=="TT_K17_B05");
            Pad.Move = V2(0, 1);
            TestFalse(TEXT("Human movement wins"), OffBall::InboundReady(M, I, &Pad));
            TestFalse(TEXT("Leave the body and hands under human control"),
                OffBall::InboundTarget(M,I,"Idle_Ready",&Pad).Ready);
            Pad.Move = {};
            Pad.Flick = V2(1, 0);
            TestFalse(TEXT("Right stick wins"), OffBall::InboundReady(M, I, &Pad));
            const auto Saved = M.A[D];
            M.A[D].P = M.A[D].Prev = (M.A[M.Owner].P + M.A[I].P) * .5;
            M.A[D].Face = (M.A[M.Owner].P - M.A[D].P).GetSafeNormal();
            TestFalse(TEXT("Defender in the lane cancels the target"), OffBall::InboundReady(M, I, nullptr));
            M.A[D] = Saved;
            TestTrue(TEXT("Reopened lane restores the target"), OffBall::InboundReady(M, I, nullptr));
            TestTrue(TEXT("The cue never rotates the sim"), M.A[I].Face == Facing);
        }
        const int Receiver = M.PassReceiver;
        M.Restart(Side, false, true);
        TestTrue(TEXT("After a make"), OffBall::InboundReady(M, Receiver, nullptr));
        const auto Returning=OffBall::InboundTarget(M,Receiver,"Run",nullptr);
        TestTrue(TEXT("Moving restart retains the catch overlay and stride"), Returning.Ready && Returning.Take.IsNone());
        M.Restart(Side, false, false, true);
        TestTrue(TEXT("After a dead ball"), OffBall::InboundReady(M, Receiver, nullptr));
        M.Gain(Receiver);
        TestFalse(TEXT("Catch ends the cue for the other outlet"), OffBall::InboundReady(M, M.Teammates(Receiver)[0], nullptr));
    }
    for (int Side : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), Size);
        M.ConfigureQuickMatch();
        const int D = M.First(1 - Side);
        M.Gain(D);
        M.Live = 12;
        M.Restart(Side, false, true);
        const V2 Rim = M.Rim(Side);
        for (int J : M.TeamPlayers(1 - Side))
        {
            M.A[J].P = -Rim + V2(0, J - D);
            M.A[J].Fuel = M.T.MaxTurbo;
        }
        const float Dt = 1.f / 60;
        M.InboundMotion(Dt);
        int Protectors = 0;
        for (int J : M.TeamPlayers(1 - Side))
        {
            Protectors += Gap(M.Formation[J], Rim) < M.T.Defense.HelpInM;
            TestTrue(TEXT("The run starts during the inbound and costs fuel"),
                M.A[J].Sprinting && (M.A[J].Velocity | Rim) > 0 &&
                FMath::IsNearlyEqual(M.A[J].Fuel, M.T.MaxTurbo - Dt * M.T.SprintCost, .001f));
        }
        TestEqual(TEXT("One defender protects the rim during the reset"), Protectors, 1);

        M.Gain(M.First(Side));
        auto &H = M.A[M.Owner];
        const V2 In = Unit(Rim);
        H.P = Rim - In * 3;
        H.Face = In;
        H.Velocity = In * M.Speed(M.Owner, true);
        for (int J : M.TeamPlayers(1 - Side)) M.A[J].P = H.P - In * 5;
        TestTrue(TEXT("Clear steal stays a breakaway"), M.Breakaway(M.Owner));
        M.A[D].P = Rim - In;
        M.A[D].Face = -In;
        M.A[D].Velocity = {};
        M.A[D].Stance = M.T.PlantTime;
        TestFalse(TEXT("A set rim protector denies the breakaway"), M.Breakaway(M.Owner));
        TestFalse(TEXT("The protected lane is closed"), M.Open(M.Owner));
        FCommands Drive;
        Drive.Turbo = Drive.Shoot = true;
        Drive.Move = In;
        const EFinish Choice = M.Choose(M.Owner, Drive);
        TestTrue(TEXT("Shared rim rule requires a layup or power check"),
            Choice == EFinish::Lay || Choice == EFinish::Power);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransitionLeadTest, "T3.Policy.Transition.Lead",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTransitionLeadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    {
        FMatch M;
        M.Start(-1, 119, nullptr, 180, true, FString(), Size);
        M.ConfigureQuickMatch();
        M.Gain(M.First(1-Side));
        M.Gain(M.First(Side));
        M.Live = 12;
        auto &H = M.A[M.Owner];
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        H.P = {};
        H.Sprinting = true;
        H.Velocity = In * M.Speed(M.Owner,true);
        M.Audit.SampleAge = .15f;
        PlanTeam(M, M);
        const auto &Call = M.Audit.Trio;
        TestTrue(TEXT("First read still owes the balance of the reaction"),
            !Call.MatchTurbo(M.Live) && Call.MatchTurbo(M.Live + .10f));
        for (int Angle : {-30, -20, -10, 10, 20, 30})
        {
            H.Velocity = In.GetRotated(double(Angle)) * M.Speed(M.Owner, true);
            const V2 Stop = RetreatSpot(M, Call, Call.Stopper);
            const V2 Anchor = RetreatSpot(M, Call, Call.Protector);
            TestTrue(TEXT("Intercept leads across the lane and preserves depth"),
                Stop.Y * H.Velocity.Y > 0 && (Stop | In) > 0 && Gap(Stop,Rim) <= M.ThreeLine() &&
                Gap(Anchor,Rim) < M.DunkLimits.RimAttackM);
        }
        H.Sprinting = false;
        PlanTeam(M, M);
        TestFalse(TEXT("No inherited matching after release"), Call.MatchTurbo(M.Live + .5f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTakeawayAdvanceTest, "T3.Policy.Transition.TakeawayAdvance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTakeawayAdvanceTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Six[] = {"freya_lindqvist","dante","nadege_pierre_louis","dani_reyes","bo","ishani_menon"};
    // Eclipse vs Frost 1516224883, first read after the steal. Two defenders
    // are ahead of Dani, but neither has closed the first stride.
    const V2 Spots[] = {{3.77,.05},{5.16,2.89},{7.54,-4.95},{5.68,1.25},{7.55,-3.33},{7.83,-.39}};
    const V2 Speeds[] = {{-3.8,.36},{-2.08,-.48},{-1.55,-1.96},{0,0},{-.05,.2},{-.23,-.07}};
    for (int Case = 0; Case < 3; ++Case)
    {
        FMatch M;
        M.Start(0,1516224883,Six,300,true,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Phase = EPlay::Pass;
        M.Live = 34;
        M.Gain(3);
        M.Time = 265.48f;
        M.Clock = 13.83f;
        M.Live += .17f;
        M.Audit.Trio.Handler = 3;
        M.Audit.Trio.Passes = 0;
        if (Case == 1) M.Takeaway = -100;
        for (int I : M.Players())
        {
            auto& P = M.A[I];
            P.Cancel();
            P.P = P.Prev = Spots[I];
            P.Velocity = Speeds[I];
            P.Face = V2(-1,0);
            P.Mark = (I+3)%6;
            P.Meter = 0;
            P.Caught = .17f;
            M.Plans[I] = {};
        }
        if (Case == 2) M.A[5].P = M.A[5].Prev = V2(3,-2);
        M.Ball = M.A[3].P;
        const FPlanRead Read(M,3);
        auto& Plan = M.Plans[3];
        if (!M.Setup(3,M)) Attack(M,Read);
        if (!Case)
            TestTrue(TEXT("Push the steal past the trailing guard"),
                !Plan.Edge.Pass && Plan.Run && Plan.Target.X < M.A[3].P.X);
        else
            TestTrue(TEXT("Keep normal openings and clean hit-aheads"),
                Plan.Edge.Pass && Plan.Edge.PassTarget == 5);
    }
    return true;
}
#endif

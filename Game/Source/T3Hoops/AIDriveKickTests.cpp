#include "AIDriveKick.h"
#include "OffBallStride.h"
#include "AIAdvantage.h"
#include "DribbleRead.h"
#include "TrioPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
void DriveCourt(FMatch &M, int Size, int Side)
{
    using namespace HoopsAI;
    M.Start(-1, 119, nullptr, 180, true, FString(), Size);
    M.ConfigureQuickMatch();
    const int I = M.First(Side), D = M.First(1 - Side);
    M.Gain(I);
    M.Live = 7;
    M.Time = 100;
    M.Clock = 7;
    M.Transition = -100;
    M.T.Pass.OopAppetite = 0;
    const V2 Rim = M.Rim(Side), Axis = Unit(Rim);
    for (int J : M.Players())
    {
        auto &P = M.A[J];
        P.Cancel();
        P.Mark = (J + Size) % M.PlayerCount();
        P.P = M.Rim(1 - Side) + V2(0, J - D);
        P.Prev = P.P;
        P.Velocity = {};
        P.Face = M.TeamOf(J) == Side ? Axis : -Axis;
        P.Meter = 0;
        P.Fuel = M.T.MaxTurbo;
        M.Data[J].Range = 98;
        M.Data[J].Finish = 60;
    }
    auto &H = M.A[I];
    H.P = Rim - Axis * 4. + V2(0, 2);
    H.Velocity = Unit(Rim - H.P) * M.Speed(I);
    M.A[I + 1].P = Rim - Axis * 2. + V2(0, -5);
    if (Size > 2) M.A[I + 2].P = Rim - Axis * 3. + V2(0, 5);
    auto &Call = M.Audit.Trio;
    Call.Id = M.Id;
    Call.Side = -1;
    Call.Handler = I;
    Call.Roller = I + 1;
    Call.Wing = Size > 2 ? I + 2 : -1;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlainPressureTest, "T3.Policy.PlayLab.PlainPressure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlainPressureTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        FMatch M;
        DriveCourt(M,3,Side);
        const int I=M.Owner, J=M.First(1-Side);
        const V2 Rim=M.Rim(Side), In=Unit(Rim);
        auto &H=M.A[I];
        auto &D=M.A[J];
        M.Clock=M.T.Possession-2;
        M.Transition=-100;
        H.P=H.Prev=M.Ball=Rim-In*8.;
        H.Face=In;
        H.Velocity={};
        H.ForwardRig=true;
        H.Shield=0;
        H.Caught=2;
        M.Data[I].Handle=45;
        M.Data[I].Range=48;
        D.P=D.Prev=H.P+In*.8;
        D.Face=-In;
        D.GuardState.Handler=I;
        D.GuardState.RunTarget=-1;
        M.Data[J].Steal=85;
        M.Dribbling=true;
        M.DribbleBeat.Phase=0;
        const FPlanRead R(M,I);
        const auto Read=PlainPressure(M,R);
        TestTrue(TEXT("Locked forward prices the shared exposed bounce"),
            Read.Guard==J && Read.Risk>0 && Read.Risk==DribbleRead::PlainStripChance(M,I,J));
        M.Data[J].Steal=45;
        TestTrue(TEXT("A weaker mark costs less"),PlainPressure(M,R).Risk<Read.Risk);
        H.ForwardRig=false;
        TestTrue(TEXT("No plain exposure on a guard"),!PlainPressure(M,R).Risk);
        H.ForwardRig=true;
        H.Shield=.3f;
        TestTrue(TEXT("Protected ball retains its ordinary read"),!PlainPressure(M,R).Risk);
        H.Shield=0;
        M.Dribbling=false;
        TestTrue(TEXT("No exposure after picking up"),!PlainPressure(M,R).Risk);
        M.Dribbling=true;
        D.GuardState.Handler=-1;
        TestTrue(TEXT("Proximity alone is not lockdown"),!PlainPressure(M,R).Risk);
        D.GuardState.Handler=I;
        M.Data[J].Steal=85;
        // Outlet on the side away from the reach. The set would otherwise
        // keep the handler on the spot while teammates get into formation.
        const V2 AcrossCourt=Across(In);
        H.P=H.Prev=M.Ball=Rim-In*5.7-AcrossCourt*4.4;
        H.Face=AcrossCourt;
        D.P=D.Prev=H.P-AcrossCourt*.85;
        D.Face=AcrossCourt;
        M.A[I+1].P=M.A[I+1].Prev=Rim-In*5.7+AcrossCourt*4.4;
        M.A[I+2].P=M.A[I+2].Prev=Rim-In*8.;
        TestTrue(TEXT("The defender can still poke on this side"),PlainPressure(M,R).Risk>0);
        M.Audit.Set.Trip=M.Id;
        M.Audit.Set.Index=M.Audit.Set.Phase=0;
        for (int Slot=0; Slot<3; ++Slot) M.Audit.Set.Slots[Slot]=I+Slot;
        // A free mark can touch the first 5% of the forward's pass. The
        // uncertainty buffer vetoes that outlet, even with a free receiver.
        const auto Guarded=R.DeliveryTo(I+1);
        TestTrue(TEXT("Do not skip the swept pass check under pressure"),
            Guarded.Value<0 || Guarded.Risk>0);
        // The defender has now committed the reach. Its actual recovery
        // delays the first possible interception while the ball travels
        // directly away from the poke. Keep the same guard and receiver.
        D.Reach=M.T.Poke;
        D.Victim=I;
        M.TeamReach[1-Side]=M.T.TeamDelay;
        TestTrue(TEXT("The reach threatens a live dribble"),PlainPressure(M,R).Risk==Read.Risk);
        const auto C=M.Bot(I,1.f/60);
        const auto Feed=R.Delivery();
        UE_LOG(LogTemp,Display,TEXT("PLAIN_EXIT actor=%d guard=%d risk=%.3f target=%d value=%.3f live=%d open=%d passRisk=%.3f pass=%d"),
            I,J,Read.Risk,Feed.Receiver,Feed.Value,int(Feed.LiveLane),int(Feed.Open),Feed.Risk,int(C.Pass));
        TestTrue(TEXT("Move the ball out of a pressured set on the first safe read"),
            C.Pass && M.IsTeammate(I,C.PassTarget) && R.DeliveryTo(C.PassTarget).LiveLane &&
            !R.DeliveryTo(C.PassTarget).Risk);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMidrangeSpacingTest, "T3.Policy.DriveKick.MidrangeSpacing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMidrangeSpacingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    const FName Six[]={"amara_okafor","kai","tala_dizon","defne_aksoy","kira","ari"};
    FMatch M;
    M.Start(-1,2023176996,Six,300,true,FString(),3);
    M.ConfigureQuickMatch();
    M.Human=-1;
    M.Gain(3);
    M.Phase=EPlay::Pass;
    M.Live=120;
    M.Gain(5);
    M.Passer=3;
    M.Clock=3.25f;
    M.Time=179.8f;
    M.Live+=.17f;
    M.Score[0]=M.Score[1]=8;
    // Riptide vs Voltage, tick 7213. Kai is already covering Kira.
    const V2 Spots[]={{-9.83,1.43},{-9.48,-6.04},{-9.72,-.2},{-9.23,2.94},{-8.56,-6.07},{-4.1,-.04}};
    for (int J:M.Players())
    {
        auto& P=M.A[J];
        P.Cancel();
        P.P=P.Prev=Spots[J];
        P.Velocity={};
        P.Face=V2(J<3?1:-1,0);
        P.Mark=(J+3)%6;
        P.Caught=.17f;
        P.Meter=0;
        M.Plans[J]={};
    }
    M.A[5].Velocity=V2(-2.53,.02);
    M.Ball=M.A[5].P;
    M.Audit.Trio.Handler=3;
    M.Audit.Trio.Passes=2;
    int Threes=0,Steps=0;
    for(int Seed=0;Seed<100;Seed++)
    {
        FMatch Trial=M;
        Trial.Audit.Seed=Seed;
        Trial.Decide(5,Trial,.05f);
        const auto& Choice=Trial.Plans[5];
        Threes+=Choice.Edge.Shoot;
        Steps+=Choice.Run && Gap(Choice.Target,Trial.Rim(1))<Trial.ThreeLine();
    }
    TestTrue(TEXT("Prefer a step but still take open threes"),Threes>=10 && Threes<=40 && Steps+Threes==100);
    M.Decide(5,M,.05f);
    const auto& Plan=M.Plans[5];
    TestTrue(TEXT("Use the free space inside the arc"),Plan.Run && !Plan.Edge.Pass &&
        Gap(Plan.Target,M.Rim(1))<M.ThreeLine());
    for (int Tick=0;Tick<90 && M.Phase==EPlay::Carry && M.Owner==5;Tick++)
        M.Step(1.f/60,{});
    TestTrue(TEXT("Release a two before the defense arrives"),
        M.Phase==EPlay::Shot && M.Owner==5 && M.Points==2 && M.Clock>0);

    M.Phase=EPlay::Pass;
    M.Gain(4);
    M.Passer=3;
    M.Live+=2;
    M.Clock=9;
    M.Transition=-100;
    const V2 Space[]={{-10,1.43},{-10,-3},{-10,-.2},{-9.23,-4.94},{-5,-2.5},{-6,5.1}};
    for (int J:M.Players())
    {
        auto& P=M.A[J];
        P.Cancel();
        P.P=P.Prev=Space[J];
        P.Velocity={};
        P.Mark=(J+3)%6;
        P.Caught=2;
        P.Meter=0;
        M.Plans[J]={};
    }
    M.Ball=M.A[4].P;
    M.Audit.Trio.Handler=4;
    M.Audit.Trio.Passes=2;
    M.Audit.Trio.Side=1;
    M.Audit.Trio.Wing=5;
    auto& Wing=M.A[5];
    Wing.Cool=1;
    Wing.Side=1;
    Wing.Route=ERoute::Space;
    Wing.RouteTime=.9f;
    Wing.Destination=Wing.P;
    int Inside=0;
    for(int Seed=0;Seed<100;Seed++)
    {
        auto Target=[&](bool Occupied){
            FMatch Trial=M;
            Trial.Audit.Seed=Seed;
            if(Occupied) Trial.A[3].P=V2(-7,3);
            Support(Trial,FPlanRead(Trial,5),.05f);
            return Trial.Plans[5].Target;
        };
        const V2 At=Target(false);
        TestTrue(TEXT("Same possession repeats its choice"),At==Target(false));
        TestTrue(TEXT("Preserve width beside a teammate"),Gap(Target(true),M.Rim(1))>M.ThreeLine());
        Inside+=Gap(At,M.Rim(1))<M.ThreeLine();
    }
    TestTrue(TEXT("Use both depths with a preference for width"),Inside>20 && Inside<55);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreakawayFloorTest, "T3.Policy.DriveKick.BreakawayFloor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBreakawayFloorTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        // Shipping 119, trip 6. Ishani can start a Euro from 6.945 m
        // but still has an unobstructed stride toward a better layup.
        FName Six[] = {"ishani_menon","mina_takahashi","sina_taufa",
                       "ji_yeon_park","amara_okafor","luana_ferraz"};
        if (Side) Swap(Six[0], Six[3]);
        FMatch M;
        M.Start(-1,119,Six,60,true,FString(),3);
        M.ConfigureQuickMatch();
        const int I=M.First(Side);
        M.Gain(I);
        M.Live=49.133f;
        M.Time=60.f-M.Live;
        M.Clock=14.033f;
        M.Passer=I+1;
        M.Transition=-1;
        const V2 Rim=M.Rim(Side), In=Unit(Rim);
        for (int J : M.Players())
        {
            auto &P=M.A[J];
            P.Cancel();
            P.Meter=0;
            P.P=P.Prev=M.Rim(1-Side)+Across(In)*(J-2);
            P.Velocity={};
            P.Face=In;
            P.Fuel=M.T.MaxTurbo;
        }
        auto &H=M.A[I];
        H.P=H.Prev=M.Ball=Rim-In*6.9449;
        H.Velocity=In*4.435;
        H.Caught=1.05f;
        FCommands Go;
        Go.Shoot=Go.Turbo=true;
        Go.Move=In;
        const FPlanRead R(M,I);
        const auto Far=R.Look(Go,M.T.ReadTime);
        TestTrue(TEXT("Legal Euro has positive EV below the live floor"),
            M.Breakaway(I) && M.MidRangeDrive(I,Go)==EMidDrive::Euro &&
            Far.Finish==EFinish::Lay && Far.EV>0 && Far.EV<Far.Floor);
        auto &N=M.Plans[I];
        for (bool Press : {false,true})
        {
            N={};
            N.Target=H.P;
            if (Press) { N.Edge=Go; N.Hold=M.T.ReadTime; }
            TestTrue(TEXT("Replace hold or early gather with a sprint through the gap"),
                AttackBreakaway(M,R) && !N.Edge.Shoot && !N.Edge.Pass && !N.Edge.Special &&
                N.Run && N.Urgent && N.Target==Rim);
            M.Audit.Decision(M,I,N.Edge,N.Hold);
        }
        TestEqual(TEXT("No long attempt registered"),M.Audit.Shots,0);

        N={};
        // A small guard still pushes through 1.6 m on an open rim.
        H.P=H.Prev=M.Ball=Rim-In*(M.DunkLimits.FreeSmallM-M.T.Decision.ArrivalM);
        N.Target=H.P;
        TestTrue(TEXT("Inside the open layup gather"),M.FinishNow(I,Go));
        M.Live+=1.2f;
        M.Time-=1.2f;
        M.Clock-=1.2f;
        TestTrue(TEXT("Take the close finish on the next read"),AttackBreakaway(M,R) && N.Edge.Shoot);
        const auto Close=R.Look(N.Edge,N.Hold);
        TestTrue(TEXT("Closer layup clears the unchanged floor"),
            Close.Finish==EFinish::Lay && Close.EV>=Close.Floor && Close.EV>Far.EV);
        M.Audit.Decision(M,I,N.Edge,N.Hold);
        TestTrue(TEXT("One legal attempt in the shot audit"),M.Audit.Shots==1 && M.Audit.Low==0);
        UE_LOG(LogTemp,Display,TEXT("BREAKAWAY_FLOOR side=%d far=%.4f gate=%.4f close=%.4f low=%d"),
            Side,Far.EV,Far.Floor,Close.EV,M.Audit.Low);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAdvanceRunnerTest, "T3.Policy.DriveKick.AdvanceRunner",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAdvanceRunnerTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    {
        FMatch M;
        DriveCourt(M, Size, Side);
        const int I = M.Owner, Runner = I + 1;
        M.Transition = M.Live;
        const V2 Rim = M.Rim(Side), Axis = Unit(Rim);
        // Seed 97, trip 9. Both attackers are past half court and the
        // closest chaser is behind. The runner can finish one pass sooner.
        M.A[I].P = Rim - Axis * 5.06;
        M.A[I].Velocity = Axis * M.Speed(I);
        M.A[Runner].P = Rim - Axis * 2.;
        auto &N = M.Plans[I];
        N.Edge.Pass = true;
        N.Edge.PassTarget = Runner;
        FPlanRead R(M, I);
        TestTrue(TEXT("Runner owns a clear advance"), M.Breakaway(I) && R.DeliveryTo(Runner).Mandatory);
        TestTrue(TEXT("Keep the advance in the frontcourt"),
            !AttackBreakaway(M, R) && N.Edge.Pass && N.Edge.PassTarget == Runner);
        // Seed 404, trip 17. The handler has entered the rim attack band,
        // but the runner still has the uncontested finish one pass ahead.
        M.A[I].P = Rim - Axis * 4.1208;
        N = {};
        const auto Feed = R.Delivery();
        TestTrue(TEXT("Inside the gather the runner still has a safe advance"),
            Gap(M.A[I].P, Rim) < M.DunkLimits.RimAttackM && M.Breakaway(I) &&
            Feed.Mandatory && Feed.Receiver == Runner && Feed.Risk == 0);
        Attack(M, R);
        TestTrue(TEXT("The planner sends the advance"), N.Edge.Pass && N.Edge.PassTarget == Runner);
        TestTrue(TEXT("The breakaway keeps the planned advance inside the gather"),
            !AttackBreakaway(M, R) && N.Edge.Pass && N.Edge.PassTarget == Runner);
        M.Audit.Decision(M, I, N.Edge, N.Hold);
        TestTrue(TEXT("The final edge satisfies the outlet audit"),
            M.Audit.Chances == 1 && !M.Audit.Missed && M.Audit.InFlight == Runner);

        // Same edge, but the runner has fallen behind the ball.
        M.A[Runner].P = Rim - Axis * 5.06;
        TestFalse(TEXT("The stale target no longer advances the ball"), R.DeliveryTo(Runner).Mandatory);
        TestTrue(TEXT("Inside the gather keep the clean rim attack without an advance"),
            AttackBreakaway(M, R) && !N.Edge.Pass && (N.Edge.Shoot || N.Target == Rim));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDriveSpacingTest, "T3.Policy.DriveKick.Space",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDriveSpacingTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    for (bool Human : {false, true})
    {
        FMatch M;
        DriveCourt(M, Size, Side);
        const int I = M.Owner, W = I + 1;
        if (Human) M.Selected = I;
        const V2 Rim = M.Rim(Side);
        for (int J : M.Teammates(I))
        {
            auto &P = M.A[J];
            P.Route = ERoute::Flash;
            P.RouteTime = 1;
            P.Destination = Rim;
            M.Decide(J, M, 1 / M.T.Decision.Hz);
            const auto At = M.Plans[J].Target;
            TestTrue(TEXT("Drive cancels a flash even with a human handler"), P.Route == ERoute::Space &&
                LineGap(At, M.A[I].P, Rim) >= M.T.Partner.LaneClearM);
            TestTrue(TEXT("Stay at least half a metre beyond the line"),
                Gap(At, Rim) >= M.ThreeLine() + .5 || (M.CornerThreeM > 0 && FMath::Abs(At.Y) >= M.CornerThreeM + .5));
            TestTrue(TEXT("Weak side drifts, strong side lifts"), J == W ?
                At.Y < P.P.Y : At.Y >= 0 && FMath::Abs(At.X - Rim.X) > FMath::Abs(P.P.X - Rim.X));
        }
        // A helper has left the weak side but the driver has stopped.
        // The old freelance fallback sent this open shooter back inside.
        const auto Before = M.A[I];
        const auto Wing = M.A[W];
        M.A[I].P = Rim - Unit(Rim) * 5.;
        M.A[I].Velocity = {};
        M.A[W].P = Rim - Unit(Rim) * 3.5 + V2(0, -5.8);
        M.A[I].Face = Unit(M.A[W].P - M.A[I].P);
        auto &Rotation = M.Audit.Help;
        Rotation.Id = M.Id;
        Rotation.Handler = I;
        Rotation.Vacated = W;
        Rotation.Until = M.Live + 1;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("Hold the cleared arc on a paused drive"),
            M.A[W].Route == ERoute::Space && M.Plans[W].Target == M.A[W].P);
        TestTrue(TEXT("Open hands face the driver"),
            OffBall::KickReady(M, W) && (M.Plans[W].FeedFacing | Unit(M.A[I].P - M.A[W].P)) > .99);
        const int Selected = M.Selected;
        M.Selected = W;
        TestFalse(TEXT("Never steer a human receiver"), OffBall::KickReady(M, W));
        M.Selected = Selected;
        Rotation = {};
        M.A[I].Velocity = Unit(Rim) * M.Speed(I);
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("Stay ready during a drive before a help trade"), OffBall::KickReady(M, W));
        // Close the corner. The weak-side shooter must lift, not wait
        // behind the defender or cross the ball on the way to the wing.
        auto &Cover = M.A[M.A[W].Mark];
        const auto Saved = Cover;
        const double Radius = M.ThreeLine() + M.T.Drive.BoundaryBufferM + M.T.Decision.ArrivalM;
        M.A[W].P = Rim + Unit(Spot(M, M.T.Partner.SpotsMCorner, -1) - Rim) * Radius;
        Cover.Prev = Cover.P = M.A[W].P;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        const V2 Lift = M.Plans[W].Target;
        TestTrue(TEXT("Lift out of the denied corner and drop the target"),
            !OffBall::KickReady(M, W) && Lift.Y < 0 && Gap(Lift, Rim) > M.ThreeLine() &&
            FMath::Abs(Lift.X - Rim.X) > FMath::Abs(Cover.P.X - Rim.X));
        Cover = Saved;
        M.A[I] = Before;
        M.A[W] = Wing;
        // Seed 404, trip 19. Both outlets stepped inside when a drive
        // turned across the lane before the next burst.
        if (Size > 2)
        {
            const auto Velocity = M.A[I].Velocity;
            M.A[I].Velocity = Across(Unit(Rim - M.A[I].P)) * M.Speed(I);
            for (int J : M.Teammates(I))
                M.A[J].P = M.A[I].P - Unit(Rim) * M.T.Partner.SpaceM + V2(0, J == W ? -1 : 1);
            for (int J : M.Teammates(I))
            {
                M.A[J].Route = ERoute::Flash;
                M.A[J].Destination = Rim;
                M.Decide(J, M, 1 / M.T.Decision.Hz);
                TestTrue(TEXT("Split trailers through a change of direction"),
                    M.A[J].Route == ERoute::Space && Gap(M.Plans[J].Target, Rim) > M.ThreeLine());
            }
            M.A[I].Velocity = Velocity;
        }
        auto &P = M.A[W];
        P.Route = ERoute::Roll;
        P.RouteTime = M.T.Partner.CutS;
        P.Cool = M.T.Partner.CutCooldownS;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("Keep the live roll beside the driver"),
            P.Route == ERoute::Roll && Gap(P.Destination, Rim) <= M.T.Defense.HelpInM);
        P.Cool = P.RouteTime = 0;
        if (Size > 2)
        {
            // Both shooters below the ball on the same side. The inside
            // outlet must leave the block before circling to the far wing.
            P.P = Rim + V2(0, -2);
            M.A[W + 1].P = Rim + V2(0, -5);
            Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
            TestTrue(TEXT("Never cross the rim to get to the far slot"),
                M.Plans[W].Target.Y < P.P.Y && Gap(M.Plans[W].Target, Rim) > M.ThreeLine());
        }
        M.Data[W].Range = 30;
        P.P = Rim + V2(0, -2);
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("Being a big alone is not permission to cut"), P.Route == ERoute::Space);
        auto &Help = M.Audit.Help;
        Help.Id = M.Id;
        Help.Handler = I;
        Help.Helper = P.Mark;
        Help.Vacated = W;
        Help.Until = M.Live + 1;
        M.A[P.Mark].P = M.A[I].P;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("Finish behind the helper who left you"), P.Route == ERoute::Backdoor);
        M.Data[W].Range = 98;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("The same rotation frees a shooter outside"), P.Route == ERoute::Space &&
            Gap(M.Plans[W].Target, Rim) > M.ThreeLine());

        // Seed 404, trip 21. A wide first step heads toward the baseline
        // before turning in. A shooter at the elbow must not follow it in.
        Help = {};
        M.A[I].P = Rim - Unit(Rim) * 5.3 + V2(0, 4.6);
        M.A[I].Velocity = Unit(Rim) * 3. + V2(0, 3.);
        P.P = Rim - Unit(Rim) * 6.;
        P.Velocity = Unit(Rim) * M.Speed(W);
        P.Route = ERoute::Flash;
        TestFalse(TEXT("Wide first step precedes the radial drive"), Driving(M));
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("Clear early on the baseline turn"), P.Route == ERoute::Space &&
            Gap(M.Plans[W].Target, Rim) > M.ThreeLine());

        // Seed 73 trip 3. A recovery above the arc precedes the drive.
        M.A[I].P = Rim - Unit(Rim) * 8.4;
        M.A[I].Caught = 0;
        M.Passer = -1;
        M.A[I].Velocity = {};
        P.P = Rim - Unit(Rim) * 3.1 + V2(0, -2.97);
        P.Velocity = {};
        P.Route = ERoute::Flash;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("A wide outlet stays out on a high recovery"),
            P.Route == ERoute::Space && M.Plans[W].Target.Y < P.P.Y);

        // A second outlet can be in the path before the guard turns the
        // corner. Clear on the set, without relying on a downhill sample.
        M.A[I].Caught = M.T.Partner.ProbeS;
        P.P = Rim - Unit(Rim) * M.T.Defense.HelpOutM;
        P.Route = ERoute::Flash;
        TestTrue(TEXT("Clear the middle before the burst"),
            !Driving(M) && SpaceDrive(M, FPlanRead(M, W), {}) &&
            P.Route == ERoute::Space && Gap(M.Plans[W].Target, Rim) > M.ThreeLine());
        M.BlockedAttempt = true;
        TestFalse(TEXT("Keep the outlet after a swat"), SpaceDrive(M, FPlanRead(M, W), {}));
        M.BlockedAttempt = false;

        // A stationary gather at the block is not a request for a pick.
        P.Velocity = {};
        M.A[I].P = Rim - Unit(Rim) * 2;
        M.A[I].Velocity = {};
        Help = {};
        P.Route = ERoute::Approach;
        Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        TestTrue(TEXT("A gather keeps the shooter away from the block"), P.Route == ERoute::Space &&
            Gap(M.Plans[W].Target, Rim) > M.ThreeLine());
        M.Plans[W].CalledPick = true;
        TestFalse(TEXT("A human pick call still owns the screener"), SpaceDrive(M, FPlanRead(M, W), {}));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOffAxisTest, "T3.Policy.DriveKick.OffAxis",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOffAxisTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (bool Human : {false, true})
    {
        FMatch M;
        DriveCourt(M, 3, Side);
        const int I = M.Owner, W = I + 1, J = M.A[W].Mark;
        if (Human) M.Selected = I;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        auto &H = M.A[I];
        auto &Q = M.A[W];
        auto &N = M.Plans[W];
        N.Id = M.Id;
        N.Owner = I;
        N.Phase = M.Phase;
        N.Selected = M.Selected; // Support is called directly, outside Decide.
        H.P = Rim - In * 2.5;
        H.Velocity = In * M.Speed(I);
        Q.P = Q.Prev = Rim - In * 4.6 + V2(0, 5);
        M.A[I + 2].P = Rim - In * 3.5 + V2(0, -5.8);
        H.Face = Unit(Q.P - H.P);
        // 42 trip 1: the coasting lane is visible before the trade, but
        // the receiver's mark can already reach the ordinary feed.
        {
            FMatch Early = M;
            auto &Guard = Early.A[J];
            auto &Wing = Early.A[W];
            auto &Plan = Early.Plans[W];
            auto &Point = Early.A[H.Mark];
            Point.P = Point.Prev = Rim;
            Wing.Route = ERoute::Space;
            V2 Normal = Across(H.Face);
            if ((Normal | In) < 0) Normal = -Normal;
            Guard.P = Guard.Prev = (H.P + Q.P) * .5 + Normal * (Early.PickReach(I, J) + .2);
            Guard.Face = Unit(H.P - Guard.P);
            const FPlanRead DriverRead(Early, I), WingRead(Early, W);
            const auto Before = DriverRead.DeliveryTo(W);
            TestTrue(TEXT("Visible ground lane fails the full sweep or risk cap"),
                Before.LiveLane && !Before.ExchangeLane && Before.Read.Rival == J);
            TestTrue(TEXT("Receiver adjusts before the trade"), SpaceDrive(Early, WingRead, {}));
            FOutletProbe Better{J, Plan.Target};
            const auto After = DriverRead.DeliveryTo(W, false, &Better);
            UE_LOG(LogTemp, Display, TEXT("ARC_POCKET side=%d human=%d clear=%.4f plant=%.4f risk=%.4f next=%.4f shift=%.3f"),
                Side, int(Human), Before.Read.ClearM, Better.HelperM, Before.Read.Risk, Better.Risk, Gap(Q.P, Plan.Target));
            TestTrue(TEXT("Safer same-side receiver spot with no reserved help step"),
                After.ExchangeLane && After.Open && Better.HelperM > Before.Read.ClearM &&
                Better.Risk < Before.Read.Risk && Plan.Target.Y * Q.P.Y > 0 &&
                Gap(Q.P, Plan.Target) <= Early.T.Partner.VInM && LineGap(Rim, Q.P, Plan.Target) >= Early.ThreeLine() &&
                Plan.ArcStep.At < 0 && !Plan.FeedFacing.IsNearlyZero());
            TestFalse(TEXT("The hypothetical plant never clears the actual throw"), DriverRead.DeliveryTo(W).ExchangeLane);
            Wing.Route = ERoute::Set;
            TestFalse(TEXT("Leave an active screen alone"), SpaceDrive(Early, WingRead, {}));
            Wing.Route = ERoute::Space;
            Guard.P = Guard.Prev = -Rim;
            TestTrue(TEXT("Hold an already safe lane"), DriverRead.DeliveryTo(W).ExchangeLane &&
                SpaceDrive(Early, WingRead, {}) && Plan.Target == Q.P);
        }
        auto &Helper = M.A[J];
        Helper.P = Helper.Prev = (H.P + Q.P) * .5 + In * .9;
        Helper.Face = Unit(H.P - Helper.P);
        auto &Help = M.Audit.Help;
        Help.Id = M.Id;
        Help.Handler = I;
        Help.Pending = J;
        Help.Until = M.Live + 1;
        const auto Read = [&]() {
            Support(M, FPlanRead(M, W), 1 / M.T.Decision.Hz);
        };
        Read();
        TestTrue(TEXT("A pending rotation cannot start the lift"), N.ArcStep.At < 0);
        Help.Pending = -1;
        Help.Helper = J;
        Help.Vacated = W;
        Read();
        const V2 Start = Q.P, Plant = N.Target;
        const auto &B = M.T.Partner;
        const V2 Axis = Unit(Helper.P - H.P);
        TestTrue(TEXT("Commit on the help read and move away from the passing axis"),
            N.ArcStep.At == M.Live && N.ArcStep.Helper == J &&
            FMath::Abs((Plant - H.P) ^ Axis) > FMath::Abs((Start - H.P) ^ Axis));
        TestTrue(TEXT("Short chord stays behind the arc"),
            Gap(Start, Plant) >= B.VOutM - M.T.Decision.ArrivalM && Gap(Start, Plant) <= B.VInM &&
            LineGap(Rim, Start, Plant) >= M.ThreeLine());
        const FPlanRead Driver(M, I);
        FOutletProbe Hold{J, Start}, Move{J, Plant};
        Driver.DeliveryTo(W, false, &Hold);
        Driver.DeliveryTo(W, false, &Move);
        TestTrue(TEXT("The same projected sweep improves without raising risk"),
            Move.HelperM > Hold.HelperM && Move.Risk <= Hold.Risk);
        const float Dt = 1 / M.T.Verification.SimulationHz;
        const int Frames = FMath::RoundToInt(B.VInS / Dt);
        for (int Frame = 0; Frame < Frames; ++Frame)
        {
            const auto Cmd = M.Steer(W, Dt);
            Q.Velocity = M.Motor(W, Q.Velocity, Cmd.Move * M.Speed(W, Cmd.Turbo), Dt);
            Q.Prev = Q.P;
            Q.P += Q.Velocity * Dt;
            M.Live += Dt;
            if (Frame == Frames / 2)
            {
                Read();
                TestTrue(TEXT("A continuing rotation does not issue another step"), N.Target == Plant);
            }
        }
        UE_LOG(LogTemp, Display, TEXT("OFF_AXIS side=%d human=%d stayM=%.4f plantM=%.4f moveM=%.3f span=%.3f left=%.3f targetM=%.3f arrivalM=%.3f speed=%.3f"),
            Side, int(Human), Hold.HelperM, Move.HelperM, Gap(Start, Q.P), M.Live-N.ArcStep.At,
            Gap(Q.P, Plant), Gap(Start, Plant), M.T.Decision.ArrivalM, Q.Velocity.Size());
        TestTrue(TEXT("Reach the plant under the normal motor"), Gap(Q.P, Plant) <= M.T.Decision.ArrivalM);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaintValueTest, "T3.Policy.Advantage.PaintValue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPaintValueTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    DriveCourt(M,3,0);
    auto& H=M.A[M.Owner];
    H.P=H.Prev=M.Ball=M.Rim(0)-Unit(M.Rim(0))*1.8;
    H.Face=Unit(M.Rim(0));
    H.Velocity={};
    FCommands Press;
    float Hold=0;
    TestTrue(TEXT("Open lane has a finish"),TakeOpenPaint(FPlanRead(M,M.Owner),Press,Hold));
    const auto Shot=FPlanRead(M,M.Owner).Look(Press,Hold);
    for (int K=1;K<M.T.Shot.EvByTimeS.Num();K+=2)
        M.T.Shot.EvByTimeS[K]=Shot.EV+.01f;
    Press={};
    Hold=0;
    TestFalse(TEXT("Open lane cannot bypass the shot floor"),TakeOpenPaint(FPlanRead(M,M.Owner),Press,Hold));
    TestFalse(TEXT("Declined look leaves no shot command"),Press.Shoot);
    M.Clock=M.T.Shot.DesperationBelowS-.1f;
    TestTrue(TEXT("A late clock keeps the reachable finish"),TakeOpenPaint(FPlanRead(M,M.Owner),Press,Hold));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaintSmokeTest, "T3.Policy.Advantage.PaintSmoke",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPaintSmokeTest::RunTest(const FString &)
{
    const FName Lineup[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    FMatch M;
    M.Start(-1,119,Lineup,60,true,TEXT("Solstice"),3);
    M.Harness=true;
    M.ConfigureQuickMatch();
    for (int Tick=0;Tick<4200 && M.Phase!=EPlay::Final;++Tick)
        M.Step(1.f/60,{});
    TestTrue(TEXT("Smoke reaches the horn with shot decisions"),M.Phase==EPlay::Final && M.Audit.Shots>0);
    TestTrue(TEXT("Early shots meet the existing EV floor"),M.Audit.Low<=M.T.Verification.MaxLowEV);
    TestTrue(TEXT("No avoidable heave"),M.Audit.Hopeless<=M.T.Verification.MaxHopelessThrees);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenPaintTest, "T3.Policy.Advantage.OpenPaint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOpenPaintTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (int Slot : {1, 2})
    for (bool Wall : {false, true})
    {
        FMatch M;
        DriveCourt(M,3,Side);
        const int I = M.Owner, Shooter = I + Slot, Helper = M.A[Shooter].Mark;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        auto &H = M.A[I];
        H.P = H.Prev = M.Ball = Rim - In * 1.1;
        H.Velocity = {};
        auto &Wing = M.A[Shooter];
        Wing.P = Wing.Prev = Rim - In * 3.5 + V2(0,5.8);
        H.Face = Unit(Wing.P - H.P);
        M.A[I + 3 - Slot].Lock = M.Clock;
        auto &D = M.A[Helper];
        // Compare a stationary half-court touch and a clear break with a
        // stale trade. Move the helper into the lane for each control.
        const V2 Clear = Slot == 1 ? Rim : H.P - In;
        D.P = D.Prev = Wall ? Rim - V2(0,.4) : Clear - V2(0,2.5);
        D.Face = Unit(H.P - D.P);
        if (Wall || Slot == 2)
        {
            auto &Help = M.Audit.Help;
            Help.Id = M.Id;
            Help.Handler = I;
            Help.Helper = Helper;
            Help.Vacated = Shooter;
            Help.Until = M.Live + 1;
        }

        const auto Feed = FPlanRead(M,I).DeliveryTo(Shooter);
        TestTrue(TEXT("The open three is available on the same legal passing lane"),
            OpenOutlet(M,Shooter) && M.BeyondThree(Gap(Wing.P,Rim),Wing.P.Y) &&
            Feed.ExchangeLane && !Feed.Unsafe && Feed.KickEV > 0);
        TestTrue(TEXT("Only a real rotation closes the finish"),
            M.Breakaway(I) == (!Wall && Slot == 2) && OpenFinish(M) == !Wall);
        M.Decide(I,M,1.f/M.T.Decision.Hz);
        const float Step = 1.f/M.T.Verification.SimulationHz;
        const auto C = M.Steer(I,Step);
        if (Wall)
        {
            TestTrue(TEXT("The rim protector leaves a clean kick to the vacated shooter"),
                C.Pass && !C.Shoot && !C.Lob && C.PassTarget == Shooter);
        }
        else
        {
            TestTrue(TEXT("Take the open finish on the first decision even with a stale help tag"),
                C.Shoot && !C.Pass && M.Plans[I].Hold >= M.T.ReadTime);
            M.Act(I,C,Step);
            TestTrue(TEXT("The press actually starts a rim gather"),
                (H.Hold > 0 || H.Lay > 0) && (H.Finish == EFinish::Auto ||
                 H.Finish == EFinish::Power || H.Finish == EFinish::Lay));
        }
    }
    // The cutter receives outside the close-shot band but inside the
    // open finish envelope. Do not wait for another on-ball planner tick.
    for (int Side : {0, 1})
    {
        FMatch M;
        DriveCourt(M,3,Side);
        const int I = M.Owner;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        auto &H = M.A[I];
        H.P = H.Prev = M.Ball = Rim - In * ((M.T.Close + M.T.DunkRadius) * .5);
        H.Velocity = In * M.Speed(I);
        M.Passer = I+1;
        M.ThreatState.Move = TripleThreat::EMove::Catch;
        M.A[I+2].P = M.A[I+2].Prev = Rim - In * 3.5 + V2(0,5.8);
        const float Dt = 1.f/M.T.Verification.SimulationHz;
        FCommands C;
        TestTrue(TEXT("Open cutter sees the wing outside the close-shot band"),
            OpenFinish(M) && Gap(H.P,Rim) > M.T.Close && OpenOutlet(M,I+2));
        TestTrue(TEXT("The catch itself delivers the rim press"),
            TripleThreat::Resolve(M,I,C,Dt) && C.Shoot && C.Turbo && !C.Pass && (C.Move|In)>.9);
        M.Act(I,C,Dt);
        TestTrue(TEXT("The moving receipt starts a finish without a second decision"),
            M.Phase==EPlay::Dunk || ((H.Hold>0 || H.Lay>0) && H.RimFinish()));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoringOutletTest, "T3.Policy.DriveKick.ScoringOutlet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScoringOutletTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0, 1})
    for (int Slot : {1, 2})
    {
        FMatch M;
        DriveCourt(M, 3, Side);
        const int I = M.Owner, Shooter = I + Slot, First = I + 3 - Slot;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        auto &H = M.A[I];
        H.P = Rim - In * 4.;
        H.Velocity = In * M.Speed(I);
        M.A[Shooter].P = Rim - In * 3.5 + V2(0, 5.8);
        M.A[First].P = Rim - In * 3.5 + V2(0, -5.8);
        H.Face = Unit(M.A[Shooter].P - H.P);
        auto &Help = M.Audit.Help;
        Help.Id = M.Id;
        Help.Handler = I;
        Help.Vacated = First;
        Help.Helper = M.A[First].Mark;
        Help.Until = M.Live + 1;
        auto &Tag = M.A[Help.Helper];
        Tag.Prev = Tag.P = Rim;
        auto &Deny = M.A[H.Mark];
        Deny.Prev = Deny.P = (H.P + M.A[First].P) * .5;
        Deny.Face = Unit(H.P - Deny.P);
        const FPlanRead R(M, I);
        const V2 Mid = (H.P + M.A[Shooter].P) * .5;
        const V2 Along = Unit(M.A[Shooter].P - H.P), Normal = Across(Along);
        TestTrue(TEXT("Only the inbound component closes a passing lane"),
            FMath::IsNearlyEqual(LaneClosingSpeed(H.P,M.A[Shooter].P,Mid+Normal,Along*4. - Normal*2.),2.) &&
            LaneClosingSpeed(H.P,M.A[Shooter].P,Mid+Normal,Normal*5.) == 0 &&
            FMath::IsNearlyZero(LaneClosingSpeed(H.P,M.A[Shooter].P,Mid+Normal,Along*5.)));
        TestTrue(TEXT("Closing past the segment is measured from its near endpoint"),
            FMath::IsNearlyEqual(LaneClosingSpeed(H.P,M.A[Shooter].P,H.P-Along,Along*4.),4.));
        const auto Arc = R.DeliveryTo(Shooter);
        TestTrue(TEXT("The far arc can score before the clock"),
            Arc.ExchangeLane && !Arc.Risk && Arc.ArcCatch && Arc.OpenPoints == M.T.Outside &&
            Arc.KickEV == Arc.OpenEV && Arc.KickEV > 0);
        {
            // A marginal but legal exchange can win against a double.
            // Keep all other outlets unavailable to isolate the pass price.
            FMatch Shell = M;
            Shell.A[First].Lock = Shell.Clock;
            const FPlanRead Price(Shell,I);
            auto Edge = Arc;
            Edge.OpenPoints = 0;
            Edge.ArcCatch = false;
            Edge.Risk = M.T.Pass.MaxRisk * .5f;
            Edge.KickEV = Arc.OpenEV * (1 - Edge.Risk);
            TestEqual(TEXT("A positive open three within the risk budget can beat help"),
                ScoringOutlet(Price,Edge,Shooter),Shooter);
            FLook Two;
            Two.Points = M.T.Inside;
            Two.Contested = true;
            Two.Utility = Two.EV = 1.25f;
            TestTrue(TEXT("Use the net swing value against a contested two"),
                BeatsContestedTwo(1.35f,Two,M.T.Inside) && !BeatsContestedTwo(1.2f,Two,M.T.Inside));
            Two.Contested = false;
            TestFalse(TEXT("No preference over a clear finish"),BeatsContestedTwo(1.35f,Two,M.T.Inside));
            Edge.ExchangeLane = false;
            TestEqual(TEXT("A live lane alone never authorizes the kick"),
                ScoringOutlet(Price,Edge,Shooter),-1);
            Edge.ExchangeLane = true;
            Edge.Risk = M.T.Pass.MaxRisk + .01f;
            TestEqual(TEXT("The pass ceiling still binds"),
                ScoringOutlet(Price,Edge,Shooter),-1);
        }
        const auto Denied = R.DeliveryTo(First);
        TestFalse(TEXT("The helper's original assignment is denied"), Denied.ExchangeLane);
        TestTrue(TEXT("Price an open vacated shooter even behind a real interception"),
            Denied.Read.SpotEV > 0 && Denied.Value < 0 && Denied.VacatedValue(M)==0);
        {
            FMatch Trade = M;
            Trade.Audit.Help.Vacated = Shooter;
            Trade.Audit.Help.Helper = Trade.A[Shooter].Mark;
            Trade.A[First].Lock = Trade.Clock;
            Trade.A[I].P = Trade.A[I].Prev = Trade.Ball = Rim - In * 5.;
            Trade.A[I].Face = Unit(Trade.A[Shooter].P - Trade.Ball);
            for (int J : Trade.Opponents(I))
                Trade.A[J].Prev = Trade.A[J].P = Rim - In * (J - Trade.First(1-Side)) - V2(0,4);
            Trade.Plans[I] = {};
            auto Edge = Advantage(Trade,I);
            Edge.Beaten = true;
            const FPlanRead Driver(Trade,I);
            const auto Wing = Driver.DeliveryTo(Shooter);
            TestTrue(TEXT("Open lane beyond the finish with a real help trade"),
                Edge.Receiver==Shooter && !Trade.Breakaway(I) && !OpenFinish(Trade) &&
                ClearRimRun(Driver) && Wing.Read.SpotEV>0 && Wing.ExchangeLane && Wing.VacatedValue(Trade)>0);
            TestTrue(TEXT("A beaten hip alone cannot skip the vacated shooter"),
                PlayAdvantage(Trade,Driver,Edge) && Trade.Plans[I].Edge.Pass &&
                Trade.Plans[I].Edge.PassTarget==Shooter);
            Trade.Audit.Help.Until = Trade.Live;
            TestTrue(TEXT("Expired help has no reserved quote"),Driver.DeliveryTo(Shooter).Read.SpotEV < 0);
        }
        TestTrue(TEXT("Physical veto identifies a real hand rather than a stale hip"),
            FCString::Strcmp(Denied.Read.Reason,TEXT("contact")) == 0 && Denied.Read.Rival == H.Mark &&
            Denied.Read.Motion >= 0 && Denied.Read.ClearM <= 0);
        auto &N = M.Plans[I];
        TestTrue(TEXT("A rotation finds the scoring outlet beyond the denied pass"),
            PlayAdvantage(M, R, Advantage(M, I)) && N.Edge.Pass && N.Edge.PassTarget == Shooter);
        // A second defender can arrive before the formal mark trade.
        // Both defenders are on the opposite side from the scoring wing.
        {
            FMatch Trap = M;
            Trap.Audit.Help = {};
            Trap.Audit.KickId = -1;
            Trap.Plans[I] = {};
            Trap.Ball = H.P;
            // The locked double can no longer sweep either passing lane.
            // Keep just the intended wing eligible in both slot orders.
            Trap.A[First].Lock = Trap.Clock;
            for (int J : {H.Mark, Help.Helper})
            {
                auto &D = Trap.A[J];
                D.Prev = D.P = H.P + In * (J == H.Mark ? .6 : -.6) - V2(0,.8);
                D.Face = Unit(H.P - D.P);
                D.Lock = 1.5f;
            }
            const FPlanRead DoubleRead(Trap,I);
            // Recovery blocks a lane sweep, but both bodies still crowd the release.
            const auto PressuredFeed = DoubleRead.DeliveryTo(Shooter);
            TestTrue(TEXT("The double leaves a profitable arc catch after release pressure"),
                Crowded(Trap,I,Trap.T.Pass.PressureM) && PressuredFeed.ExchangeLane && !PressuredFeed.Unsafe &&
                PressuredFeed.Value >= 0 && PressuredFeed.Risk > 0 && PressuredFeed.Risk <= Trap.T.Pass.MaxRisk &&
                PressuredFeed.KickEV > 0 && !PressuredFeed.ArcCatch);
            TestEqual(TEXT("There is exactly one scoring outlet against this double"),
                ScoringOutlet(DoubleRead,DoubleRead.Delivery(),-1),Shooter);
            TestTrue(TEXT("The driver finds the shooter without a help tag"),
                PlayAdvantage(Trap,DoubleRead,Advantage(Trap,I)) && Trap.Plans[I].Edge.Pass &&
                Trap.Plans[I].Edge.PassTarget == Shooter);
        }
        // Same receiving lane before an ordinary set has delivered the
        // ball. The holder is too deep for a shot and no helper is tagged.
        {
            FMatch Setup = M;
            Setup.Audit.Help = {};
            Setup.Audit.KickId = -1;
            Setup.Plans[I] = {};
            auto &Point = Setup.A[I];
            Point.P = Point.Prev = Rim - In * 8.5;
            Point.Velocity = {};
            Point.Face = Unit(Setup.A[Shooter].P - Point.P);
            Setup.Ball = Point.P;
            auto &Call = Setup.Audit.Set;
            Call.Trip = Setup.Id;
            Call.Phase = Call.Index = 0;
            Call.Slots[0] = I;
            Call.Slots[1] = Shooter;
            Call.Slots[2] = First;
            auto &Guard = Setup.A[Point.Mark];
            Guard.Prev = Guard.P = (Point.P + Setup.A[First].P) * .5;
            Guard.Face = Unit(Point.P - Guard.P);
            const FPlanRead Entry(Setup,I);
            TestEqual(TEXT("An untagged wing can score during formation"),
                ScoringOutlet(Entry, Entry.Delivery(), -1), Shooter);
            TestTrue(TEXT("Pass before the set can consume the window"),
                TakeOpenShooter(Setup,Entry) && Setup.Plans[I].Edge.Pass &&
                Setup.Plans[I].Edge.PassTarget == Shooter && Call.Phase < 0);
        }
        {
            FMatch ArcRead = M;
            ArcRead.Audit.Help = {};
            ArcRead.Audit.KickId = -1;
            ArcRead.Plans[I] = {};
            ArcRead.A[I].P = ArcRead.A[I].Prev = ArcRead.Ball = Rim - In * 6.6;
            ArcRead.A[I].Velocity = {};
            ArcRead.A[I].Face = In;
            ArcRead.A[First].Lock = ArcRead.A[Shooter].Lock = ArcRead.Clock;
            for (int D : ArcRead.Opponents(I)) ArcRead.A[D].P = ArcRead.A[D].Prev = Rim;
            TestTrue(TEXT("A set cannot consume a shooter's first open three"),
                TakeOpenShooter(ArcRead,FPlanRead(ArcRead,I)) && ArcRead.Plans[I].Edge.Shoot &&
                ArcRead.Plans[I].Hold >= ArcRead.T.ReadTime);
            ArcRead.Plans[I] = {};
            for (int D : ArcRead.Opponents(I)) ArcRead.A[D].P = ArcRead.A[D].Prev = ArcRead.Rim(1-Side);
            TestFalse(TEXT("All defenders behind still means a breakaway"),
                TakeOpenShooter(ArcRead,FPlanRead(ArcRead,I)));
        }
        auto &Rotate = M.A[M.A[Shooter].Mark];
        Rotate.Prev = Rotate.P = (H.P + M.A[Shooter].P) * .5;
        Rotate.Face = Unit(H.P - Rotate.P);
        TestEqual(TEXT("Neither hand in the lane can be ignored"),
            ScoringOutlet(R, R.Delivery(), First), -1);

        for (int J : M.Opponents(I)) M.A[J].Prev = M.A[J].P = M.Rim(1 - Side);
        H.P = Rim - In * (M.T.DunkRadius - M.T.Decision.ArrivalM);
        H.Face = In;
        N = {};
        TestTrue(TEXT("A stale rotation cannot replace the clear rim"),
            OpenFinish(M) && PlayAdvantage(M, R, Advantage(M, I)) && N.Edge.Shoot && !N.Edge.Pass);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDriveKickTest, "T3.Policy.DriveKick.Read",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDriveKickTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    for (int Slot = 1; Slot < Size; ++Slot)
    {
        FMatch M;
        DriveCourt(M, Size, Side);
        const int I = M.Owner, To = I + Slot, J = M.A[To].Mark;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        auto &H = M.A[I];
        H.P = Rim - In * (M.T.DunkRadius - M.T.Decision.ArrivalM);
        H.Velocity = In * M.Speed(I);
        auto &N = M.Plans[I];
        TestTrue(TEXT("No help means a finish"), PlayAdvantage(M, FPlanRead(M, I), Advantage(M, I)) &&
            N.Edge.Shoot && !N.Edge.Pass);
        N = {};
        auto &Help = M.Audit.Help;
        Help.Id = M.Id;
        Help.Handler = I;
        Help.Point = H.Mark;
        Help.Pending = J;
        Help.Until = M.Live + 1;
        auto &Q = M.A[J];
        Q.P = H.P + In * 1.5;
        M.A[To].P = Rim - In * 3.5 + V2(0, -5.8);
        Q.Velocity = -In * M.Speed(J);
        TestTrue(TEXT("A queued rotation leaves assignments intact"), Advantage(M, I).Receiver < 0);
        Help.Pending = -1;
        Help.Helper = J;
        Q.Velocity = Unit(H.P - Q.P + V2(0, 1.5)) * M.Speed(J, true);
        TestEqual(TEXT("A moving helper can free a shooter before the trade"), Advantage(M, I).Receiver, To);
        Help.Vacated = To;
        // The helper now guards the rim from the opposite shoulder.
        // Both observed hips must leave the swept pass lane clear.
        Q.Prev = Q.P = Rim + V2(0, M.T.Partner.LaneClearM);
        Q.Velocity = {};
        H.Face = Unit(M.A[To].P - H.P);
        M.Passer = To;
        H.Caught = 0;
        TestFalse(TEXT("Rim protection closes the finish"), OpenFinish(M));
        const auto Return = FPlanRead(M, I).DeliveryTo(To);
        TestTrue(TEXT("The return clears both observed hips"), Return.Open && !Return.Risk && Return.LiveLane);
        const V2 SafeHip = Q.P;
        Q.Prev = H.P;
        TestTrue(TEXT("A helper who already ran through the lane cannot pick from the old hip"),
            FPlanRead(M, I).DeliveryTo(To).LiveLane);
        // A past hip at release cannot intercept at two locations. The
        // same hand at the current position below must still veto the pass.
        const V2 LeadPoint = M.Lead(M.A[To]);
        const bool Bounce = M.IsBouncePass(I, LeadPoint);
        Q.Prev = FMath::Lerp(H.P, LeadPoint, M.PickWindows(false, Bounce, false)[0]);
        const auto Swept = FPlanRead(M, I).DeliveryTo(To);
        TestTrue(TEXT("Old hip alone cannot deny a projected scoring lane"),
                 Swept.LiveLane && Swept.ExchangeLane && Swept.KickEV > 0);
        TestTrue(TEXT("Real help still frees the wing"),
            PlayAdvantage(M,FPlanRead(M,I),Advantage(M,I)) && N.Edge.Pass && N.Edge.PassTarget == To);
        N = {};
        Q.Prev = Q.P = (H.P + M.A[To].P) * .5;
        Q.Face = Unit(H.P - Q.P);
        TestFalse(TEXT("An open shooter cannot excuse a hand in the pass lane"),
            FPlanRead(M, I).DeliveryTo(To).LiveLane);
        Q.Prev = Q.P = SafeHip;
        Q.Face = -In;
        TestTrue(TEXT("Actual help permits a safe return to either outlet"),
            PlayAdvantage(M, FPlanRead(M, I), Advantage(M, I)) && N.Edge.Pass && N.Edge.PassTarget == To);
        M.Phase = EPlay::Pass;
        M.Origin = H.P;
        M.Goal = M.A[To].P;
        M.PassReceiver = To;
        M.Decide(I, M, 1 / M.T.Decision.Hz);
        TestTrue(TEXT("The old handler clears the paint during flight"),
            N.Run && Gap(N.Target, Rim) > M.ThreeLine());
        M.Gain(To);
        Help = {};
        Q.Prev = Q.P = M.Rim(1 - Side);
        for (int K : M.Teammates(To)) M.A[K].P = M.Rim(1 - Side);
        // With all three defenders behind the ball the receiver has a clear run.
        FCommands Exit;
        TestTrue(TEXT("An uncontested rim wins over a kick-out jumper"),
            IsKickCatch(M, To) && M.Breakaway(To) &&
            TripleThreat::Choose(M, To, Exit) == TripleThreat::EMove::Rip);

        // Put only the helper back at the rim. The same wing is still open.
        Q.Prev = Q.P = Rim;
        TestTrue(TEXT("Take the open kick catch on the first decision"),
            IsKickCatch(M, To) && !M.Breakaway(To) &&
            PlayAdvantage(M, FPlanRead(M, To), Advantage(M, To)) && M.Plans[To].Edge.Shoot &&
            M.Choose(To, M.Plans[To].Edge) == EFinish::Jumper);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDriveOutletTest, "T3.Policy.DriveKick.Advance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDriveOutletTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    {
        FMatch M;
        DriveCourt(M, Size, Side);
        const int I = M.Owner, To = I + 1;
        const V2 Forward = Unit(M.Rim(Side));
        M.A[I].P = -Forward * 3.;
        M.A[To].P = Forward * 3.;
        M.Transition = M.Live;
        auto &N = M.Plans[I];
        N.Edge.Pass = true;
        N.Edge.PassTarget = To;
        N.Edge.Move = Forward;
        const FPlanRead R(M, I);
        TestTrue(TEXT("Both runners have beaten the defense"),
            M.Breakaway(I) && R.DeliveryTo(To).Mandatory);
        TestTrue(TEXT("Preserve the checked advance from the backcourt"),
            !AttackBreakaway(M, R) && N.Edge.Pass && N.Edge.PassTarget == To);

        M.A[I].P = Forward * 4.;
        M.A[I].Fuel = 0; // Test the drive itself, outside automatic takeoff range.
        TestTrue(TEXT("Once ahead of the runner, take the ball to the rim"),
            AttackBreakaway(M, R) && !N.Edge.Pass && N.Target == R.Hoop);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDriveShortClockTest, "T3.Policy.DriveKick.ShortClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDriveShortClockTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    // The original 119 and 97 possessions began with 2.467 and 1.667 s.
    // Both ended with a 5% three at 0.467 s. Keep the score and clock
    // pressure, then offer or deny a safe upcourt shooter on the first read.
    constexpr int Size = 3;
    for (int Side : {0, 1})
    for (bool OneScore : {false, true})
    {
        FMatch M;
        DriveCourt(M, Size, Side);
        const int I = M.Owner, To = I + 1;
        const V2 Rim = M.Rim(Side), Axis = Unit(Rim);
        M.Time = OneScore ? 1.667f : 2.467f;
        M.Live = 180 - M.Time;
        M.Clock = M.T.Possession;
        M.Score[Side] = OneScore ? 13 : 6;
        M.Score[1 - Side] = OneScore ? 14 : 10;
        M.A[I].P = M.A[I].Prev = -Axis * 3.;
        M.A[To].P = M.A[To].Prev = Rim - Axis * M.T.Partner.SetRangeM;
        for (int J : M.Teammates(I))
            if (J != To) M.A[J].Lock = M.Time;
        const FPlanRead R(M, I);
        auto &N = M.Plans[I];
        const auto Feed = R.DeliveryTo(To);
        // The planted receiver gets the flight, perception and a full decision
        // tick charged before pricing the same clock-limited shot as live play.
        FMatch Catch = M;
        const float Elapsed = Feed.Flight + M.T.Decision.PerceptionS + 1.f / M.T.Decision.Hz;
        Catch.Live += Elapsed;
        Catch.Time -= Elapsed;
        Catch.Clock -= Elapsed;
        Catch.Passer = I;
        Catch.Owner = To;
        Catch.Ball = Catch.A[To].P = Catch.A[To].Prev = Feed.End;
        Catch.A[To].Caught = 0;
        const auto Jumper = FPlanRead(Catch, To).CatchJumper();
        TestTrue(TEXT("The outlet leaves enough time for the catch and release"),
            Feed.Open && !Feed.Risk && Feed.Flight > 0 && Jumper.Cmd.Shoot &&
            Jumper.Hold >= M.T.ReadTime && Jumper.EV > 0 && !Jumper.Hopeless &&
            Jumper.Release + M.T.Decision.ReleaseMarginS <= Deadline(Catch) + UE_KINDA_SMALL_NUMBER);
        Attack(M, R);
        AttackBreakaway(M, R);
        TestTrue(TEXT("Advance on the first read while the shooter is open"),
            N.Edge.Pass && N.Edge.PassTarget == To && !N.Edge.Shoot);

        N = {};
        M.A[To].Lock = M.Time;
        Attack(M, R);
        TestTrue(TEXT("Use the remaining strides when there is no outlet"),
            N.Run && N.Urgent && !N.Edge.Pass && !N.Edge.Shoot && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim));
        N = {};
        M.Time = .467f;
        Attack(M, R);
        TestTrue(TEXT("From the backcourt, protect and advance even down one at the horn"),
            !N.Edge.Shoot && !N.Edge.Pass && N.Run && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim));
        if (OneScore)
        {
            N = {};
            M.A[I].P = M.A[I].Prev = Rim - Axis * (M.ThreeLine() - .6);
            M.A[I].Velocity = {};
            M.Ball = M.A[I].P;
            FCommands Press;
            Press.Shoot = true;
            const auto Legal = R.Look(Press);
            TestTrue(TEXT("A reachable two wins with this same clock"),
                Legal.Points == M.T.Inside && Legal.EV > 0 && !Legal.Hopeless &&
                Legal.Release + M.T.Decision.ReleaseMarginS <= M.Time);
            Attack(M, R);
            const auto Taken = R.Look(N.Edge, N.Hold);
            TestTrue(TEXT("Take the winning press before the horn"),
                N.Edge.Shoot && !Taken.Hopeless && Taken.EV > 0 &&
                Taken.Release + M.T.Decision.ReleaseMarginS <= M.Time);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDriveHornTest, "T3.Policy.DriveKick.LastStride",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDriveHornTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0, 1})
    {
        FMatch M;
        DriveCourt(M, Size, Side);
        const int I = M.Owner;
        const V2 Rim = M.Rim(Side);
        M.A[I].P = Rim - Unit(Rim) * (2 * M.T.Shot.OrdinaryThreeMaxM);
        for (int J : M.Teammates(I)) M.A[J].Lock = 2;
        M.Time = M.T.ReadTime + M.T.Shot.LastReleaseBufferS;
        M.Score[1 - Side] = M.T.Outside + 1;
        Attack(M, FPlanRead(M, I));
        auto &N = M.Plans[I];
        TestTrue(TEXT("Keep advancing instead of a hopeless two-score heave"),
            !N.Edge.Shoot && N.Run && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim));
        M.Score[1 - Side] = 0;
        N = {};
        Attack(M, FPlanRead(M, I));
        TestTrue(TEXT("In a tie, advance through the horn from the backcourt"), N.Run && !N.Edge.Shoot);
        M.Score[1 - Side] = M.T.Outside;
        N = {};
        Attack(M, FPlanRead(M, I));
        TestTrue(TEXT("Down three from twice the cap, protect and advance"),
                 !N.Edge.Shoot && !N.Edge.Pass && N.Run && Gap(N.Target, Rim) < Gap(M.A[I].P, Rim));

        // Keep the same horn and deficit. A reachable tying three must go up.
        M.A[I].P = M.A[I].Prev = Rim - Unit(Rim) * (M.ThreeLine() + .4);
        M.A[I].Velocity = {};
        M.Ball = M.A[I].P;
        N = {};
        const FPlanRead R(M, I);
        FCommands Press;
        Press.Shoot = true;
        const auto Legal = R.Look(Press);
        TestTrue(TEXT("An open tying three can reach release"),
                 !Legal.Hopeless && Legal.Points == M.T.Outside && Legal.EV > 0 &&
                 Legal.Release + M.T.Decision.ReleaseMarginS <= M.Time);
        Attack(M, R);
        const auto Shot = R.Look(N.Edge, N.Hold);
        TestTrue(TEXT("A legal tying attempt still has to beat the horn"),
                 N.Edge.Shoot && !Shot.Hopeless && Shot.Points == M.T.Outside &&
                 Shot.Release + M.T.Decision.ReleaseMarginS <= M.Time);
    }
    return true;
}
#endif

#include "Scouting.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSignatureStrideTest, "T3.Policy.SignatureStride",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSignatureStrideTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Roster[] = {"val_kovacs", "mina_takahashi", "camille_laurent", "amara_okafor"};
    M.Start(-1, 119, Roster);
    M.Gain(0);
    M.Clock = M.Live = M.Time = 8;
    auto &H = M.A[0];
    H.P = M.Rim(0) - V2(M.DunkLimits.ExpandedM, 0);
    H.Face = {1, 0};
    H.Velocity = H.Face * M.Speed(0, true);
    H.Mark = 2;
    H.Fuel = M.T.MaxTurbo;
    H.Used = -1;
    H.Meter = 0;
    M.A[1].Lock = M.Time;
    for (int J : {2, 3})
    {
        M.A[J].P = M.Rim(1);
        M.A[J].Lock = M.Time;
        M.A[J].Meter = 0;
    }
    const float Dt = 1 / M.T.Verification.SimulationHz;
    TestTrue(TEXT("Open ordinary power dunk is available"), FPlanRead(M, 0).BestShot().Cmd.Turbo);
    const auto Drive = M.Bot(0, Dt);
    TestTrue(TEXT("Close the small range gap during the avoided gather"),
             !Drive.Shoot && !Drive.Special && (Drive.Move | H.Face) > 0);
    H.P = M.Rim(0) - H.Face * (M.Data[0].SignatureValue - M.T.Decision.ArrivalM);
    TestTrue(TEXT("Take the instant finish in range"), M.Bot(0, Dt).Special);
    H.P = M.Rim(0) - H.Face * M.DunkLimits.ExpandedM;
    H.Used = M.Id;
    TestTrue(TEXT("Use ordinary dunk when signature spent"), M.Bot(0, Dt).Shoot);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPullUpTest, "T3.Policy.PullUp",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPullUpTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Roster[] = {"ishani_menon", "nour_el_sayed", "luana_ferraz", "soraia_vance"};
    M.Start(-1, 97, Roster);
    M.Gain(0);
    M.Live = M.Time = M.Clock = 8;
    auto &H = M.A[0];
    H.Face = {1, 0};
    H.P = M.Rim(0) - H.Face * (M.T.Shot.OrdinaryThreeMaxM - M.T.Decision.ArrivalM);
    H.Exposed = H.ReadTimer = 0;
    H.Velocity = H.Face * M.Speed(0);
    for (int J : {2, 3})
    {
        M.A[J].P = M.Rim(1);
        M.A[J].Lock = M.Time;
    }
    FCommands C;
    C.Shoot = true;
    FPlanRead R(M, 0);
    const auto Deep = R.Look(C);
    V2 Target;
    TestTrue(TEXT("Improve a deep pull-up with a clear stride"), R.ShortenThree(Deep, Target));
    TestTrue(TEXT("Stay outside the scoring line"), Gap(Target, R.Hoop) > M.ThreeLine());
    M.Clock = Deep.Release + M.T.Shot.LastReleaseBufferS;
    TestFalse(TEXT("Do not spend the release buffer"), R.ShortenThree(Deep, Target));
    M.Clock = M.Time;
    M.ThreeRadiusM = Deep.Range;
    TestFalse(TEXT("Respect the arena line"), R.ShortenThree(Deep, Target));
    M.ThreeRadiusM = 0;
    M.A[2].P = H.P + H.Face * M.T.Gap;
    M.A[2].Lock = 0;
    M.A[2].Plant = M.T.PlantTime;
    M.A[2].Face = -H.Face;
    TestFalse(TEXT("No step into a planted guard"), R.ShortenThree(Deep, Target));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaintReadTest, "T3.Policy.PaintRead",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPaintReadTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    const FName Roster[] = {"camille_laurent", "nour_el_sayed", "amara_okafor", "ji_yeon_park"};
    M.Start(-1, 119, Roster);
    M.Gain(0);
    M.Live = M.Clock = 8;
    M.Time = M.T.Shot.BestLookByS;
    M.Score[1] = M.T.Outside;
    M.Grace = M.Victims = 0;
    const V2 Hoop = M.Rim(0);
    auto &H = M.A[0];
    H.Mark = 3;
    H.P = Hoop - V2(M.T.Arc + M.T.Decision.ArrivalM, 0);
    H.Face = {1, 0};
    H.Used = M.Id;
    H.Meter = 0;
    M.A[1].Lock = M.Time;
    M.A[3].P = M.A[3].Prev = M.Rim(1);
    auto &Guard = M.A[2];
    Guard.P = Guard.Prev = Hoop;
    Guard.Meter = M.Data[2].UltimateCost;
    Guard.Used = M.Id;
    FCommands C;
    C.Shoot = true;
    auto Shot = FPlanRead(M, 0).Look(C);
    TestTrue(TEXT("Paint protection leaves the open three available"),
             Shot.Points == M.T.Outside && Shot.Utility > 0 && !Shot.Risk);
    TestTrue(TEXT("Take the tying three on the last possession"), M.Bot(0, 1 / M.T.Decision.Hz).Shoot);
    H.Meter = M.Data[0].UltimateCost;
    TestTrue(TEXT("Orbital Three stays available against paint coverage"), FPlanRead(M, 0).Ultimate());
    H.P = Hoop - V2(M.T.Gap, 0);
    H.Fuel = M.T.MaxTurbo;
    C.Move = H.Face;
    C.Turbo = true;
    TestEqual(TEXT("Charged protector still wins inside"), FPlanRead(M, 0).Look(C).Risk, 1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoringSetupTest, "T3.Policy.ScoringSetup",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScoringSetupTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (FName Id : {FName("dani_reyes"), FName("ji_yeon_park"), FName("tala_dizon"), FName("luana_ferraz")})
    {
        const FName Roster[] = {Id, "nour_el_sayed", "sina_taufa", "val_kovacs"};
        FMatch M;
        M.Start(-1, 42, Roster);
        M.Gain(1);
        M.Time = M.Clock = M.Live = 8;
        M.Grace = M.Victims = 0;
        M.TeamReach[1] = M.Time; // Isolate setup from ordinary reach timing.
        auto &H = M.A[0];
        const auto &D = M.Data[0];
        const auto Hoop = M.Rim(0);
        const V2 Axis = Unit(Hoop);
        const V2 At = Hoop - Axis * (D.UltimateMaxM - M.T.Decision.ArrivalM);
        H.P = At - Axis * M.T.Partner.SpaceM;
        H.Face = Axis;
        H.Meter = D.UltimateCost;
        H.Mark = 2;
        M.A[1].P = H.P + Across(Axis) * M.T.Partner.SpaceM;
        const double Offset = FMath::Max(M.T.Pass.OpenM, D.UltimateRangeM - M.T.Decision.ArrivalM);
        M.A[2].P = At + Axis * Offset;
        M.A[3].P = At - Across(Axis) * Offset;
        M.A[2].Meter = M.A[3].Meter = 0;
        const FString Name = Id.ToString();
        H.Meter = FMath::CeilToInt(D.UltimateCost * M.T.Ability.PrimeFraction);
        TestTrue(Name + TEXT(" stages before full without spending meter"), M.Setup(0, M) &&
                 !M.Plans[0].Edge.Ultimate && H.Meter < D.UltimateCost);
        H.Meter = D.UltimateCost;
        TestTrue(Name + TEXT(" calls for a scoring catch"), M.Setup(0, M));
        const V2 Target = M.Plans[0].Target;
        M.Owner = 0;
        TestFalse(Name + TEXT(" starts outside the legal band"), M.CanUltimate(0, Axis));
        M.A[1].Lock = M.Time;
        H.Caught = 0;
        TestTrue(Name + TEXT(" finds a swept approach"), M.Setup(0, M) &&
                 Gap(M.Plans[0].Target, Target) < Gap(H.P, Target));
        H.P = Target;
        TestTrue(Name + TEXT(" catch target passes Gameplay"), M.CanUltimate(0, Axis));
        TestTrue(Name + TEXT(" uses first safe decision"), M.Bot(0, 1 / M.T.Decision.Hz).Ultimate);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSharedStopSetup, "T3.Policy.SharedStopSetup",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSharedStopSetup::RunTest(const FString &)
{
    for (int Size : {2, 3})
        for (int Side : {0, 1})
        {
            FName Roster[] = {"dani_reyes", "ji_yeon_park", "soraia_vance",
                              "val_kovacs", "nour_el_sayed", "tala_dizon"};
            const int Stop = (Side + 1) * Size - 1;
            Roster[Stop] = "freya_lindqvist";
            FMatch M;
            M.Start(-1, 119, Roster, 180, false, FString(), Size);
            const int Handler = M.First(1 - Side);
            M.Gain(Handler);
            M.Live = 5;
            const auto Hoop = M.Rim(M.Team);
            const auto Axis = HoopsAI::Unit(Hoop);
            auto &P = M.A[Stop];
            P.Cancel();
            P.Meter = FMath::CeilToInt(M.ChargeCost(Stop,true) * M.T.Ability.PrimeFraction);
            P.P = Hoop - Axis * (M.Data[Stop].UltimateRadiusM + 1);
            M.A[Handler].P = Hoop - Axis * 4.;
            M.Bot(Stop, 1 / M.T.Decision.Hz);
            TestTrue(TEXT("Last defender anticipates the gather on either basket"),
                     M.Plans[Stop].Urgent && M.Plans[Stop].Target.Equals(Hoop - Axis * M.T.Defense.HelpDepthM));
        }
    return true;
}
#endif

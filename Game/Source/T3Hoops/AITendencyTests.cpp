#include "AITendencies.h"
#include "TrioPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
// The same athletes, marks, ratings and starting locations on both ends.
// Pair each role with its own style ID while holding the base ratings fixed.
void StageTendency(FMatch &M, int Side)
{
    using namespace HoopsAI;
    const FName Names[] = {"camille_laurent","luana_ferraz","amara_okafor",
                           "dani_reyes","tala_dizon","freya_lindqvist"};
    M.Start(-1,119,Names,180,true,FString(),3);
    M.ConfigureQuickMatch();
    const int H = M.First(Side);
    M.Gain(H);
    M.Live = 8;
    M.Clock = 12;
    M.Transition = -1;
    M.Passer = -1;
    const auto Rim = M.Rim(Side), In = Unit(Rim);
    for (int I : M.Players())
    {
        auto &P = M.A[I];
        P.Cancel();
        P.Mark = (I+3)%6;
        P.Face = M.TeamOf(I)==Side ? In : -In;
        P.P = M.Rim(1-Side);
        P.Velocity = {};
        P.Fuel = M.T.MaxTurbo;
        P.Meter = 0;
        P.Cool = P.RouteTime = 0;
        P.Route = ERoute::Space;
    }
    M.A[H].P = Rim - In*7.1;
    M.A[H+1].P = Rim - In*4. + V2(0,5.);
    M.A[H+2].P = Rim - In*4. - V2(0,5.);
    M.Ball = M.A[H].P;
    for (int I : M.Players()) M.A[I].Prev = M.A[I].P;
    auto &Call = M.Audit.Trio;
    Call.Id = M.Id;
    Call.Handler = H;
    Call.Wing = H+1;
    Call.Roller = H+2;
    Call.Started = M.Live - M.T.Partner.HoldS - .1f;
    Call.Side = 1;
    Call.High = M.A[H+2].P;
    Call.Wide = Spot(M,M.T.Partner.SpotsMCorner,1);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioTendencyTest, "T3.Policy.Three.Tendencies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioTendencyTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using Style = FPlayerTendency;
    constexpr float Dt = 1.f/60;
    for (int Side : {0,1})
    {
        FMatch M;
        StageTendency(M,Side);
        const int H = M.Owner, W = H+1, Big = H+2, D = M.A[H].Mark;
        const V2 Rim = M.Rim(Side), In = Unit(Rim);
        // The public role and defensive coverage need not describe spacing.
        using Attack = Style::EAttack;
        auto Role = [&](FName Id, FName Star)
        {
            M.Data[W].Id = Id;
            M.Data[W].StarArchetype = Star;
            return Style::Read(M,W);
        };
        TestTrue(TEXT("Defne looks for an elbow catch"), Role("defne_aksoy","Rim Protector").Attack()==Attack::Midrange);
        TestTrue(TEXT("Dante shares the mid-range read"), Role("dante","Sharpshooter").Attack()==Attack::Midrange);
        const auto Guard = Role("soraia_vance","Lockdown");
        TestTrue(TEXT("Soraia keeps lockdown defense and spaces to the arc"),
            Guard.Style==Style::Lockdown && Guard.Attack()==Attack::Perimeter);
        M.Data[W].Range=62;
        TestTrue(TEXT("Corner shooter can consider a three"), HasThreeRange(M,W));
        M.Data[W].Range=59;
        TestFalse(TEXT("Corner shooter still needs range"), HasThreeRange(M,W));
        TestTrue(TEXT("Bo screens even as a lockdown defender"), Role("bo","Lockdown").Attack()==Attack::Screener);
        TestTrue(TEXT("Roxy attacks off the dribble"), Role("roxy","Scorer").Attack()==Attack::Slasher);
        TestTrue(TEXT("Mina supports the handler"), Role("mina_takahashi","Lockdown").Attack()==Attack::Support);
        TestTrue(TEXT("Freya finishes inside"), Role("freya_lindqvist","Rim Protector").Attack()==Attack::Finisher);
        TestTrue(TEXT("Ish creates for teammates"), Role("ishani_menon","Playmaker").Attack()==Attack::Playmaker);
        TestTrue(TEXT("Shared policy has no role bias"), Style{}.Attack()==Attack::Neutral);
        StageTendency(M,Side);
        M.Data[W].Range = 48;
        const auto Start = M.A[W];
        auto MoveWing = [&](FName Star)
        {
            M.Data[W].Id = Star == "Scorer" ? "tala_dizon" :
                Star == "Sharpshooter" ? "camille_laurent" : "val_kovacs";
            M.Data[W].StarArchetype = Star;
            M.A[W] = Start;
            M.Plans[W] = {};
            Support(M,FPlanRead(M,W),Dt);
            return M.A[W].Destination;
        };
        const auto Mid = MoveWing("Scorer");
        const auto Arc = MoveWing("Sharpshooter");
        const auto Cut = MoveWing("Highflyer");
        TestTrue(TEXT("Scorer pops into a separated mid-range pocket"),
            Gap(Mid,Rim)>M.T.DunkRadius && !M.BeyondThree(Gap(Mid,Rim),Mid.Y) &&
            Gap(Mid,M.A[H].P)>=M.T.Partner.SpaceM);
        TestTrue(TEXT("Sharpshooter relocates beyond the line"), M.BeyondThree(Gap(Arc,Rim),Arc.Y));
        TestTrue(TEXT("Highflyer cuts down the clear baseline"),
            M.A[W].Route==ERoute::Backdoor && Gap(Cut,Rim)<M.T.Close);
        M.A[Big].Route = ERoute::Set;
        MoveWing("Highflyer");
        TestFalse(TEXT("Keep a planted screen clear"), M.A[W].Route==ERoute::Backdoor);

        StageTendency(M,Side);
        M.A[D].P = M.A[H].P + In*(M.DefenseRules.EngageM+.3);
        const auto Roller = M.A[Big];
        auto Screens = [&](FName Star)
        {
            M.A[Big] = Roller;
            M.Plans[Big] = {};
            M.Data[Big].StarArchetype = Star;
            Support(M,FPlanRead(M,Big),Dt);
            return M.A[Big].Route==ERoute::Approach || M.A[Big].Route==ERoute::Set;
        };
        TestFalse(TEXT("Unpressured roller can stay wide during the early probe"), Screens(NAME_None));
        TestTrue(TEXT("Rim Protector offers the pick earlier"), Screens("Rim Protector"));
        M.ScreenWait[Side] = 1;
        TestFalse(TEXT("Early pick respects the team cooldown"), Screens("Rim Protector"));
        M.ScreenWait[Side] = 0;
        M.A[D].P = M.A[H].P + In;
        for (FName Star : {FName("Scorer"),FName("Playmaker"),FName("Sharpshooter"),
                           FName("Highflyer"),FName("Lockdown"),FName("Rim Protector")})
            TestTrue(TEXT("Every role still offers a pressure screen"), Screens(Star));

        StageTendency(M,Side);
        M.A[D].P = M.A[H].P + In*1.6;
        auto Pressure = [&](FName Star)
        {
            M.Data[D].StarArchetype = Star;
            M.Plans[D] = {};
            Guard(M,FPlanRead(M,D),Dt);
            return (M.Plans[D].Target-M.A[H].P)|In;
        };
        const double Regular = Pressure(NAME_None);
        TestTrue(TEXT("Lockdown meets a perimeter shooter closer"), Pressure("Lockdown")<Regular);
        TestEqual(TEXT("Rim Protector retains ordinary coverage"), Pressure("Rim Protector"), Regular);

        StageTendency(M,Side);
        M.Data[H].Id = "tala_dizon";
        M.Data[H].Handle = 66;
        M.A[H].P = Rim-In*4.8;
        M.A[D].P = M.A[H].P+In;
        M.Passer = W;
        const auto Rolls = M.ThreatRolls;
        auto Sells = [&](FName Star)
        {
            M.Data[H].StarArchetype = Star;
            M.ThreatRolls = Rolls;
            int Count = 0;
            for (int K=0; K<32; ++K)
            {
                M.ThreatState = {};
                M.ThreatState.Move = TripleThreat::EMove::Catch;
                FCommands C;
                TripleThreat::Resolve(M,H,C,Dt);
                Count += M.ThreatState.Holding() && M.ThreatState.TryFake;
            }
            return Count;
        };
        const int Base = Sells(NAME_None);
        const int ScorerSells = Sells("Scorer");
        TestTrue(TEXT("Scorer favors a live jab or pump from the elbow"), ScorerSells>Base && ScorerSells>16);

        StageTendency(M,Side);
        M.A[D].P = M.A[D].Prev = Rim;
        M.A[H].Face = Unit(M.A[W].P-M.A[H].P);
        M.Data[W].Range = 98;
        M.Data[H].Id = "ishani_menon";
        M.Data[H].StarArchetype = "Playmaker";
        auto Feed = FPlanRead(M,H).DeliveryTo(W);
        const auto Maker = Style::Read(M,H);
        const float Swing = Maker.FeedBonus(M,Feed);
        TestTrue(TEXT("Playmaker prefers a safe scoring swing to an equal isolation"),
            Feed.OpenPoints==M.T.Outside && Swing>Style{}.FeedBonus(M,Feed));
        Feed.Cut = true;
        TestTrue(TEXT("Cuts and approved lobs get preference"), Maker.FeedBonus(M,Feed)>0 && Maker.LobScale()>1);
        Feed.ExchangeLane = false;
        TestEqual(TEXT("A denied pass earns nothing"), Maker.FeedBonus(M,Feed),0.f);
        M.Clock = M.ThreatRules.QuickClockS;
        TestTrue(TEXT("The late clock restores the shared policy"), Style::Read(M,H).Style==Style::Default);
        UE_LOG(LogTemp,Display,TEXT("TRIO_TENDENCY side=%d mid=%.2f arc=%.2f cut=%.2f sells=%d/32 base=%d swing=%.3f"),
            Side,Gap(Mid,Rim),Gap(Arc,Rim),Gap(Cut,Rim),ScorerSells,Base,Swing);
    }
    return true;
}
#endif

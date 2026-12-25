#include "AITendencies.h"
#include "AIAdvantage.h"
#include "SetPlay.h"
#include "TrioPlay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
const FName InitiatorSix[] = {"amara_okafor","ji_yeon_park","val_kovacs",
                              "freya_lindqvist","ishani_menon","nadege_pierre_louis"};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitiatorSelectionTest, "T3.Policy.Three.Initiator",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInitiatorSelectionTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FMatch M;
    M.Start(-1,119,InitiatorSix,180,true,FString(),3);
    TestEqual(TEXT("Opening receiver is the playmaker"), M.PassReceiver, M.First(M.Team)+1);
    TestTrue(TEXT("Receiver never passes to herself"), M.Owner!=M.PassReceiver);
    M.Travel(M.Duration);
    TestEqual(TEXT("Opening catch retains the tip choice"), M.Owner,M.Initiator);
    for (int Side : {0,1})
    {
        M.Start(-1,119,InitiatorSix,180,true,FString(),3);
        const int Big=M.First(Side), Guard=Big+1, Wing=Big+2;
        M.Gain(M.First(1-Side));
        M.Restart(Side);
        TestTrue(TEXT("After a stop the guard receives from a different teammate"),
            M.PassReceiver==Guard && M.Owner!=Guard && M.Initiator==Guard);
        M.NextReceiver=Wing;
        M.Restart(Side);
        TestEqual(TEXT("Scripted receiver has priority"),M.PassReceiver,Wing);
        M.Data[Big].Id="sina_taufa";
        M.A[Big].Meter=M.ChargeCost(Big,true);
        M.Restart(Side);
        TestTrue(TEXT("Charged Ruby keeps the throw"),M.CanAfford(Big,true) && M.Owner==Big && M.PassReceiver==Guard);
        M.Data[Big].Id=InitiatorSix[Big];

        M.Data[Wing].StarArchetype="Playmaker";
        M.Data[Wing].Handle=M.Data[Guard].Handle+1;
        TestEqual(TEXT("Higher effective Handle wins among playmakers"),PreferredInitiator(M,Side,1),Wing);
        M.Data[Wing].StarArchetype="Highflyer";
        TestEqual(TEXT("Playmaker outranks a higher non-maker Handle"),PreferredInitiator(M,Side,1),Guard);
        M.Data[Guard].StarArchetype="Sharpshooter";
        TestEqual(TEXT("Highest Handle without a playmaker"),PreferredInitiator(M,Side,1),Wing);
        M.Data[Guard].StarArchetype="Playmaker";
        M.Data[Wing].StarArchetype="Scorer";
        M.Data[Big].StarArchetype="Scorer";
        M.Data[Big].Finish=M.Data[Big].Range=50;
        M.Data[Wing].Finish=M.Data[Wing].Range=82;
        constexpr int Trips=1024;
        int Scores=0, Makers=0;
        const auto Seed=M.Rand.GetCurrentSeed();
        for (int Trip=1; Trip<=Trips; ++Trip)
        {
            const int Pick=PreferredInitiator(M,Side,Trip);
            Scores+=Pick==Wing;
            Makers+=Pick==Guard;
        }
        TestTrue(TEXT("Top scorer gets about a quarter, guard gets the rest"),
            Scores+Makers==Trips && Scores>=Trips*.21 && Scores<=Trips*.29);
        TestEqual(TEXT("No gameplay RNG consumed"),M.Rand.GetCurrentSeed(),Seed);
        UE_LOG(LogTemp,Display,TEXT("TRIO_INITIATOR side=%d maker=%d scorer=%d"),Side,Makers,Scores);

        M.Start(Side,119,InitiatorSix,180,false,FString(),3);
        if (M.Team!=Side) { M.Gain(M.First(1-Side)); M.Restart(Side); }
        TestTrue(TEXT("Preserve human inbound"),M.PassReceiver==Big && M.Initiator==INDEX_NONE);
    }
    M.Start(-1,119,InitiatorSix,180,false,FString(),3,3);
    TestEqual(TEXT("Lobby seats precede the first input sample"),M.PassReceiver,M.First(M.Team));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitiatorOutletTest, "T3.Policy.Transition.InitiatorOutlet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInitiatorOutletTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Side : {0,1})
    {
        FMatch M;
        M.Start(-1,119,InitiatorSix,180,true,FString(),3);
        M.ConfigureQuickMatch();
        const int Big=M.First(Side), Guard=Big+1, Wing=Big+2, D=M.First(1-Side);
        M.Gain(D);
        M.Live=8;
        M.Phase=EPlay::Loose;
        M.RimHit=true;
        M.Gain(Big);
        TestTrue(TEXT("Board belongs to big, possession lead to playmaker"),
            M.Owner==Big && M.PossessionReceiver==Big && M.Initiator==Guard);
        const V2 Rim=M.Rim(Side), In=Unit(Rim), AcrossCourt=Across(In);
        auto Place=[&](int J,V2 At)
        {
            auto &P=M.A[J];
            P.Cancel();
            P.P=P.Prev=At;
            P.Velocity={};
            P.Fuel=M.T.MaxTurbo;
            P.Meter=0;
            P.Face=M.TeamOf(J)==Side ? In : -In;
            P.Route=ERoute::Space;
            P.Mark=(J+3)%6;
            M.Plans[J]={};
        };
        M.Live+=M.T.Pass.OutletWindowS+.25f;
        M.Clock=M.T.Possession-M.T.Pass.OutletWindowS-.25f;
        Place(Big,Rim-In*9.8);
        Place(Guard,Rim-In*8.5+AcrossCourt*4.);
        Place(Wing,Rim-In*11.-AcrossCourt*4.);
        for (int J : M.RivalOrder(Big)) Place(J,Rim+AcrossCourt*((J-D-1)*2.));
        M.A[Big].Face=Unit(M.A[Guard].P-M.A[Big].P);
        M.Ball=M.A[Big].P;
        PlanTeam(M,M);
        const FPlanRead R(M,Big);
        const auto Feed=R.DeliveryTo(Guard);
        TestTrue(TEXT("Live, clear ordinary setup feed"),
            Feed.Open && Feed.ExchangeLane && Feed.LiveLane && !Feed.Risk && !Feed.Mandatory && Feed.Value>=0);
        UpdateSet(M,M);
        TestTrue(TEXT("Hand over before forming the set"),M.Audit.Set.Phase<0 && RunSet(M,R) &&
            M.Plans[Big].Edge.Pass && M.Plans[Big].Edge.PassTarget==Guard);
        M.Plans[Big].Edge={};
        M.A[Guard].Route=ERoute::Set;
        TestFalse(TEXT("Never call a screener off a pick"),RunSet(M,R));
        M.A[Guard].Route=ERoute::Space;
        const float TimeLeft=M.Clock;
        M.Clock=4;
        TestFalse(TEXT("Leave late possessions to the clock read"),RunSet(M,R));
        M.Clock=TimeLeft;
        Place(D,(M.A[Big].P+M.A[Guard].P)*.5);
        TestFalse(TEXT("No forced exchange through a defender"),RunSet(M,R));
        UpdateSet(M,M);
        TestTrue(TEXT("Start immediately with the rebounder when denied"),
            M.Audit.Set.Phase==0 && M.Audit.Set.Slots[0]==Big);

        // The playmaker is available near the ball, but the other wing
        // beats the entire defense. Exercise the real decision and steer.
        M.Audit.Set={};
        M.Transition=M.Live;
        M.T.Pass.OopAppetite=0;
        M.Data[Big].Pace=90;
        Place(Big,-In*3.);
        Place(Guard,-In*3.+AcrossCourt*4.);
        Place(Wing,In*3.);
        for (int J : M.RivalOrder(Big)) Place(J,M.Rim(1-Side)+AcrossCourt*(J-D-1));
        M.A[Big].Velocity=In*M.Speed(Big,true);
        M.Ball=M.A[Big].P;
        PlanTeam(M,M);
        UpdateSet(M,M);
        TestTrue(TEXT("Fast break has a mandatory hit-ahead and open point guard"),
            R.DeliveryTo(Wing).Mandatory && R.DeliveryTo(Guard).Open);
        const auto Hit=M.Bot(Big,1.f/60);
        TestTrue(TEXT("Throw to the streaking wing first"),Hit.Pass && Hit.PassTarget==Wing);
        Place(Wing,-In*5.-AcrossCourt*4.);
        M.Plans[Big]={};
        for (bool LiveBreak : {true,false})
        {
            M.Transition=LiveBreak ? M.Live : -1;
            UpdateSet(M,M);
            const auto Push=M.Bot(Big,1.f/60);
            TestTrue(TEXT("A fast carrier attacks the open lane even after the transition timer"),
                M.Breakaway(Big) && !Push.Pass && !Push.Shoot && (Push.Move|In)>.5);
        }
    }
    return true;
}
#endif

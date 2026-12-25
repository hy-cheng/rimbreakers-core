#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReactiveUltimateTest,"T3.Ultimate.Automatic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReactiveUltimateTest::RunTest(const FString&)
{
    // Each row explicitly opts in. Missing or misspelled modes must fail QA.
    const FName Heroes[]={"val_kovacs","dani_reyes","ji_yeon_park","ishani_menon","luana_ferraz","tala_dizon",
        "camille_laurent","sina_taufa","nour_el_sayed","amara_okafor","mina_takahashi","soraia_vance",
        "freya_lindqvist","defne_aksoy","nadege_pierre_louis","saran_batbayar"};
    for (int Offset=0;Offset<16;Offset+=4)
    {
        FMatch Rows;
        Rows.Start(-1,119,Heroes+Offset);
        for (int I:Rows.Players())
            TestEqual(Rows.Data[I].Id.ToString(),Rows.Data[I].Trigger,FName(Offset+I<6 ? TEXT("Manual") : TEXT("Auto")));
    }
    const FName Lineup[]={"camille_laurent","val_kovacs","mina_takahashi","dani_reyes"};
    for (int HumanSide : {-1,0,1})
    {
        FMatch M;
        M.Start(HumanSide,119,Lineup);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=5;
        M.Grace=0;
        M.Selected=HumanSide<0 ? -1 : HumanSide*2;
        M.A[0].Caught=0;
        M.A[0].Meter=M.ChargeCost(0,true);
        TestTrue(TEXT("Catch ready on chip"),FCardState(M,0).CanFire && M.CanUltimate(0,{}));
        auto Press=M;
        FCommands LB;
        LB.Ultimate=true;
        Press.Step(1.f/60,LB);
        M.Step(1.f/60,{});
        TestTrue(TEXT("Catch fires on first tick with or without LB"),
            M.SpecialGrants[0]==1 && Press.SpecialGrants[0]==1 && M.Caller==0);
    }

    FMatch M;
    M.Start(0,119,Lineup);
    M.ConfigureQuickMatch();
    M.Gain(1);
    M.Selected=1;
    M.Live=5;
    M.Grace=0;
    M.A[1].P=M.Rim(0)-V2(8,0);
    M.A[1].Meter=M.ChargeCost(1,true);
    TestTrue(TEXT("Active chip ready"),FCardState(M,1).CanFire);
    auto Bot=M;
    Bot.Human=Bot.Selected=-1;
    Bot.Step(1.f/60,{});
    TestEqual(TEXT("CPU uses Manual immediately"),Bot.SpecialGrants[1],1);
    M.Live+=21;
    M.Step(1.f/60,{});
    TestEqual(TEXT("Manual waits for LB"),M.SpecialGrants[1],0);
    FCommands LB;
    LB.Ultimate=true;
    M.Step(1.f/60,LB);
    TestEqual(TEXT("LB commits once"),M.SpecialGrants[1],1);

    // A defender on the human team reacts even when her teammate is selected.
    M.Start(1,119,Lineup);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=5;
    M.Selected=3;
    auto& Guard=M.A[2];
    Guard.Meter=M.ChargeCost(2,true);
    Guard.P=M.A[0].P+V2(1,0);
    Guard.Face=V2(-1,0);
    TestFalse(TEXT("No threat"),FCardState(M,2).CanFire || M.CanUltimate(2,{}));
    auto Idle=M;
    Idle.Step(1.f/60,{});
    TestEqual(TEXT("No premature debit"),Idle.SpecialGrants[2],0);
    M.A[0].Hold=M.T.ReadTime;
    M.A[0].Committed=true;
    TestTrue(TEXT("Live threat"),FCardState(M,2).CanFire && M.CanUltimate(2,{}));
    M.Step(1.f/60,{});
    TestEqual(TEXT("AI teammate reacts immediately"),M.SpecialGrants[2],1);
    const FName Trio[]={"val_kovacs","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    M.Start(0,42,Trio,180,true,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Grace=0;
    M.A[0].P=M.Rim(0)-V2(1,0); // Val is too close to lob.
    M.Live=M.ChargeRules().TrioPlayStartS-1;
    M.ChargeTrioPlay();
    TestEqual(TEXT("No opening play credit"),M.A[0].Meter,0);
    M.Live+=1;
    M.ChargeTrioPlay();
    TestTrue(TEXT("Frontcourt credit independent of legality"),
        M.CanAfford(0,true) && !M.CanUltimate(0,{}) && !M.TeamPower(0));
    M.SpendSpecial(0,true);
    M.A[0].Awards=0;
    M.ChargeTrioPlay();
    TestEqual(TEXT("Refill requires ordinary awards"),M.A[0].Meter,0);

    const FName Break[]={"nour_el_sayed","val_kovacs","defne_aksoy","nadege_pierre_louis"};
    M.Start(0,42,Break);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Grace=0;
    M.Id=2;
    M.A[0].P=V2(-4,0);
    M.A[1].P=V2(3,0);
    M.A[0].Meter=100;
    M.Live=M.ControlAt+1;
    TestTrue(TEXT("A backcourt restart cannot start Pick Six"),
        !M.CanUltimate(0,{}) && M.UltimateBlocker(0,{})==TEXT("after a live stop"));
    M.Takeaway=M.ControlAt;
    TestTrue(TEXT("Same outlet after a stop works in HUD and gameplay"),
        M.CanUltimate(0,{}) && M.UltimateBlocker(0,{}).IsEmpty());
    M.Live=M.ControlAt+M.Data[0].UltimateWindowS+1;
    TestTrue(TEXT("Break expires in HUD and gameplay"),
        !M.CanUltimate(0,{}) && M.UltimateBlocker(0,{})==TEXT("after a live stop"));
    {
        // Fallback: after 60 s charged with no live stop, a made-basket possession
        // opens Pick Six once the inbound gate releases. Never during the gate.
        FMatch Six;
        Six.Start(0,42,Break);
        Six.ConfigureQuickMatch();
        Six.Live=70;
        Six.Restart(0,false,true);
        Six.Gain(0);
        Six.Ball=Six.A[0].P=V2(-4,0);
        Six.A[1].P=V2(3,0);
        Six.Grace=0;
        Six.A[0].Meter=100;
        Six.Live=Six.ControlAt+1;
        Six.UltimateWaitAt[0]=Six.Live-Six.PickSixFallbackS;
        TestTrue(TEXT("Pick Six fallback still waits for the inbound gate"),
            !Six.CanUltimate(0,{}) && Six.UltimateBlocker(0,{})==TEXT("after the inbound"));
        Six.Live=Six.ControlAt+3;
        Six.MadeBackcourt=false;
        Six.UltimateWaitAt[0]=Six.Live-Six.PickSixFallbackS+.1f;
        TestTrue(TEXT("Pick Six fallback needs the full wait"),
            !Six.CanUltimate(0,{}) && Six.UltimateBlocker(0,{})==TEXT("wait for stop") &&
            FCardState(Six,0).Blocker==TEXT("wait for stop"));
        Six.UltimateWaitAt[0]=Six.Live-Six.PickSixFallbackS;
        TestTrue(TEXT("Pick Six fallback opens a made possession after the gate"),
            Six.CanUltimate(0,{}) && Six.UltimateBlocker(0,{}).IsEmpty() && FCardState(Six,0).CanFire);
        Six.MadePossession=false;
        TestTrue(TEXT("Pick Six fallback never covers other restarts"),
            !Six.CanUltimate(0,{}) && Six.UltimateBlocker(0,{})==TEXT("after a live stop"));
    }
    M.Takeaway=M.Live;
    M.A[0].P=V2(1,0);
    TestTrue(TEXT("Live takeaway still works across half court"),M.CanUltimate(0,{}));
    M.A[1].P=V2(-2,0);
    TestTrue(TEXT("Three-metre trailer qualifies"),M.CanUltimate(0,{}));
    M.A[1].P.X-=.01;
    TestFalse(TEXT("Further trailer is outside the break"),M.CanUltimate(0,{}));
    M.A[0].Lay=true;
    M.A[2].P=V2(2,0);
    M.A[2].Face=V2(-1,0);
    M.A[2].Meter=100;
    TestTrue(TEXT("Defne can face a layup"),M.CanUltimate(2,{}));

    const FName Outlet[]={"val_kovacs","nour_el_sayed","sina_taufa","defne_aksoy","nadege_pierre_louis","freya_lindqvist"};
    M.Start(-1,42,Outlet,180,true,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=20;
    M.Grace=0;
    M.ChargeTrioPlay();
    TestFalse(TEXT("No outlet credit on restart"),M.CanAfford(1,true));
    M.Takeaway=M.Live;
    M.ChargeTrioPlay();
    TestTrue(TEXT("Live recovery primes the receiver"),M.CanAfford(1,true) && !M.CanUltimate(1,{}));
    M.Phase=EPlay::Tell;
    M.ChargeTrioPlay();
    TestFalse(TEXT("Specialists earn no play credit for unrelated tells"),M.A[3].Meter || M.A[4].Meter || M.A[5].Meter);

    for (int Side:{0,1})
    {
        const FName Teams[]={"ishani_menon","camille_laurent","val_kovacs","ishani_menon","camille_laurent","val_kovacs"};
        FMatch Gate;
        Gate.Start(Side,42,Teams,180,false,FString(),3);
        Gate.ConfigureQuickMatch();
        Gate.Live=10;
        Gate.Restart(Side,false,true);
        const int I=Gate.First(Side);
        Gate.A[I].Meter=100;
        TestEqual(TEXT("Made inbound HUD"),FCardState(Gate,I).Blocker,FString(TEXT("after the inbound")));
        Gate.Gain(I);
        Gate.Grace=0;
        const V2 Forward=Gate.Rim(Side).GetSafeNormal();
        Gate.Ball=Gate.A[I].P=-Forward*2;
        Gate.A[I+1].P=Gate.Rim(Side)-Forward*3;
        Gate.A[I+1].Meter=100;
        Gate.Live=Gate.ControlAt+2.99f;
        TestTrue(TEXT("Manual locked on made backcourt catch"),!Gate.Commit(I,{}) &&
            Gate.A[I].Meter==100 && FCardState(Gate,I).Blocker==TEXT("after the inbound"));
        auto Catch=Gate;
        // Orbital Three (20 Dec, 3v3): the catch must be near or behind the 3pt line.
        Catch.A[I+1].P=Catch.Rim(Side)-Forward*(Catch.ThreeLine()-.5);
        Catch.Gain(I+1);
        TestTrue(TEXT("Reactive catch remains legal"),Catch.CanUltimate(I+1,{}));
        // Auto scoring kits wait too: Orbital Three off a backcourt catch after a make.
        auto Back=Gate;
        Back.A[I+1].P=-Forward*4;
        Back.Gain(I+1);
        Back.Live=Back.ControlAt+1;
        TestTrue(TEXT("Auto scoring Ultimate locked on made backcourt catch"),
            !Back.CanUltimate(I+1,{}) && Back.UltimateBlocker(I+1,{})==TEXT("after the inbound") &&
            FCardState(Back,I+1).Blocker==TEXT("after the inbound"));
        Back.Live=Back.ControlAt+3;
        // 3v3 (19 Dec): the inbound wait ends, but Orbital Three still needs the frontcourt.
        TestTrue(TEXT("Auto scoring Ultimate released after three seconds"),
            !Back.WaitingForInbound(I+1) && Back.UltimateBlocker(I+1,{})==TEXT("backcourt"));
        Back.A[I+1].P=Back.Ball=Forward*2;
        TestTrue(TEXT("Orbital Three fires once across half court"),Back.CanUltimate(I+1,{}));
        auto Cross=Gate;
        Cross.Live=Cross.ControlAt+1;
        // 3v3 arc cap (19 Dec): Ricochet is thrown from inside the arc, so cross to a legal spot.
        Cross.A[I].P=Cross.Rim(Side)-Forward*5.5;
        TestFalse(TEXT("Feet alone cannot release the inbound gate"),Cross.CanUltimate(I,{}));
        Cross.Ball=Cross.A[I].P;
        TestTrue(TEXT("Manual allowed across half"),Cross.CanUltimate(I,{}));
        Cross.Step(1.f/60,{});
        TestFalse(TEXT("Crossing clears for possession"),Cross.MadeBackcourt);
        Gate.Live=Gate.ControlAt+3;
        // The arc cap still refuses Ricochet from the backcourt; only the inbound wait ends.
        TestFalse(TEXT("Three seconds releases backcourt"),Gate.WaitingForInbound(I));
        Gate.Gain(Gate.First(1-Side));
        TestFalse(TEXT("Live change clears the restriction"),Gate.MadeBackcourt);

        Gate.StopLeft=1;
        Gate.Stopper=Gate.Owner;
        const V2 BallBefore=Gate.Ball,OwnerBefore=Gate.A[Gate.Owner].P;
        const int J=I+2;
        Gate.A[J].P=V2::ZeroVector;
        Gate.A[J].Velocity=V2::ZeroVector;
        Gate.Selected=I;
        Gate.Step(1.f/60,{});
        TestTrue(TEXT("Mobile defender retreats while carrier and ball hold"),
            (Gate.A[J].P|Gate.Rim(Gate.Team))>0 && Gate.Ball==BallBefore && Gate.A[Gate.Owner].P==OwnerBefore);
    }

    M.Start(-1,42,nullptr,180,true,FString(),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    // 19 Dec (studio head): no first-use guarantee, so nobody is handed a full meter at 60 s.
    M.Live=60.01f;
    M.Economy.Uses[2][true]=1;
    M.Step(1.f/60,{});
    for (int I:M.Players())
        TestFalse(TEXT("No free first charge at 60 s"),M.CanAfford(I,true));
    TestFalse(TEXT("No free refill or shared power"),M.A[2].Meter || M.TeamPower(0) || M.TeamPower(1));

    {
        // The AI's outlet read and Dead Angle's trigger share one lane rule.
        const FName Lane[]={"val_kovacs","dani_reyes","soraia_vance","mina_takahashi"};
        FMatch Cut;
        Cut.Start(-1,119,Lane);
        Cut.ConfigureQuickMatch();
        Cut.Gain(0);
        Cut.Live=20;
        Cut.Grace=0;
        Cut.A[0].P=Cut.Ball=V2(-6,0);
        Cut.A[1].P=V2(6,0);
        Cut.A[2].P=V2(0,3);
        Cut.A[2].Face=V2(-1,0);
        Cut.A[3].P=V2(2,-6);
        const V2 To=Cut.A[1].P;
        TestFalse(TEXT("Uncharged Dead Angle leaves the outlet open"),Cut.LaneCutThreat(0,To));
        Cut.A[2].Meter=Cut.ChargeCost(2,true);
        TestTrue(TEXT("Charged Dead Angle closes a long outlet in her lane"),Cut.LaneCutThreat(0,To));
        FMatch Thrown=Cut;
        Thrown.Phase=EPlay::Pass;
        Thrown.Origin=Thrown.Ball;
        Thrown.Goal=To;
        TestTrue(TEXT("Dead Angle fires on the pass the read refused"),Thrown.CanUltimate(2,{}));
        Cut.A[2].Face=V2(1,0);
        Cut.A[2].Air=.3f;
        TestTrue(TEXT("A landing Dead Angle facing away still closes the outlet"),Cut.LaneCutThreat(0,To));
        Cut.A[2].Face=V2(-1,0);
        Cut.A[2].Air=0;
        Cut.A[2].P=V2(0,Cut.Data[2].UltimateRangeM+1);
        TestFalse(TEXT("Dead Angle outside her range leaves the outlet open"),Cut.LaneCutThreat(0,To));
        Cut.A[2].P=V2(0,3);
        TestFalse(TEXT("Short pass is below Dead Angle's length"),
            Cut.LaneCutThreat(0,Cut.A[0].P+V2(Cut.Data[2].UltimateMinLengthM-.1,0)));
    }
    {
        // In 3v3 the pass pays Dead Angle's trio play credit, which can fill her in flight (seed 73).
        const FName Credit[]={"val_kovacs","dani_reyes","ji_yeon_park","soraia_vance","mina_takahashi","freya_lindqvist"};
        FMatch Fill;
        Fill.Start(-1,42,Credit,180,true,FString(),3);
        Fill.ConfigureQuickMatch();
        Fill.Gain(0);
        Fill.Live=30;
        Fill.Grace=0;
        Fill.A[0].P=Fill.Ball=V2(-6,0);
        Fill.A[1].P=V2(6,0);
        Fill.A[3].P=V2(0,3);
        Fill.Economy.Uses[3][true]=1;
        const int Floor=Fill.ChargeRules().TrioPlayRefillMin, Cost=Fill.ChargeCost(3,true);
        Fill.A[3].Meter=Floor;
        const int Gain=Fill.PlayCreditGain(3);
        const V2 To=Fill.A[1].P;
        TestTrue(TEXT("Refill play credit is open"),Gain>0);
        if (Cost-Gain-1>=Floor)
        {
            Fill.A[3].Meter=Cost-Gain-1;
            TestFalse(TEXT("A credit that leaves her short keeps the outlet open"),Fill.LaneCutThreat(0,To));
        }
        Fill.A[3].Meter=FMath::Max(Floor,Cost-Gain);
        TestTrue(TEXT("A pass whose credit fills Dead Angle is covered"),!Fill.CanAfford(3,true) && Fill.LaneCutThreat(0,To));
        Fill.A[3].Awards|=FMatch::PlayCredit;
        TestFalse(TEXT("No second credit in the same possession"),Fill.LaneCutThreat(0,To));
    }
    return true;
}
#endif

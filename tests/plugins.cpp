// The plugin contract. Fixtures here stand in for content that products own.
#include "roster/roster.h"
#include "fixture.h"

namespace {
void Open(FMatch& m, int seed = 97) {
    m.Start(-1, seed, nullptr, 60, true);
    m.ConfigureQuickMatch();
    m.LegendaryDurationS = 0;
}
void Run(FMatch& m, float seconds) {
    for (int i = 0; i < int(seconds * 60) && m.Phase != EPlay::Final; ++i) m.Step(1.f / 60.f, {});
}
struct Probe : FMatchPlugin {
    int begins = 0, ticks = 0, seats = 0;
    bool delayed = true;
    void Begin(FMatch&) override { ++begins; }
    void Tick(FMatch& m, float) override {
        ++ticks;
        delayed &= m.Phase != EPlay::Inbound;
    }
    void Plan(const FMatch& view, int i, FIntent&) override {
        seats |= 1 << i;
        delayed &= view.Audit.SampleAge > 0;
    }
};
}

CORE_TEST(PluginScope, "Core.Plugins.Scope")
bool PluginScope::RunTest(const FString&) {
    FMatch plain, watched;
    Open(plain);
    Open(watched);
    auto& probe = static_cast<Probe&>(watched.Attach(std::make_unique<Probe>(), watched.TeamMask(1)));
    Run(plain, 30);
    Run(watched, 30);
    TestEqual("Begin runs once", probe.begins, 1);
    TestTrue("Tick follows live play", probe.ticks > 0);
    TestEqual("Only the attached team decides through the plugin", probe.seats, watched.TeamMask(1));
    TestTrue("Hooks skip inbounds and read the delayed court", probe.delayed);
    TestTrue("Observing changes nothing", plain.Ball == watched.Ball && plain.Id == watched.Id &&
             plain.Score[0] == watched.Score[0] && plain.Score[1] == watched.Score[1]);

    const FMatch forecast = watched;
    TestFalse("A forecast carries no plugins", forecast.Plugins.Any(3));
    TestTrue("The live match keeps them", watched.Plugins.Any(3));
    Open(watched);
    TestFalse("The next match starts clean", watched.Plugins.Any(3));
    return passed;
}

CORE_TEST(PluginBase, "Core.Plugins.Base")
bool PluginBase::RunTest(const FString&) {
    // Base players must not aim, pass, position or defend around an Ultimate nobody holds.
    // Handing out every other number on the cards therefore has to leave each step unchanged.
    TArray<FName> pool;
    for (FName key : RimBridge::GRosterTable->GetRowNames())
        pool.Add(key);
    for (int first = 0; first + 6 <= pool.Num(); first += 3) {
        FMatch carded, blank;
        for (FMatch* m : {&carded, &blank}) {
            m->Start(-1, 119 + first, &pool[first], 120, true, FString(), 3);
            m->ConfigureQuickMatch();
        }
        for (int i : carded.Players()) {
            auto& d = carded.Data[i];
            TestTrue("Players start without a card", d.UltimatePrimary.IsEmpty() && !d.UltimatePoints &&
                     !d.UltimateCost && d.SkillKit().IsNone());
            RimRoster::GrantUltimate(carded, i);
            d.UltimatePrimary = FString();
            d.UltimatePoints = 0;
        }
        for (int tick = 0; tick < 7200 && carded.Phase != EPlay::Final; ++tick) {
            carded.Step(1.f / 60.f, {});
            blank.Step(1.f / 60.f, {});
            bool same = carded.Ball == blank.Ball && carded.Id == blank.Id && carded.Phase == blank.Phase;
            for (int i : carded.Players())
                same &= carded.A[i].P == blank.A[i].P && carded.Plans[i].Target == blank.Plans[i].Target;
            if (!same) {
                std::printf("lineup %d first differs at tick %d phase %d\n", first, tick, int(carded.Phase));
                TestTrue("Ultimate cards are invisible to base play", false);
                break;
            }
        }
    }
    return passed;
}

CORE_TEST(PluginDecisions, "Core.Plugins.Decisions")
bool PluginDecisions::RunTest(const FString&) {
    // One seat sees a distorted court. Everyone else must keep reading the real one.
    struct Doubt : FMatchPlugin {
        float floor = 0;
        bool leaked = false;
        void Begin(FMatch& m) override { floor = m.T.Shot.MinThreeP; }
        void Read(FMatch& view, int i) override {
            if (i == 0) view.T.Shot.MinThreeP = .99f;
            else leaked |= view.T.Shot.MinThreeP != floor;
        }
    };
    struct Statue : FMatchPlugin {
        void Plan(const FMatch& view, int i, FIntent& plan) override {
            plan.Edge = {};
            plan.Target = view.A[i].P;
            plan.Run = plan.Urgent = false;
        }
    };
    struct Ice : FMatchPlugin {
        void Begin(FMatch& m) override { m.OnBallSpeedScale *= .5f; m.OffBallSpeedScale *= .5f; }
    };
    FMatch m;
    Open(m);
    auto& doubt = static_cast<Doubt&>(m.Attach(std::make_unique<Doubt>()));
    Run(m, 20);
    TestFalse("A private read never reaches another seat", doubt.leaked);
    TestEqual("Or the live rules", m.T.Shot.MinThreeP, doubt.floor);

    FMatch free, frozen;
    Open(free);
    Open(frozen);
    frozen.Attach(std::make_unique<Statue>(), 1 << 4);
    double moved[2]{};
    for (int i = 0; i < 1800; ++i) {
        for (FMatch* game : {&free, &frozen}) {
            const V2 before = game->A[4].P;
            game->Step(1.f / 60.f, {});
            if (game->Phase == EPlay::Carry) moved[game == &frozen] += V2::Distance(before, game->A[4].P);
        }
    }
    TestTrue("An overridden plan controls the seat", moved[1] < .5 * moved[0]);

    FMatch court;
    Open(court);
    const double pace = court.Speed(0);
    court.Attach(std::make_unique<Ice>());
    TestEqual("A court condition reaches the shared motor", court.Speed(0) / pace, .5, .001);
    return passed;
}

CORE_TEST(PluginUltimates, "Core.Plugins.Ultimates")
bool PluginUltimates::RunTest(const FString&) {
    struct Flare : FMatchPlugin {
        int asked = 0, fired = 0;
        void Begin(FMatch& m) override {
            for (int i : m.Players())
                if (Has(i)) m.Data[i].UltimatePrimary = Custom;
        }
        bool Ultimate(FMatch& m, int i) override {
            if (++asked < 5) return false;
            ++fired;
            m.A[i].Fuel = m.A[i].TurboLimit;
            return true;
        }
    };
    auto fill = [](FMatch& m) { for (int i : m.Players()) m.A[i].Meter = 1000; };
    FMatch plain;
    Open(plain);
    for (int i = 0; i < 1800; ++i) { fill(plain); plain.Step(1.f / 60.f, {}); }
    for (int i : plain.Players()) {
        TestEqual("Base basketball has no Ultimates", plain.BoxScore[i].Ultimates, 0);
        TestFalse("Even with a full meter", plain.CanAfford(i));
    }

    FMatch m;
    Open(m);
    auto& flare = static_cast<Flare&>(m.Attach(std::make_unique<Flare>(), 1 << 2));
    bool declined = true;
    for (int i = 0; i < 1800 && !flare.fired; ++i) {
        m.A[2].Meter = 1000;
        m.Step(1.f / 60.f, {});
        if (!flare.fired) declined &= m.A[2].Meter == 1000;
    }
    TestEqual("The plugin decides when it fires", flare.asked, 5);
    TestTrue("Declining keeps the charge", declined);
    TestEqual("Firing is counted once", m.BoxScore[2].Ultimates, 1);
    TestEqual("Firing spends the charge", m.Charge(2), 0);
    for (int i : m.Players())
        if (i != 2) TestFalse("No other seat gains one", m.HasUltimate(i));

    TestTrue("Any roster Ultimate can go to any player", RimRoster::GrantUltimate(m, 0, "tala_dizon"));
    TestTrue("It arrives complete", m.HasUltimate(0) && m.Data[0].Id != FName("tala_dizon") &&
             m.Data[0].UltimateTellS == RimRoster::Cards.FindRow("tala_dizon")->UltimateTellS);
    FMatch solo;
    Open(solo);
    RimRoster::Deal(solo, 1 << 3);
    for (int i : solo.Players()) {
        TestEqual("Only the chosen player is dealt an Ultimate", solo.HasUltimate(i), i == 3);
        TestEqual("Their passive comes with it", solo.Data[i].SkillKit().IsNone(), i != 3);
    }
    TestFalse("A dealt deck has nothing left to run", solo.Plugins.Any(3));
    TestFalse("An unknown card grants nothing", RimRoster::GrantUltimate(m, 1, "nobody") || m.HasUltimate(1));
    // Same six seats and approach with a stock or extended Ultimate card.
    for (const char* Kit:{"val_kovacs","sina_taufa"})
    for (int Side:{0,1})
    for (float Extra:{0.f,1.4f})
    {
        FMatch M;
        const int I=3*Side;
        Open(M,119);
        M.Gain(I);
        M.Live=M.ControlAt=M.Takeaway=2;
        if (!RimRoster::GrantUltimate(M,I,Kit)) return false;
        M.A[I].Meter=M.ChargeCost(I);
        M.Human=Side;
        M.Selected=I;
        M.Cpu[I]=false;
        M.Data[I].UltimatePlantExtraM=Extra;
        const V2 Hoop=M.Rim(Side),Axis=Hoop.GetSafeNormal();
        M.Ball=M.A[I].P=M.A[I].Prev=Hoop-Axis*5.5;
        M.A[I].Face=Axis;
        M.A[I].Velocity={};
        for(int J:M.Teammates(I)) M.A[J].P=Hoop-Axis*1.5+V2(0,J==I+1?-2:2);
        for(int J:M.Opponents(I)) M.A[J].P=-Hoop+Axis*2+V2(0,(J%3-1)*2);
        TestFalse(TEXT("Ordinary dunks retain the normal plant"),M.InsideDunkPlant(Hoop-Axis*4.));
        TestFalse(TEXT("No teammate inherits reach"),M.InsideUltimatePlant(I+1,Hoop-Axis*4.));
        TestFalse(TEXT("Card limit applies beyond the gather"),M.InsideUltimatePlant(I,Hoop-Axis*(3.1+Extra)));
        if (!TestTrue(TEXT("Long approach commits"),M.Commit(I,{}))) return false;
        for (int Tick=0;Tick<240 && M.Phase!=EPlay::Dunk;++Tick) M.Travel(1.f/60);
        // The last planted stride carries the player inward after the gather.
        const double Launch=V2::Distance(M.Origin,Hoop);
        TestTrue(TEXT("Launch reflects the extra reach"),M.Phase==EPlay::Dunk &&
            Launch>1.8+Extra && Launch<2.3+Extra);
        for (int Tick=0;Tick<240 && M.Phase==EPlay::Dunk;++Tick) M.Travel(1.f/60);
        TestTrue(TEXT("Plant survives until the finish"),M.Score[Side]==2);
    }
    return passed;
}

CORE_TEST(ManualDefense, "Core.Plugins.ManualDefense")
bool ManualDefense::RunTest(const FString&) {
    using A=FUltimateActivation;
    struct Stop : FMatchPlugin {
        int calls=0;
        bool Ultimate(FMatch&,int) override { ++calls; return true; }
    };
    for (int side : {0,1})
    for (bool earned : {false,true})
    for (bool local : {false,true})
    for (int seat : {0,1,2}) {
        FMatch m;
        m.Start(side,119,nullptr,180,false);
        m.ConfigureQuickMatch();
        m.Economy.Enabled=earned;
        const int i=m.First(side)+seat;
        m.Gain(m.First(1-side));
        m.Live=m.ControlAt=2;
        m.LocalTeams=local;
        m.Selected=m.First(side);
        for (int j:m.Players()) m.Cpu[j]=j!=m.Selected;
        auto& stop=static_cast<Stop&>(m.Attach(std::make_unique<Stop>(),1<<i));
        FAthleteRow card;
        card.Trigger="Auto";
        card.UltimateCost=100; // Legacy mode uses the card's own cost.
        card.UltimatePrimary=FMatchPlugin::Custom;
        card.UltimateActivation.Possession=A::EPossession::Defense;
        if (!TestTrue("Equip a defensive response",RimRoster::Equip(m,i,&card))) return false;
        m.A[i].Meter=m.ChargeCost(i);
        if (!TestTrue("Ready defensive card",m.CanFireUltimate(i,{}))) return false;
        m.Step(1.f/60,{});
        TestTrue("Idle defense preserves every teammate's charge",!stop.calls && m.CanAfford(i));
        // Give the controller to this defender, or return the side to the CPU.
        const bool spectator=seat==2;
        m.Human=spectator ? -1 : side;
        m.Selected=spectator ? -1 : i;
        for (int j:m.Players()) m.Cpu[j]=j!=m.Selected;
        FCommands input;
        input.Ultimate=!spectator;
        m.Script[i]=input;
        m.Step(1.f/60,local ? FCommands{} : input);
        TestTrue("Manual press or full CPU takeover fires once",stop.calls==1 && !m.CanAfford(i));
    }
    return passed;
}

CORE_TEST(PluginActivation, "Core.Plugins.Activation")
bool PluginActivation::RunTest(const FString&) {
    using A = FUltimateActivation;
    using Side = A::EPossession;
    using Role = A::ERole;
    using Zone = A::EZone;
    using Basket = A::EBasket;
    using Block = FMatch::EActivationBlock;
    struct Count : FMatchPlugin {
        int calls = 0;
        bool Ultimate(FMatch&, int) override { ++calls; return true; }
    };
    for (const char* court : {"", "Court_Scale85_Test"})
    for (int side : {0,1}) {
        FMatch m;
        m.Start(-1,119,nullptr,180,true,court,3);
        m.ConfigureQuickMatch();
        const int i=m.First(side), j=m.First(1-side);
        m.Gain(i);
        m.Live=m.ControlAt=2;
        auto& counter=static_cast<Count&>(m.Attach(std::make_unique<Count>(),1<<i));
        FAthleteRow card;
        card.UltimatePrimary=FMatchPlugin::Custom;
        card.UltimatePoints=2;
        card.UltimateActivation={Side::Offense,Role::Ballhandler,Zone::InsideArc,2.5f,8.f};
        if (!TestTrue("A card with no special-cased mechanic can use a zone",RimRoster::Equip(m,i,&card))) return false;
        auto& rule=m.Data[i].UltimateActivation;
        auto& p=m.A[i];
        p.Meter=m.ChargeCost(i);
        const V2 hoop=m.Rim(side),axis=hoop.GetSafeNormal();
        const double radius=m.ThreeLine();
        p.P=hoop-axis*radius;
        TestTrue("On the three-point line counts as inside",m.CanFireUltimate(i,{}));
        m.Phase=EPlay::Pass;
        TestFalse("An airborne pass leaves no ballhandler",m.CanFireUltimate(i,{}));
        m.Phase=EPlay::Carry;
        p.P-=axis*.01;
        TestFalse("No callback past the line",m.Commit(i,{}));
        TestTrue("Blocked attempts preserve the full charge",counter.calls==0 && m.CanAfford(i));
        TestEqual("HUD reason and hint share the same rejection",m.UltimateBlocker(i,{}),FString("beyond the arc"));
        TestEqual("HUD direction",m.UltHint(i),FString("MOVE INSIDE THE ARC"));
        p.P=hoop-axis*2.49;
        TestEqual("The range is measured from the basket",m.UltimateStartBlock(i),Block::TooClose);
        p.P=hoop-axis*2.5;
        TestTrue("Inclusive minimum",m.CanFireUltimate(i,{}));
        rule.Zone=Zone::StrictInsideArc;
        p.P=hoop-axis*radius;
        TestEqual("Strictly inside excludes the stripe",m.UltimateStartBlock(i),Block::OutsideArc);
        if (m.CornerThreeM>0 && m.CornerThreeM<radius) {
            for (double wing : {-1.,1.}) {
                p.P=hoop+V2(0,wing*m.CornerThreeM);
                TestFalse("Strict corner edge",m.UltimateLaunchSpot(i));
                rule.Zone=Zone::InsideArc;
                TestTrue("Ordinary corner edge",m.UltimateLaunchSpot(i));
                p.P.Y+=wing*.01;
                TestFalse("The cut corner is outside even inside the full circle",m.UltimateLaunchSpot(i));
                rule={Side::Offense,Role::Ballhandler,Zone::OutsideArc};
                rule.MaxBeyondM=.50f;
                p.P.Y=wing*(m.CornerThreeM+.51);
                TestEqual("Depth uses the painted straight corner",m.UltimateStartBlock(i),Block::PastBand);
                rule={Side::Offense,Role::Ballhandler,Zone::StrictInsideArc};
            }
        }
        rule={Side::Offense,Role::Ballhandler,Zone::OutsideArc};
        p.P=hoop-axis*radius;
        TestFalse("Outside does not include the stripe",m.UltimateLaunchSpot(i));
        rule.ArcMarginM=1;
        p.P=hoop-axis*(radius-1);
        TestTrue("The optional inner margin includes its endpoint",m.UltimateLaunchSpot(i));
        p.P+=axis*.01;
        TestFalse("Beyond the inner margin",m.UltimateLaunchSpot(i));
        rule={Side::Offense,Role::Ballhandler,Zone::Anywhere,0,2};
        p.P=hoop-axis*2;
        TestTrue("Inclusive maximum",m.UltimateLaunchSpot(i));
        p.P-=axis*.01;
        TestEqual("Outside the range",m.UltimateStartBlock(i),Block::TooFar);
        rule.ManualZone=Zone::Frontcourt;
        TestFalse("CPU keeps its band",m.CanFireUltimate(i,{}));
        m.Human=side; m.Selected=i; m.Cpu[i]=false;
        TestTrue("An explicit press exception replaces the band",m.CanFireUltimate(i,{}));
        p.P={};
        TestEqual("Half court is still short",m.UltimateStartBlock(i),Block::Backcourt);
        p.P=axis*.01;
        TestTrue("First step over half court",m.CanFireUltimate(i,{}));
        m.Gain(i+1);
        TestEqual("A manual override cannot change roles",m.UltimateStartBlock(i),Block::NeedsBall);
        rule={Side::Offense,Role::OffBall,Zone::Frontcourt};
        TestTrue("Off-ball teammate",m.CanFireUltimate(i,{}));
        m.Gain(i);
        TestEqual("Off-ball excludes the handler",m.UltimateStartBlock(i),Block::HasBall);
        m.Gain(j);
        TestEqual("Possession follows the team with the ball",m.UltimateStartBlock(i),Block::OnDefense);
        rule={Side::Defense,Role::Any,Zone::Paint,0,0,Basket::Own};
        p.P=-hoop;
        TestTrue("Defensive paint at either end",m.CanFireUltimate(i,{}));
        p.P.Y=m.KeyHalfWidthM+.01;
        TestEqual("Beside the key",m.UltimateStartBlock(i),Block::OutsidePaint);
        p.P=-axis*(m.T.Length*.5-m.KeyLengthM-.01);
        TestEqual("Beyond the foul line",m.UltimateStartBlock(i),Block::OutsidePaint);
        p.P=-hoop;
        rule.Basket=Basket::Opponent;
        TestFalse("Actor's scoring end differs from the ball team's basket",m.CanFireUltimate(i,{}));
        rule.Basket=Basket::Attacking;
        TestTrue("Attacking rim is the defended hoop on defense",m.CanFireUltimate(i,{}));
        m.Gain(i);
        TestEqual("Defensive trigger on offense",m.UltimateStartBlock(i),Block::OnOffense);
        rule.Possession=Side::Either;
        TestFalse("The attacking hoop changed ends",m.CanFireUltimate(i,{}));
        p.P=hoop;
        TestTrue("A legal press spends once",m.Commit(i,{}) && counter.calls==1 && m.Charge(i)==0);
    }
    return passed;
}

CORE_TEST(PluginEquip, "Core.Plugins.Equip")
bool PluginEquip::RunTest(const FString&) {
    using A=FUltimateActivation;
    FMatch m;
    Open(m);
    auto card=*RimRoster::Card(m,0,"luana_ferraz");
    card.UltimateActivation={A::EPossession::Offense,A::ERole::Ballhandler,A::EZone::InsideArc,2.5f,8.f};
    const FMatch::FShotSetup setup{};
    const auto athlete=m.Data[0].Id;
    if (!TestTrue("Combo",RimRoster::Equip(m,0,&card,&setup))) return false;
    struct DealProbe : FMatchPlugin {
        const FMatch::FShotSetup* track = nullptr;
        float maxM = 0;
        void Read(FMatch& view,int i) override {
            track=view.ShotSetup[i];
            maxM=view.Data[i].UltimateActivation.MaxM;
        }
    };
    auto& probe=static_cast<DealProbe&>(m.Attach(std::make_unique<DealProbe>(),1));
    Run(m,3);
    TestTrue("Delayed CPU court sees the same track and rule",probe.track==&setup && probe.maxM==8);
    card.UltimateActivation={};
    TestFalse("Missing rule on a stock move",RimRoster::Equip(m,0,&card));
    card.UltimateActivation=m.Data[0].UltimateActivation;
    card.UltimateActivation.MaxM=1;
    TestFalse("Reject a reversed band",RimRoster::Equip(m,0,&card));
    TestFalse("Unknown donor",RimRoster::GrantUltimate(m,0,"missing"));
    TestTrue("Rejected swap is atomic",m.Data[0].UltimateActivation.MaxM==8 && m.ShotSetup[0]==&setup);
    TestTrue("Donor swap",RimRoster::GrantUltimate(m,0,"amara_okafor"));
    TestTrue("Grant replaces restrictions and removes the setup",m.Data[0].Id==athlete && !m.ShotSetup[0] &&
        m.Data[0].UltimateActivation.Possession==A::EPossession::Defense &&
        m.Data[0].UltimateActivation.Basket==A::EBasket::Own && m.Data[0].UltimateActivation.MaxM==7);
    card.UltimateActivation.MaxM=8;
    TestTrue("Re-equip",RimRoster::Equip(m,0,&card,&setup));
    TestFalse("Orphan setup",RimRoster::Equip(m,0,nullptr,&setup));
    TestTrue("Lock clears every field",RimRoster::Equip(m,0,nullptr) && !m.HasUltimate(0) &&
        !m.Data[0].UltimateActivation.Configured() && !m.ShotSetup[0] && m.Data[0].Id==athlete);
    TestFalse("Invalid slot",RimRoster::Equip(m,-1,&card));
    for (const char* json : {"null","{}",R"({"Possession":"Defense","Role":"Ballhandler"})",
        R"({"Possession":"Offense","Zone":"Inherit"})",R"({"Possession":"Offense","Zone":"Unknown"})",
        R"({"Possession":"Offense","Max":8})",R"({"Possession":"Defense","MaxM":"8"})",
        R"({"Possession":"Either","ArcMarginM":1})",R"({"Possession":"Either","MinM":-1})"}) {
        FAthleteRow bad;
        TSharedPtr<FJsonObject> row;
        if (!TestTrue("Parse test row",FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(
                FString::Printf(TEXT("{\"UltimateActivation\":%s}"),json)),row))) return false;
        LoadCard(bad,*row);
        TestFalse("Malformed card does not grant a wider rule",bad.UltimateActivation.Valid());
    }
    return passed;
}

CORE_TEST(FShotSetupClock, "Core.Plugins.ShotSetup")
bool FShotSetupClock::RunTest(const FString&)
{
    const FMatch::FShotSetup Track={
        {{.1,.1},{.3,.2},{.2,.1},{-.9,-1},{-1,-1.2}}, {-.8,.2},
        {{0,{.4,.3,1}}, {62,{.1,.3,2.18}}}
    };
    for (const int I:{0,3})
    for (const bool Released:{false,true})
    {
        FMatch M;
        FName Names[]={"mina_takahashi","val_kovacs","dani_reyes","malik","amara_okafor","soraia_vance"};
        M.Start(-1,119,Names,180,true);
        RimRoster::Deal(M);
        M.ConfigureQuickMatch();
        M.Gain(I);
        M.Live=M.ControlAt=2;
        auto Card=*RimRoster::Card(M,I,"luana_ferraz");
        using A=FUltimateActivation;
        Card.UltimateActivation={A::EPossession::Offense,A::ERole::Ballhandler,A::EZone::InsideArc,2.5f,8.f};
        if (!TestTrue("Equip setup on a different player",RimRoster::Equip(M,I,&Card,&Track))) return false;
        M.A[I].Meter=M.ChargeCost(I);
        const V2 Hoop=M.Rim(M.Team),Axis=Hoop.GetSafeNormal();
        const int J=M.Opponents(I).Last();
        M.Ball=M.A[I].P=Hoop-Axis*(M.ThreeLine()-.4);
        M.A[I].Face=Axis;
        M.A[J].P=M.Ball+Axis;
        if (!TestTrue(TEXT("Can start inside the arc"),M.Commit(I,{}))) return false;
        TestTrue(TEXT("No counter or ordinary steal during the sell"),!M.AnswersTell(J) && !M.Window(I));
        for (int N=0;N<65;++N) M.Travel(1.f/60);
        if (!TestTrue(TEXT("Setup continues into the shot clock"),M.Phase==EPlay::Shot)) return false;
        if (Released)
        {
            for (int N=0;N<65;++N) M.Travel(1.f/60);
            TestTrue(TEXT("Plant outside the arc counts for three"),M.Points==M.T.Outside);
        }
        M.Clock=0;
        TestTrue(TEXT("The shot clock only stops a held ball"),M.ShotClockExpired()!=Released &&
            M.Phase==(Released ? EPlay::Shot : EPlay::Inbound));
    }
    return passed;
}

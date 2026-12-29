#include "roster/roster.h"
#include "fixture.h"
#include <string_view>
#include "LooseRace.h"

CORE_TEST(LiveFirstStep, "Core.LiveFirstStep")
bool LiveFirstStep::RunTest(const FString&) {
    FMatch match;
    match.Start(-1, 1863403328, nullptr, 300, true);
    RimBridge::ConfigureMatch(match, false);
    TestTrue(TEXT("Ordinary matches retain their opt-in setting"), !match.FirstStepEnabled);
    RimBridge::ConfigureLive(match);
    TestTrue(TEXT("Live enables First Step for CPU players"), match.FirstStepEnabled);
    return true;
}

CORE_TEST(BaselineRebound, "Core.BaselineRebound")
bool BaselineRebound::RunTest(const FString&) {
    FMatch Base;
    Base.Start(-1,119,nullptr,180,false);
    Base.Gain(0);
    Base.Live=3;
    for (auto& P:Base.ActiveAthletes()) P.Lock=10;
    for (int Sign : {-1,1})
    for (auto Finish : {EPlay::Shot,EPlay::Dunk})
    for (int Saver : {-1,1,3})
    {
        FMatch M=Base;
        M.Phase=Finish;
        const V2 Line(Sign*M.T.Length*.5,1.8);
        M.A[0].P=Line+V2(Sign*.5,0);
        M.A[0].Lock=0;
        M.Ball=Line-V2(Sign*.04,0);
        M.Z=1.2f;
        M.ReboundSpot=Line;
        M.Loose(0,true);
        LooseRace::Launch(M,FVector(Sign*1.5,0,0));
        M.Travel(.08f);
        TestTrue(TEXT("Airborne rebound stays live past the baseline, scorer cannot recover outside"),
            M.Phase==EPlay::Loose && M.OffCourt(0) && M.Ball!=M.Bound(M.Ball));
        if (Saver>=0)
        {
            M.A[Saver].P=Line-V2(Sign*.1,0);
            M.A[Saver].Lock=0;
            M.Travel(.01f);
            TestTrue(TEXT("Inbounds rebounder can rescue the ball"),M.Phase==EPlay::Carry && M.Owner==Saver);
        }
        else
        {
            for (int Tick=0;Tick<60 && M.Phase==EPlay::Loose;++Tick) M.Travel(1.f/60);
            TestTrue(TEXT("Landing beyond the line gives the other team possession"),M.Phase==EPlay::Inbound && M.Team==1);
        }
    }
    // A bounce just inside may cross the plane on its way back up.
    FMatch M=Base;
    M.Phase=EPlay::Shot;
    M.Ball={M.T.Length*.5-.025,1.8};
    M.Z=.13f;
    M.Loose(0,true);
    LooseRace::Launch(M,FVector(1,0,-2));
    M.Travel(.05f);
    TestTrue(TEXT("Inbounds bounce remains playable in the air"),
        M.Spill.Bounced && M.Phase==EPlay::Loose && M.Ball!=M.Bound(M.Ball));
    M.Travel(.4f);
    TestTrue(TEXT("Next floor contact is out"),M.Phase==EPlay::Inbound);
    return passed;
}

CORE_TEST(BlockMomentum,"Core.BlockMomentum")
bool BlockMomentum::RunTest(const FString&) {
    for(int hz:{60}) for(int side:{0,1}) for(bool cpu:{false,true}) for(V2 v:{V2(0,0),V2(1,0),V2(-3,0),V2(0,-2),V2(3,4),V2(8,0)}) {
        const FName six[]={"mina_takahashi","val_kovacs","ari","malik","kai","tala_dizon"};
        const int i=side*3;
        const float dt=1.f/hz;
        FMatch m;
        m.Start(side,119,six,180,cpu);
        m.Live=3;
        m.Gain(3-i);
        m.Selected=cpu ? -1 : i;
        TestTrue("Controller setup",m.HumanControlled(i)!=cpu);
        auto& p=m.A[i];
        p.Cancel();p.P=p.Prev={};p.Velocity=v;
        FCommands c;
        c.Jump=true;c.Move=V2(-1,0);
        FMatch replay=m;
        auto advance=[&](FCommands cmd){
            replay.A[i].Prev=replay.A[i].P;
            replay.Act(i,cmd,dt);
            m.Act(i,cmd,dt);
            const auto& q=replay.A[i];
            TestTrue("Exact replay through plant, flight and brake",p.P.Equals(q.P,0) &&
                p.Velocity.Equals(q.Velocity,0) && p.Air==q.Air && p.Lock==q.Lock);
        };
        advance(c);
        const V2 expected=v*.70;
        TestTrue("Plant uses approach, independent of stick",p.NormalJump && p.Stride.Equals(expected,.0001));
        for(int k=0;k<hz && p.Air;++k){
            p.Prev=p.P;
            advance({});
            TestTrue("70 percent approach speed on each flight tick",p.P.Equals(p.Prev+expected*dt,.0001));
        }
        // The plant consumes one tick. A sprint can outlast the landing lock.
        TestTrue("Landing within one stride tick",!p.Air && p.P.Equals(expected*m.T.Jump,expected.Size()*dt+.0001));
        const double stop=m.StopTime(i,expected.Size());
        for(int k=0;k*dt<stop+dt;++k){
            const double speed=p.Velocity.Size();
            replay.A[i].Lock=p.Lock=FMath::Max(0.f,p.Lock-dt);
            p.Prev=p.P;
            advance({});
            TestTrue("No acceleration after landing",p.Velocity.Size()<=speed+.001);
        }
        TestTrue("Stop within normal braking time",p.Velocity.IsNearlyZero());
    }
    return true;
}

CORE_TEST(PostSize, "Core.PostSize")
bool PostSize::RunTest(const FString&) {
    for (int team : {0,1}) {
        auto station = [&](int height, int guard, int power, bool blocked=false) {
            FMatch m;
            m.Start(0, 1, nullptr, 300, false);
            const int i = team * 3, j = 3 - i;
            m.Live = 3;
            m.Gain(i);
            const V2 in = m.Rim(team).GetSafeNormal();
            for (int k : m.Players()) m.A[k].P = {0, double(k)};
            auto& p = m.A[i];
            p.P = p.Prev = m.Ball = m.Rim(team) - in * 3.6;
            p.Face = -in;
            p.Mark = j;
            const V2 start = m.A[j].P = p.P + in * m.T.Gap;
            if (blocked) m.A[j+1].P = start + in * m.T.Body;
            m.Data[i].Hidden.CourtInches = height;
            m.Data[j].Hidden.CourtInches = guard;
            m.Data[i].Power = power;
            m.Data[j].Power = 70;
            FCommands c;
            c.Post = true;
            for (int tick=0; tick<72; ++tick)
                TestTrue("Hold for two bumps", m.PostUp(i,c,1.f/60));
            TestTrue("Still in contact", p.Post.Contact == j);
            return (m.A[j].P - start) | in;
        };
        const double big=station(81,70,70), same=station(76,76,70), small=station(70,81,70);
        const double strong=station(70,81,85), weak=station(81,70,55), wall=station(81,70,85,true);
        std::printf("Post team %d, two bumps (m): big %.4f same %.4f small %.4f strong %.4f weak %.4f wall %.4f\n",
                    team,big,same,small,strong,weak,wall);
        TestTrue("Size affects actual displacement", big > same && same > small && small > 0);
        TestTrue("Same class is neutral", station(79,84,70) == same && station(72,69,70) == same);
        TestTrue("Power dominates size", strong > big && weak == 0);
        TestTrue("Cannot push through another player", wall == 0);
    }
    return passed;
}

CORE_TEST(CrossShot, "Core.CrossShot")
bool CrossShot::RunTest(const FString&) {
    constexpr float dt = 1.f / 60;
    for (int side : {-1, 1}) for (bool tap : {false, true}) {
        FMatch m;
        m.Start(0, 1, nullptr, 300, false);
        m.Live = 3;
        m.Gain(0);
        m.Selected = 0;
        auto& p = m.A[0];
        for (int j : m.Players()) m.A[j].P = {-6, double(j)};
        p.P = p.Prev = m.Ball = m.Rim(0) - V2(6, 0);
        p.Face = {1, 0};
        m.Dribbling = true;
        FCommands c;
        c.Shoot = c.ShootHeld = true;
        c.Move = {0, double(side)};
        for (int i = 0; i < 24; ++i) {
            c.Shoot = i == 0;
            c.Release = tap && i == 3;
            c.ShootHeld = !tap || i < 3;
            m.Act(0, c, dt);
            m.Travel(dt);
            TestTrue("Bounce precedes the meter", p.CrossShot.Side == side && !p.Hold &&
                     p.ShotCue() == EShotCue::None);
        }
        TestTrue("Plant on requested side", p.P.Y * side > .8 && p.Left == (side < 0));
        m.Act(0, c, dt);
        TestTrue("Release selects pickup", !p.CrossShot.Side && p.DeadDribble &&
                 (tap ? p.Hold == 0 : p.ShotCue() == EShotCue::Jumper));
        if (tap) {
            const auto plant = p.P;
            m.Act(0, c, dt);
            TestTrue("No restart from pickup", p.P == plant && !p.Hold);
            c.Shoot = c.ShootHeld = true;
            c.Move = {};
            m.Act(0, c, dt);
            TestTrue("Can shoot after pickup", p.Hold && !p.CrossShot.Side);
        }
    }
    return passed;
}

// Isolate the downcourt steal from release-hand and error-roll scenarios.
CORE_TEST(Downcourt, "Core.Downcourt")
bool Downcourt::RunTest(const FString&) {
    for (bool defended : {false, true}) {
        FMatch m;
        m.Start(0, 97, nullptr, 180, false);
        m.Gain(0);
        m.Live = 3;
        for (int i : m.Players()) {
            auto& p = m.A[i];
            p.Cancel();
            p.P = p.Prev = {-6., double(i)};
            p.Velocity = {};
            p.Face = {-1, 0};
        }
        m.A[0].P = m.Ball = {};
        m.A[0].Face = {1, 0};
        m.A[1].P = {6, 0};
        m.Data[0].ReplacesMove = "Chest:Pass";
        m.Data[4].Steal = 95;
        if (defended) m.A[4].P = m.A[4].Prev = {4, 0};
        m.BeginPass(0, false, {}, 1);
        m.Travel(m.Duration);
        TestEqual("Receiver or lane defender controls the ball", m.Owner, defended ? 4 : 1);
        TestEqual("Only an interception earns a steal", m.BoxScore[4].Steals, int(defended));
    }
    return passed;
}

int main(int argc, char** argv) {
    if (!CoreTest::head || !RimBridge::InitDataTables("design/AI_TUNING.json") || !RimRoster::Load()) return 2;
    int failures = 0;
    auto run = [&](CoreTest* test) {
        std::printf("%s\n", test->name);
        if (!test->RunTest(FString()) || !test->passed) ++failures;
    };
    if (argc == 1) {
        for (auto* test = CoreTest::head; test; test = test->next) run(test);
    }
    for (int i = 1; i < argc; ++i) {
        auto* test = CoreTest::head;
        while (test && std::string_view(test->name) != argv[i]) test = test->next;
        if (!test) {
            std::fprintf(stderr, "Missing test: %s\n", argv[i]);
            return 2;
        }
        run(test);
    }
    return failures ? 1 : 0;
}

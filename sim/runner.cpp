// One fresh process per game keeps mutable engine globals out of later fixtures.
#include "host.h"
#include <charconv>
#include <fstream>
#include <iostream>
#include <iomanip>

namespace {
[[noreturn]] void fail(const char* message) {
    std::cerr << message << '\n';
    std::exit(1);
}

int parse(const char* arg, int max, int min = 1) {
    int n = 0;
    const char* end = arg + std::strlen(arg);
    auto result = std::from_chars(arg, end, n);
    if (result.ec != std::errc{} || result.ptr != end || n < min || n > max)
        fail("Invalid seed, game duration or stamina");
    return n;
}

const char* phase(EPlay p) {
    switch (p) {
        case EPlay::Inbound: return "inbound";
        case EPlay::Carry: return "carry";
        case EPlay::Tell: return "tell";
        case EPlay::Pass: return "pass";
        case EPlay::Shot: return "shot";
        case EPlay::Dunk: return "dunk";
        case EPlay::Loose: return "loose";
        case EPlay::Final: return "final";
    }
    fail("Unexpected play phase");
}

const char* route(ERoute r) {
    switch (r) {
        case ERoute::Space: return "space";
        case ERoute::Backdoor: return "backdoor";
        case ERoute::Flash: return "flash";
        case ERoute::Approach: return "approach";
        case ERoute::Set: return "set";
        case ERoute::Roll: return "roll";
        case ERoute::Face: return "face";
        case ERoute::Deny: return "deny";
        case ERoute::Help: return "help";
        case ERoute::Recover: return "recover";
        case ERoute::Box: return "box";
        case ERoute::Crash: return "crash";
        case ERoute::Outlet: return "outlet";
        case ERoute::Leak: return "leak";
        case ERoute::Pop: return "pop";
        case ERoute::Closeout: return "closeout";
        case ERoute::PostSeal: return "post_seal";
    }
    fail("Unexpected player route");
}

void frame(std::ostream& out, const FMatch& m, int tick) {
    out << tick << ',' << m.OT << ',' << m.Time << ',' << m.Clock << ',' << m.Id
        << ',' << m.Team << ',' << m.Owner << ',' << phase(m.Phase)
        << ',' << m.Score[0] << ',' << m.Score[1]
        << ',' << m.Ball.X << ',' << m.Ball.Y << ',' << m.Z;
    for (int i : m.Players()) {
        const auto& a = m.A[i];
        const auto& plan = m.Plans[i];
        out << ',' << a.P.X << ',' << a.P.Y << ',' << route(a.Route) << ',' << a.Mark
            << ',' << plan.Target.X << ',' << plan.Target.Y << ',' << a.Fuel;
    }
    out << '\n';
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 16 && argc != 17) fail("Use python3 -m sim");
    int seed = parse(argv[1], std::numeric_limits<int>::max(), 0);
    int seconds = parse(argv[2], 3600);
    if (!RimBridge::InitDataTables(argv[3])) fail("Failed to load Core data");
    FName lineup[6];
    for (int i = 0; i < 6; ++i) {
        lineup[i] = FName(argv[4+i]);
        auto* row = RimBridge::GRosterTable->FindRow<FAthleteRow>(lineup[i]);
        if (!row || !row->InPublicPool()) fail("Invalid player");
        for (int j = 0; j < i; ++j)
            if (lineup[i] == lineup[j]) fail("Duplicate player");
    }

    // The Live league uses a regular jumper, undilated time and no first-step boost.
    static FMatch m;
    m.Start(-1, seed, lineup, seconds, true, FString(), 3, 0);
    m.ConfigureQuickMatch();
    m.ManualDefense = true;
    m.T.Spin.Enabled = false;
    m.LegendaryDurationS = 0.f;
    m.T.Perfect = .60f;
    m.FirstStepEnabled = false;
    m.T.Dilation = 1.f;
    for (int i : m.Players()) {
        const int stamina = parse(argv[10+i], 99, 40);
        m.Data[i].CinemaRate = 1.f;
        m.A[i].TurboLimit = stamina <= 80 ? stamina + 20.f : 2.f * stamina - 60.f;
        m.A[i].Fuel = m.A[i].TurboLimit;
    }
    m.OvertimeSeconds = 60.f;
    if (m.PlayerCount() != 6 || m.Human != -1) fail("Expected CPU 3v3");

    std::ofstream trace;
    if (argc == 17) {
        trace.open(argv[16]);
        if (!trace) fail("Cannot open trace");
        trace << std::setprecision(9)
              << "tick,ot,clock,shot_clock,poss,side,owner,phase,home,away,ball_x,ball_y,ball_z";
        for (int i : m.Players()) trace << ",x" << i << ",y" << i
            << ",route" << i << ",mark" << i << ",target_x" << i << ",target_y" << i << ",fuel" << i;
        trace << '\n';
        frame(trace, m, 0);
    }
    int tick = 0;
    // Emit only numeric and fixed vocabulary fields. The caller owns roster labels.
    std::cout << std::setprecision(8);
    ShotOpenness::OnRelease.AddLambda([&tick](const FMatch& game, int i,
                 const FShotGrade& grade, const ShotOpenness::FRead& read) {
        using ShotOpenness::EBand;
        const char* band = read.Band == EBand::WideOpen ? "wide_open" :
                           read.Band == EBand::OpenIsh ? "open_ish" : "contested";
        std::cout << R"({"event":"release","tick":)" << tick
                  << R"(,"ot":)" << game.OT << R"(,"clock":)" << game.Time
                  << R"(,"poss":)" << game.Id << R"(,"slot":)" << i
                  << R"(,"points":)" << grade.Points << R"(,"x":)" << game.A[i].P.X
                  << R"(,"y":)" << game.A[i].P.Y << R"(,"defender":)" << read.Defender
                  << R"(,"gap_m":)" << read.GapM << R"(,"contest":)" << read.Team
                  << R"(,"space":")" << band << R"(","timing":")" << grade.TimingLabel()
                  << R"(","chance_pct":)" << game.ChancePct << "}\n";
    });
    int possessions[2]{};
    int previous = 0;
    auto possession = [&] {
        if (m.Id == previous) return;
        if (m.Id != previous + 1) fail("Skipped possession");
        previous = m.Id;
        ++possessions[m.Team];
        std::cout << R"({"event":"possession","tick":)" << tick << R"(,"ot":)" << m.OT
                  << R"(,"clock":)" << m.Time << R"(,"poss":)" << m.Id
                  << R"(,"side":)" << m.Team << "}\n";
    };
    int playerPoints[6]{};
    possession();
    while (m.Phase != EPlay::Final) {
        if (++tick > 60 * (seconds * 3 + 1800)) fail("Match never reached final");
        int before[2] = {m.Score[0], m.Score[1]};
        const int id = m.Id, period = m.OT;
        m.Step(1.f/60.f, FCommands{});
        if (trace.is_open()) frame(trace, m, tick);
        for (int side = 0; side < 2; ++side) {
            if (m.Score[side] == before[side]) continue;
            int scorer = -1;
            for (int i : m.Players()) {
                if (playerPoints[i] == m.BoxScore[i].Points) continue;
                scorer = i;
                playerPoints[i] = m.BoxScore[i].Points;
            }
            if (scorer < 0 || scorer / 3 != side) fail("Missing scorer");
            std::cout << R"({"event":"score","tick":)" << tick << R"(,"poss":)" << id
                      << R"(,"slot":)" << scorer << R"(,"ot":)" << period
                      << R"(,"clock":)" << (m.OT == period ? m.Time : 0.f)
                      << R"(,"side":)" << side << R"(,"points":)" << m.Score[side]-before[side]
                      << R"(,"home":)" << m.Score[0] << R"(,"away":)" << m.Score[1] << "}\n";
        }
        possession();
    }
    if (trace.is_open()) {
        trace.close();
        if (!trace) fail("Trace write failed");
    }
    std::cout << R"({"event":"final","ticks":)" << tick << R"(,"ot":)" << m.OT
              << R"(,"opening":)" << m.Opening << R"(,"score":[)" << m.Score[0] << ','
              << m.Score[1] << R"(],"possessions":[)" << possessions[0] << ',' << possessions[1]
              << R"(],"box":[)";
    for (int i : m.Players()) {
        const auto& b = m.BoxScore[i];
        std::cout << (i ? "," : "") << R"({"pts":)" << b.Points << R"(,"fgm":)" << b.FieldGoals
                  << R"(,"fga":)" << b.Attempts << R"(,"tpm":)" << b.Threes
                  << R"(,"tpa":)" << b.ThreeAttempts << R"(,"reb":)" << b.Rebounds
                  << R"(,"ast":)" << b.Assists << R"(,"stl":)" << b.Steals
                  << R"(,"blk":)" << b.Blocks << R"(,"tov":)" << m.A[i].Turnovers
                  << R"(,"dunks":)" << b.Dunks << R"(,"ults":)" << b.Ultimates << '}';
    }
    std::cout << "]}\n";
    return 0;
}

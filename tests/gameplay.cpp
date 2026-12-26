#include "host.h"
#include "Misc/AutomationTest.h"
#include <string_view>

// Isolate the downcourt steal from release-hand and error-roll scenarios.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(Downcourt, "Core.Downcourt", 0)
bool Downcourt::RunTest(const FString&) {
    for (bool defended : {false, true}) {
        FMatch m;
        m.Start(0, 97, nullptr, 180, false, FString(), 3);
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
    if (!CoreTest::head || !RimBridge::InitDataTables("design/AI_TUNING.json")) return 2;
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

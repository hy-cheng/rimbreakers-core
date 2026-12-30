#include "roster/roster.h"
#include "Scouting.h"
#include "fixture.h"
#include "perceived_bot.h"

CORE_TEST(FSharedStopSetup, "T3.Policy.SharedStopSetup")
bool FSharedStopSetup::RunTest(const FString &)
{
    constexpr int Size = 3;
        for (int Side : {0, 1})
        {
            FName Roster[] = {"dani_reyes", "ji_yeon_park", "soraia_vance",
                              "val_kovacs", "nour_el_sayed", "tala_dizon"};
            const int Stop = (Side + 1) * Size - 1;
            Roster[Stop] = "freya_lindqvist";
            FMatch M;
            M.Start(-1, 119, Roster, 180, false);
            RimRoster::Deal(M);
            const int Handler = M.First(1 - Side);
            M.Gain(Handler);
            M.Live = 5;
            const auto Hoop = M.Rim(M.Team);
            const auto Axis = HoopsAI::Unit(Hoop);
            auto &P = M.A[Stop];
            P.Cancel();
            P.Meter = FMath::CeilToInt(M.ChargeCost(Stop) * M.T.Ability.PrimeFraction);
            P.P = Hoop - Axis * (M.Data[Stop].UltimateRadiusM + 1);
            M.A[Handler].P = Hoop - Axis * 4.;
            FMatch Empty=M;
            Empty.A[Stop].Meter=0;
            PerceivedBot(M, Stop, 1 / M.T.Decision.Hz);
            PerceivedBot(Empty, Stop, 1 / M.T.Decision.Hz);
            TestTrue(TEXT("A nearly charged counter does not pull the defender off the assignment"),
                     M.Plans[Stop].Urgent==Empty.Plans[Stop].Urgent &&
                     M.Plans[Stop].Target.Equals(Empty.Plans[Stop].Target) &&
                     M.A[Stop].Mark==Empty.A[Stop].Mark);
        }
    return true;
}

#include "roster/roster.h"
#include "Match.h"
#include "fixture.h"
#include "Misc/ScopeExit.h"

CORE_TEST(FLocalMatchStabilityTest, "T3.Stability.LocalMatches")
bool FLocalMatchStabilityTest::RunTest(const FString&)
{
    // Solo, co-op, versus and all six seats. Script only controller edges,
    // keep real clocks, collisions, turnovers, freezes and timed overtime.
    for (int Seats : {1,3,9,11,63})
    {
        FMatch M;
        M.Start(-1,119,nullptr,60,false,FString(),3);
        RimRoster::Deal(M);
        M.LocalTeams=true;
        for (int I:M.Players()) M.Cpu[I]=(Seats&(1<<I))==0;
        for (int Tick=0;Tick<60*240 && M.Phase!=EPlay::Final;++Tick)
        {
            for (int I:M.Players())
            {
                auto& C=M.Script[I];
                C={};
                if (M.Cpu[I]) continue;
                const auto& P=M.A[I];
                const bool Ball=M.Owner==I && M.Phase==EPlay::Carry;
                const V2 In=(M.Rim(M.TeamOf(I))-P.P).GetSafeNormal();
                C.Move=Ball ? In : (M.Ball-P.P).GetSafeNormal();
                C.Release=P.Hold>=M.T.Perfect;
                if (Ball && P.Free())
                {
                    C.Ultimate=M.CanUltimate(I,In);
                    C.Shoot=!C.Ultimate && (V2::Distance(P.P,M.Rim(M.TeamOf(I)))<5 || M.Clock<3);
                    if (C.Shoot && M.Id%2) C.Move=-In;
                }
                else if (M.TeamOf(I)!=M.Team) C.Reach=Tick%90==0;
            }
            M.Step(1.f/60,{});
        }
        TestTrue(*FString::Printf(TEXT("Seats %d reach final within four minutes"),Seats),M.Phase==EPlay::Final);
    }
    return true;
}

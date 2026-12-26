#include "Match.h"
#include "fixture.h"
#include "Misc/ScopeExit.h"

CORE_TEST(FLocalMatchStabilityTest, "T3.Stability.LocalMatches")
bool FLocalMatchStabilityTest::RunTest(const FString&)
{
    // Solo, co-op, versus, three and four seats. Script only controller edges,
    // keep real clocks, collisions, turnovers, freezes and timed overtime.
    for (int Seats : {1,3,5,7,15})
    {
        FMatch M;
        M.Start(-1,119,nullptr,60); // Seat lobby owns selection for both teams.
        M.LocalTeams=true;
        for (int I=0;I<4;++I) M.Cpu[I]=(Seats&(1<<I))==0;
        for (int Tick=0;Tick<60*240 && M.Phase!=EPlay::Final;++Tick)
        {
            for (int I=0;I<4;++I)
            {
                auto& C=M.Script[I];
                C={};
                if (M.Cpu[I]) continue;
                const auto& P=M.A[I];
                const bool Ball=M.Owner==I && M.Phase==EPlay::Carry;
                const V2 In=(M.Rim(I/2)-P.P).GetSafeNormal();
                C.Move=Ball ? In : (M.Ball-P.P).GetSafeNormal();
                C.Release=P.Hold>=M.T.Perfect;
                if (Ball && P.Free())
                {
                    C.Ultimate=M.CanUltimate(I,In);
                    C.Shoot=!C.Ultimate && (V2::Distance(P.P,M.Rim(I/2))<5 || M.Clock<3);
                    if (C.Shoot && M.Id%2) C.Move=-In;
                }
                else if (I/2!=M.Team) C.Reach=Tick%90==0;
            }
            M.Step(1.f/60,{});
        }
        TestTrue(*FString::Printf(TEXT("Seats %d reach final within four minutes"),Seats),M.Phase==EPlay::Final);
    }
    return true;
}

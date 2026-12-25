#include "Match.h"
#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCounterReachTest,"T3.Defense.CounterReach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCounterReachTest::RunTest(const FString&)
{
    FName Names[]={"val_kovacs","ji_yeon_park","dani_reyes","mina_takahashi","amara_okafor","freya_lindqvist"};
    for (int Side:{0,1})
    {
        if (Side) for (int I=0;I<3;++I) Swap(Names[I],Names[I+3]);
        for (int K:{0,1,2})
        {
            FMatch M;
            M.Start(-1,119,Names,180,true,FString(),3);
            M.ConfigureQuickMatch();
            const int H=M.First(Side),D=M.First(1-Side)+K;
            M.Gain(H);
            M.Live=3;
            const V2 Rim=M.Rim(Side), In=Rim.GetSafeNormal();
            auto& P=M.A[D];
            P.Meter=M.ChargeCost(D,true);
            P.P=Rim-In;
            P.Face=-In;
            P.Plant=M.T.PlantTime;
            M.A[H].Committed=true;
            M.A[H].Finish=EFinish::Power;
            const double Reach=K ? 2.5 : 2.;
            M.Origin=P.P-In;
            M.Ball=M.A[H].P=P.P-In*(Reach+.01);
            TestFalse(TEXT("Outside live reach"),M.CanUltimate(D,{}));
            TestFalse(TEXT("Card refuses distant counter"),FCardState(M,D).CanFire);
            TestFalse(TEXT("No remote debit"),M.Commit(D,{}));
            if (K==2)
            {
                // Both participants are in the rim zones and the origin is close.
                // The live shooter is beyond reach on the opposite side of the lane.
                auto Shot=M;
                Shot.Phase=EPlay::Shot;
                Shot.Goal=Rim;
                Shot.Duration=1;
                Shot.Elapsed=.1f;
                Shot.A[H].P=P.P-In*6;
                TestTrue(TEXT("Seat Filler refuses stale origin"),Shot.UltimateBlocker(D,{})==TEXT("too far"));
                TestFalse(TEXT("No remote swat"),Shot.Commit(D,{}));
            }
            M.Ball=M.A[H].P=P.P-In*Reach;
            P.Face=In;
            TestFalse(TEXT("Back turned"),M.CanUltimate(D,{}));
            P.Face=-In;
            TestTrue(TEXT("Legal edge lights card"),FCardState(M,D).CanFire);
            TestTrue(TEXT("Legal edge commits"),M.Commit(D,{}));
        }
    }
    return true;
}
#endif

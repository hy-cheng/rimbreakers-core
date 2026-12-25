#include "Scouting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISignatureGather,"T3.Policy.Finish.EquippedGather",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAISignatureGather::RunTest(const FString &)
{
    using namespace HoopsAI;
    constexpr int Size = 3;
    for (int Side : {0,1})
    {
        FMatch M;
        M.Start(-1,404,nullptr,180,true,FString(),Size);
        M.ConfigureQuickMatch();
        const int I=M.First(Side);
        M.Gain(I);
        M.Live=5;
        M.Clock=M.T.Possession;
        const V2 Rim=M.Rim(Side), In=Unit(Rim);
        for (int J:M.Players())
        {
            auto &Q=M.A[J];
            Q.Cancel();
            Q.P=Q.Prev=M.Rim(1-Side)+V2(0,J-2);
            Q.Velocity={};
            Q.Meter=0;
        }
        // Equip an actual slot. Neither the attempt nor the outcome is staged.
        M.SigEquipped[I]=true;
        M.SigEquip[I]=SigMoves::Defaults(Side ? "ji_yeon_park" : "val_kovacs");
        auto &P=M.A[I];
        P.P=P.Prev=M.Ball=Rim-In*4.;
        P.Face=In;
        P.Velocity=In*M.Speed(I,true);
        const float Cost=M.T.DunkCost+M.SigSlots(I).Cost;
        FCommands Input;
        Input.Move=In;
        Input.Turbo=true;
        const FPlanRead R(M,I);
        P.Fuel=Cost-1;
        TestFalse(TEXT("Reserve both turbo charges"),R.SignatureDunk(Input) || Input.SigHeld);
        P.Fuel=M.T.MaxTurbo;
        P.P=Rim-In*5.;
        TestFalse(TEXT("Never pay outside the track"),R.SignatureDunk(Input));
        P.P=M.Ball;
        M.A[M.First(1-Side)].P=Rim-In*2.;
        TestFalse(TEXT("Lane closed"),R.SignatureDunk(Input));
        M.A[M.First(1-Side)].P=M.Rim(1-Side);
        const float Before=P.Fuel;
        constexpr float Dt=1.f/60;
        const FCommands C=M.Bot(I,Dt);
        TestTrue(TEXT("LT+RT+X from the shared planner"),C.Shoot && C.SigHeld && C.Turbo && !C.Special &&
            !C.Ultimate && M.Choose(I,C)==EFinish::Power && P.Fuel==Before);
        M.Act(I,C,Dt);
        const auto *Track=M.DunkTrack();
        UE_LOG(LogTemp,Display,TEXT("SIG_GATHER size=%d side=%d LT=%d RT=%d X=%d slot=%s clip=%s debit=%.2f"),
            Size,Side,int(C.SigHeld),int(C.Turbo),int(C.Shoot),*P.SigId.ToString(),
            Track ? Track->Clip : TEXT("untracked"),Before-P.Fuel);
        TestTrue(TEXT("Actual paid ground takeoff"),M.Phase==EPlay::Dunk && Track &&
            FName(Track->Clip)==FName(Side ? TEXT("Dunk_I") : TEXT("Dunk_H")) &&
            P.SigMove==SigMoves::EMove::Dunk && FMath::IsNearlyEqual(P.Fuel,Before-Cost));
    }
    return true;
}
#endif

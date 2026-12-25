#include "Scouting.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardCushionTest,"T3.Defense.StationaryCushion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGuardCushionTest::RunTest(const FString&)
{
    using namespace HoopsAI;
    // Exercise the CPU plan, pressure stick and movement. Isolate distance
    // from independent reach attempts, switches and other players' collisions.
    constexpr float Dt=1.f/60;
    constexpr int Size=3;
    for (int Rating:{45,75,95})
    for (double Range:{4.,6.,7.9})
    for (double Wing:{-0.5,0.,0.5})
    for (bool Scout:{false,true})
    for (bool Paid:{false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,true,FString(),Size);
        M.Gain(0);
        M.Live=8;
        M.Clock=12;
        M.TeamReach[1]=2;
        M.DefenseRules.LockBaseChance=Paid ? 1.f : 0.f;
        M.DefenseRules.LockThreatBonus=M.DefenseRules.LockHotBonus=0;
        M.DefenseRules.LockLateBonus=M.DefenseRules.LockExposedBonus=0;
        auto& H=M.A[0];
        auto& D=M.A[Size];
        const V2 In=V2(1,Wing).GetSafeNormal();
        H.P=M.Ball=M.Rim(0)-In*Range;
        H.Face=In;
        H.Mark=Size;
        H.Velocity={};
        D.P=H.P+In*1.3;
        D.Mark=0;
        D.Face=-In;
        D.Meter=0;
        D.Fuel=M.T.MaxTurbo;
        M.Data[0].Range=Rating;
        M.Data[0].Handle=M.Data[0].Pace=95;
        if (Scout) M.DefenseRules.ScoutedDrivers.Add(M.Data[0].Id);
        const bool Sag=Scout || (M.BeyondThree(Range,H.P.Y) && M.Data[0].ArcShot()<M.DefenseRules.PoorShooterBelow);
        for (int K=0;K<90;++K)
        {
            if (K%3==0)
            {
                auto& N=M.Plans[Size];
                N={};
                N.Owner=0;
                N.Phase=M.Phase;
                N.Selected=M.Selected;
                N.Id=M.Id;
                Guard(M,FPlanRead(M,Size),3*Dt);
            }
            D.Prev=D.P;
            auto C=M.Steer(Size,Dt);
            M.AssistLockdown(Size,C,false);
            D.Stance=C.Stance ? D.Stance+Dt : 0;
            D.Brace=C.Stance;
            M.Turn(D,M.MovementLook(Size,C,H.P),Dt,Size);
            M.Act(Size,C,Dt);
            M.RefreshDefense(Dt);
            M.Live+=Dt;
        }
        const double Distance=V2::Distance(H.P,D.P);
        UE_LOG(LogTemp,Display,TEXT("CUSHION size=%d rating=%d rim=%.1f wing=%.1f scout=%d sag=%d gap=%.4f set=%d"),
            Size,Rating,Range,Wing,int(Scout),int(Sag),Distance,int(M.ContainingDefender(0)==Size));
        const double Target=M.Plans[Size].GuardDepthM;
        TestTrue(TEXT("Defender settles at the matchup depth"),Target>0 && FMath::Abs(Distance-Target)<.20);
        if (Target>M.DefenseRules.EnterM)
            TestFalse(TEXT("A paid lock cannot erase the drop"),M.IsLockedDown(Size));
        if (Distance<=M.DefenseRules.EnterM && M.Facing(D,H.P))
            TestEqual(TEXT("Set defender owns containment"),M.ContainingDefender(0),Size);
    }
    return true;
}
#endif

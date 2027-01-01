#include "Scouting.h"
#include "fixture.h"

namespace
{
// The AI chooses at 20 Hz. Exercise every motor tick, including the
// pressure assist that used to pull a correct target back onto the ball.
double Settle(FMatch& M)
{
    using namespace HoopsAI;
    constexpr float Dt=1.f/60;
    constexpr int I=FMatch::TeamSize;
    auto& D=M.A[I];
    const auto& H=M.A[0];
    double Closest=V2::Distance(H.P,D.P);
    for (int K=0;K<90;++K)
    {
        if (K%3==0)
        {
            auto& N=M.Plans[I];
            N={};
            N.Owner=0;
            N.Phase=M.Phase;
            N.Selected=M.Selected;
            N.Id=M.Id;
            Guard(M,FPlanRead(M,I),3*Dt);
        }
        D.Prev=D.P;
        auto C=M.Steer(I,Dt);
        M.AssistLockdown(I,C,false);
        D.Stance=C.Stance ? D.Stance+Dt : 0;
        D.Brace=C.Stance;
        M.Turn(D,M.MovementLook(I,C,H.P),Dt,I);
        M.Act(I,C,Dt);
        M.RefreshDefense(Dt);
        M.Live+=Dt;
        Closest=FMath::Min(Closest,V2::Distance(H.P,D.P));
    }
    return Closest;
}
}

CORE_TEST(FGuardCushionTest, "T3.Defense.StationaryCushion")
bool FGuardCushionTest::RunTest(const FString&)
{
    using namespace HoopsAI;
    // Exercise the CPU plan, pressure stick and movement. Isolate distance
    // from independent reach attempts, switches and other players' collisions.
    constexpr int Size=FMatch::TeamSize;
    for (int Rating:{45,75,95})
    for (double Range:{4.,6.,7.9})
    for (double Wing:{-0.5,0.,0.5})
    for (bool Scout:{false,true})
    for (bool Paid:{false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,true);
        M.Gain(0);
        M.Live=8;
        M.Clock=12;
        M.TeamReach[1]=2;
        M.DefenseRules.TurboLockdown=Paid;
        M.DefenseRules.LockBaseChance=1.f;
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
        Settle(M);
        const double Distance=V2::Distance(H.P,D.P);
        const double Target=M.Plans[Size].GuardDepthM;
        TestTrue(TEXT("Defender settles at the matchup depth"),Target>0 && FMath::Abs(Distance-Target)<.20);
        if (Target>M.DefenseRules.EnterM)
            TestFalse(TEXT("A paid lock cannot erase the drop"),M.IsLockedDown(Size));
        if (Distance<=M.DefenseRules.EnterM && M.Facing(D,H.P))
            TestEqual(TEXT("Set defender owns containment"),M.ContainingDefender(0),Size);
    }
    return true;
}

CORE_TEST(FDropCoverage, "T3.Defense.DropCoverage")
bool FDropCoverage::RunTest(const FString&)
{
    using namespace HoopsAI;
    const FName Six[]={"kai","val_kovacs","nour_el_sayed","malik","freya_lindqvist","mina_takahashi"};
    for (double Wing:{-.35,.35})
    {
        FMatch M;
        M.Start(-1,119,Six,300,true);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=8;
        M.Clock=12;
        M.TeamReach[1]=2;
        auto& H=M.A[0];
        auto& D=M.A[3];
        const auto In=V2(1,Wing).GetSafeNormal();
        H.Prev=H.P=M.Ball=M.Rim(0)-In*7.65;
        H.Face=In;
        H.Mark=3;
        H.Velocity={};
        D.Prev=D.P=H.P+In*2.4;
        D.Mark=0;
        D.Face=-In;
        D.Fuel=M.T.MaxTurbo;
        D.Velocity={};
        M.A[4].P={-2,6};
        M.A[5].P={-2,-6};
        M.Data[0].Pace=84;
        M.Data[0].Range=45;
        M.Data[3].Pace=47;
        auto Compare=[&](int Pace,int Range)
        {
            FMatch Trial=M;
            Trial.Data[3].Pace=Pace;
            Trial.Data[0].Range=Range;
            Settle(Trial);
            return Gap(Trial.A[0].P,Trial.A[3].P);
        };
        const double Shooter=Compare(47,99);
        const double EqualPace=Compare(84,45);
        H.DeadDribble=true;
        const double Pickup=Compare(47,45);
        H.DeadDribble=false;
        const double Closest=Settle(M);
        const double Drop=Gap(H.P,D.P);
        TestTrue(TEXT("Stay closer to an elite shooter"),Shooter+.4<Drop);
        TestTrue(TEXT("Quicker feet need less cushion"),EqualPace+.3<Drop);
        TestTrue(TEXT("No drive risk after pickup"),Pickup+.3<Drop);
        TestTrue(TEXT("Close under control without running through the drop"),
            Drop>1.75 && Closest>=Drop-.15 && Drop<2.15);
        const auto& N=M.Plans[3];
        auto& Help=M.Audit.Help;
        Help.Id=M.Id;
        Help.Handler=0;
        Help.Helper=3;
        Help.Up=true;
        TestTrue(TEXT("Show inside a fast driver's screen"),
            GuardHelp(M,M,3) && ((N.Target-H.P)|In)>1.5);
        M.Data[0].Range=99;
        TestTrue(TEXT("Show level for a real pull-up threat"),
            GuardHelp(M,M,3) && FMath::Abs((N.Target-H.P)|In)<.1);
    }
    return true;
}

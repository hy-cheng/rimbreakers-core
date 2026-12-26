#include "PressureSlow.h"
#include "Match.h"
#include "ShotOpenness.h"
#include "fixture.h"
#include "DribbleRead.h"
CORE_TEST(FGuardPressureTest, "T3.Defense.PressureSlow")
bool FGuardPressureTest::RunTest(const FString&)
{
    for (int Side:{0,1})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,true,FString(),3);
        const int H=M.First(Side), D=M.First(1-Side);
        M.Gain(H);
        M.Live=2;
        M.A[H].P={};
        const V2 In=M.Rim(Side).GetSafeNormal(), Across(-In.Y,In.X);
        M.Data[H].Handle=60;
        for (int J:M.Opponents(H))
        {
            M.A[J].P=In*4.;
            M.A[J].Face=-In;
            M.Data[J].Steal=60;
        }
        auto& Q=M.A[D];
        auto& Help=M.A[D+1];
        auto Check=[&](const TCHAR* Name,float Scale)
        {
            TestTrue(Name,FMath::IsNearlyEqual(PressureSlow(M,H),Scale,1.e-6f));
        };
        Check(TEXT("Free"),1);
        const V2 Top=In*M.Speed(H,true);
        const V2 Launch=M.Motor(H,{},Top,1.f/60);
        Q.P=In*1.51;
        Check(TEXT("Beyond pressure range"),1);
        Q.P=In*1.5;
        Check(TEXT("Facing at radius"),.9344f);
        TestTrue(TEXT("Launch shares the softer speed penalty"),
            M.Motor(H,{},Top,1.f/60).Equals(Launch*.9344,1.e-5));
        TestTrue(TEXT("Lower acceleration"),M.Motor(H,{},Top,1.f/60).Size()<Launch.Size());
        TestTrue(TEXT("Turbo still helps"),M.Motor(H,In*M.Speed(H),Top,1.f/60).Size()>M.Speed(H));
        TestTrue(TEXT("Turbo cap"),M.Motor(H,Top,Top,1.f/60).Size()<Top.Size());
        const V2 Stop=M.Motor(H,Top,{},1.f/60);
        Q.P=In*3.;
        TestTrue(TEXT("Braking unaffected"),Stop.Equals(M.Motor(H,Top,{},1.f/60)));
        Q.P=In;
        M.Selected=H;
        Check(TEXT("Pad equals CPU"),.9344f);
        Q.Mark=H;
        M.A[H].Mark=D;
        Q.Fuel=50;
        Q.Stance=.1f;
        TestTrue(TEXT("Square defender still contains"),M.IsContained(H));
        const V2 Out=M.AngleDirection(H);
        M.A[H].Velocity=-Out*3;
        M.Data[D].Pace=60;
        for (bool Human:{true,false})
        {
            FCommands C;
            M.AssistLockdown(D,C,Human);
            TestTrue(TEXT("Passive pull retains 82 percent of the rating cap"),
                C.Move.Equals(-Out*(.82*60*(.0016+.0012)),1.e-5));
            C.Move=Out*.5;
            M.AssistLockdown(D,C,Human);
            TestTrue(TEXT("Deliberate shade stays manual"),C.Move.Equals(Out*.5));
        }
        M.A[H].Velocity={};
        Q.Face=-In;
        Q.P=In*.1+Across*1.2;
        Q.Face=-Q.P.GetSafeNormal();
        TestFalse(TEXT("Open shoulder leaves containment"),M.IsContained(H));
        Check(TEXT("Cleared shoulder releases slowdown"),1);
        Q.P=In*.25+Across*.8;
        Q.Face=-Q.P.GetSafeNormal();
        TestTrue(TEXT("Partial leverage eases the drag"),PressureSlow(M,H)>.9344f && PressureSlow(M,H)<1.f);
        Q.P=In;
        Q.Face=-In;
        Q.Stun=.2f;
        Check(TEXT("Stunned guard cannot contain"),1);
        Q.Stun=0;
        Q.Air=.2f;
        Check(TEXT("Airborne guard cannot contain"),1);
        Q.Air=0;
        Q.P=-In*.1+Across*1.2;
        Q.Face=-Q.P.GetSafeNormal();
        Check(TEXT("Turned corner releases slowdown"),1);
        Q.P=-In;
        Q.Face=In;
        Check(TEXT("Behind"),1);
        Q.P=In;
        Q.Face=In;
        Check(TEXT("Facing away"),1);
        Q.Face=-In;
        Q.GuardState.Handler=H;
        Q.Fuel=50;
        Check(TEXT("Lockdown"),.85f);
        Help.P=Across;
        Help.Face=-Across;
        Check(TEXT("Double replaces lock"),.78f);
        Q.GuardState.Handler=-1;
        Check(TEXT("Passive double softens once"),.8196f);
        Q.GuardState.Handler=H;
        M.Data[H].Handle=10;
        Check(TEXT("Floor"),.75f);
        M.Data[H].Handle=80;
        TestTrue(TEXT("Effective skill"),FMath::IsNearlyEqual(PressureSlow(M,H),.80f,1.e-6f));
        M.Data[H].Handle=60;
        DribbleRead::Earn(M,D,false,1);
        Check(TEXT("Help at the hip cannot hold an open lane"),1);
        Help.P=In;
        Help.Face=-In;
        Check(TEXT("Rotated help can contain on its own"),.9344f);
        Help.P=Across;
        Help.Face=-Across;
        DribbleRead::Earn(M,D+1,false,3);
        Check(TEXT("Pump clears help"),1);
        M.Live+=2;
        Check(TEXT("Pressure returns"),.78f);
        TestEqual(TEXT("Noncarrier"),PressureSlow(M,D),1.f);
    }
    return true;
}

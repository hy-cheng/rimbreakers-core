#include "Match.h"
#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// Air Mail (Nour, SplitLaser) glides its runner from the catch to the rim for a guaranteed slam.
// b0001 let any teammate ahead receive it, so runners slammed from 13-19 m out. The shared
// FMatch::CanUltimate (via UltimatePartner) now requires the runner inside UltimatePartnerRimM,
// and the ready card, human LB, AI and AUTO all read that one check.
// 19 Dec (director, 3v3): the runner also catches and takes off strictly inside the arc, and Nour
// throws from the frontcourt only. The 12 m circle stays the cap outside 3v3.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAirMailRangeTest,"T3.Ultimates.AirMailRange",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAirMailRangeTest::RunTest(const FString&)
{
    const FName Lineup[]={"nour_el_sayed","val_kovacs","luana_ferraz","amara_okafor","mina_takahashi","soraia_vance"};
    FMatch M;
    M.Start(-1,119,Lineup,180,true,FString(),3);
    M.ConfigureQuickMatch();
    const auto& D=M.Data[0];
    if (!TestEqual(TEXT("Air Mail kit"),D.UltimatePrimary,FString(TEXT("SplitLaser")))) return false;
    const double Reach=D.UltimatePartnerRimM;
    if (!TestTrue(TEXT("Air Mail runner range is baked (12 m)"),FMath::IsNearlyEqual(Reach,12.,.001))) return false;

    M.Gain(0);
    M.Live=M.ControlAt=M.Takeaway=2;
    M.Grace=0;
    M.MadePossession=M.MadeBackcourt=false;
    const V2 Hoop=M.Rim(M.Team), Axis(FMath::Sign(Hoop.X),0);
    for (int J:M.Players())
    {
        M.A[J].Cancel();
        M.A[J].Velocity={};
    }
    // Nour in the frontcourt, well behind the arc; the defense back at the far end.
    const V2 Passer=Hoop*.25;
    M.A[0].P=M.Ball=Passer;
    M.A[0].Meter=M.ChargeCost(0,true);
    for (int J:M.Opponents(0)) M.A[J].P=-Hoop+V2(0,(J-4)*3.);
    const auto Mates=M.Teammates(0);
    const int Runner=Mates[0], Trailer=Mates.Last();
    M.A[Trailer].P=M.A[0].P-Axis*5.;

    const double Arc=M.ThreeLine();
    auto Check=[&](double RunnerM,bool Legal,double Lateral=0)
    {
        M.A[Runner].P=Hoop-Axis*RunnerM+V2(0,Lateral);
        const FString Label=FString::Printf(TEXT("runner %.1f m from the rim, %.1f m wide: "),RunnerM,Lateral);
        const FCardState Card(M,0);
        TestEqual(Label+TEXT("legal"),M.CanUltimate(0,{}),Legal);
        TestEqual(Label+TEXT("partner"),M.UltimatePartner(0,{}),Legal ? Runner : INDEX_NONE);
        TestEqual(Label+TEXT("reason agrees"),M.UltimateBlocker(0,{}).IsEmpty(),Legal);
        TestEqual(Label+TEXT("ready card agrees"),Card.CanFire,Legal);
    };
    Check(Arc-.5,true);
    Check(4.4,true);
    // Inside the 12 m circle but beyond the arc, or out in the corner three.
    Check(Arc+.5,false);
    Check(Reach-.5,false);
    if (M.CornerThreeM>0) Check(1.,false,M.CornerThreeM+.2);
    Check(Reach+.5,false);
    // The b0001 cases: a laser to a runner still at half court or in the backcourt.
    Check(13.5,false);
    Check(18.1,false);

    // Nour in the backcourt never throws it, even to a runner under the rim.
    M.A[Runner].P=Hoop-Axis*2.;
    M.A[0].P=M.Ball=Hoop-Axis*20.;
    TestTrue(TEXT("backcourt passer is in her own half"),M.A[0].P.X*Hoop.X<0);
    TestFalse(TEXT("backcourt passer: illegal"),M.CanUltimate(0,{}));
    TestEqual(TEXT("backcourt passer: reason"),M.UltimateBlocker(0,{}),FString(TEXT("backcourt")));
    TestFalse(TEXT("backcourt passer: ready card agrees"),FCardState(M,0).CanFire);
    {
        FMatch Try=M;
        TestFalse(TEXT("backcourt passer: commit refused"),Try.Commit(0,{}));
    }
    M.A[0].P=M.Ball=Passer;

    // Release rechecks the arc and circle: the tell lasts long enough for the bound runner to drift out.
    {
        M.A[Runner].P=Hoop-Axis*(Arc-.5);
        FMatch Stay=M;
        if (TestTrue(TEXT("commit inside the circle"),Stay.Commit(0,{})))
        {
            TestEqual(TEXT("bound runner"),Stay.RelayReceiver,Runner);
            FMatch Drift=Stay, Swap=Stay;
            Stay.ReleaseUltimate();
            TestTrue(TEXT("runner still inside catches the laser"),Stay.Ultimate && Stay.Owner==Runner);
            FMatch Far=Drift;
            Drift.A[Runner].P=Hoop-Axis*(Arc+.5);
            Drift.ReleaseUltimate();
            TestTrue(TEXT("runner drifted beyond the arc: no guaranteed slam"),!Drift.Ultimate && Drift.Phase==EPlay::Loose);
            Far.A[Runner].P=Hoop-Axis*(Reach+1.);
            Far.ReleaseUltimate();
            TestTrue(TEXT("runner drifted out of the circle: no guaranteed slam"),!Far.Ultimate && Far.Phase==EPlay::Loose);
            Swap.A[Runner].P=Hoop-Axis*(Reach+1.);
            Swap.A[Trailer].P=Hoop-Axis*(Arc-1.);
            Swap.ReleaseUltimate();
            TestTrue(TEXT("another runner inside takes it"),Swap.Ultimate && Swap.Owner==Trailer &&
                V2::Distance(Swap.FeedSpot,Hoop)<Arc);
        }
        M.A[Trailer].P=M.A[0].P-Axis*5.;
    }

    // Inside the arc but behind Nour's lead line stays illegal.
    M.A[0].P=M.Ball=Hoop-Axis*1.;
    M.A[Runner].P=Hoop-Axis*(1.+FMath::Abs(D.UltimateLeadM)+1.);
    TestTrue(TEXT("trailing runner is inside the arc"),M.InsideDunkArc(M.A[Runner].P));
    TestFalse(TEXT("trailing runner inside the circle"),M.CanUltimate(0,{}));
    return true;
}
#endif

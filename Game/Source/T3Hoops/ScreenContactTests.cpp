#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/DataTable.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenContactTest,"T3.Defense.ScreenContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenContactTest::RunTest(const FString&)
{
    FMatch M;
    for (int Size:{2,3})
    for (auto Expected:{EScreenResult::Over,EScreenResult::Under,EScreenResult::Caught,EScreenResult::LaidOut})
    {
        M.Start(-1,119,nullptr,0,false,FString(),Size);
        M.Gain(0);
        const int S=Size-1,D=Size*2-1;
        auto& P=M.A[D];
        auto& Q=M.A[S];
        for (int I:M.Players()) M.A[I].P={-4.,4.};
        Q.P={};
        Q.Route=ERoute::Set;
        Q.RouteTime=M.T.Partner.ScreenHoldS;
        Q.Stationary=1.f;
        M.A[0].Mark=D;
        P.P={0.,M.T.Gap+.01};
        P.Mark=0;
        P.Face={0,-1};
        P.Stance=M.T.PlantTime;
        P.Bowl.GoUnder=Expected==EScreenResult::Under;
        Q.Bowl.TurboHeld=P.Bowl.TurboHeld=true;
        Q.Fuel=P.Fuel=50;
        Q.Hot=P.Hot=false;
        M.Data[D].Steal=M.Data[D].Power=Expected==EScreenResult::LaidOut ? 35 : 60;
        M.Data[S].Power=Expected==EScreenResult::LaidOut ? 99 : Expected==EScreenResult::Caught ? 60 : 35;
        int Events=0;
        M.UI_LaidOut.AddLambda([&](int A,int B){ if (A==S && B==D) ++Events; });
        const float Edge=M.ScreenEdge(S,D);
        P.Bowl.ScreenCalled=true;
        TestTrue(TEXT("Call or under awareness only once"),FMath::IsNearlyEqual(M.ScreenEdge(S,D),
            Edge));
        P.Bowl.ScreenCalled=false;
        M.Sweep(D,{0,-.1},1.f/60,true);
        TestTrue(TEXT("No side effects on probe"),!Events && !P.Lock && P.Fuel==50 && Q.Fuel==50);
        M.Sweep(D,{0,-.1},1.f/60);
        TestTrue(TEXT("Sweep resolves requested branch"),P.Bowl.ScreenBy==S && P.Bowl.ScreenResult==Expected);
        M.ResolveScreen(S,D);
        TestTrue(TEXT("Pay once per encounter"),P.Fuel==40 && Q.Fuel==35 && Q.Bowl.HardScreen);
        TestEqual(TEXT("Banner only once when laid out"),Events,Expected==EScreenResult::LaidOut ? 1 : 0);
        if (Expected==EScreenResult::LaidOut)
            TestTrue(TEXT("Flat recovery"),P.Lock>=1.2f && P.Lock<=1.6f && P.Stun && !P.Stance);
        else if (Expected==EScreenResult::Caught)
            TestTrue(TEXT("Hung up"),P.Lock>=.5f && P.Lock<=.9f && P.Stun && !P.Stance);
        else
            TestTrue(TEXT("Shoulder exit keeps stance"),P.Free() && P.Stance &&
                (Expected==EScreenResult::Under ? P.P.X>0 : P.P.X<0));
        TestTrue(TEXT("Live possession"),M.Owner==0 && M.Phase==EPlay::Carry);
        P.P={0,3};
        M.UpdateScreen(D,2);
        TestEqual(TEXT("Separation re-arms contact"),P.Bowl.ScreenBy,-1);
        P.Fuel=Q.Fuel=0;
        const float Empty=M.ScreenEdge(S,D);
        P.Bowl.TurboHeld=Q.Bowl.TurboHeld=false;
        TestEqual(TEXT("No free boost"),Empty,M.ScreenEdge(S,D));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlindScreenTest,"T3.Defense.BlindScreen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBlindScreenTest::RunTest(const FString&)
{
    FMatch M;
    int Clips=0,Blind=0;
    for (int Size:{2,3})
    for (int Angle:{0,60,61,90,180})
    for (int Call=0;Call<=3;++Call)
    {
        M.Start(-1,119,nullptr,0,false,FString(),Size);
        M.Gain(0);
        const int S=Size-1,D=Size,Helper=D+1;
        M.A[0].Mark=D;
        M.A[S].Mark=Helper;
        M.A[S].P={};
        M.A[S].Route=ERoute::Set;
        M.A[D].P={1,0};
        M.A[D].Face=V2(-1,0).GetRotated(Angle);
        M.A[D].Bowl.ScreenCalled=Call!=0;
        M.A[D].Bowl.GoUnder=true;
        M.A[Helper].P={0,Call==2 ? 4.01 : 4.};
        M.A[Helper].Face=Call==3 ? V2(0,1) : V2(0,-1);
        M.Data[S].Power=40;
        M.Data[D].Power=M.Data[D].Steal=80;
        const bool Aware=Angle<=60;
        TestEqual(TEXT("Only personal sight grants awareness"),M.ScreenAware(S,D),Aware);
        TestTrue(TEXT("Awareness bonus exactly once"),FMath::IsNearlyEqual(M.ScreenEdge(S,D),
            M.Data[S].Ratings().ScreenEdge(M.Data[D].Ratings())-40.f-(Aware ? M.BowlRules.Awareness : 0.f),.001f));
        const auto Outcome=M.ResolveScreen(S,D);
        if (Aware) TestTrue(TEXT("Can anticipate under"),Outcome==EScreenResult::Under && M.A[D].Free());
        else
        {
            ++Blind;
            Clips+=Outcome==EScreenResult::Caught && M.A[D].Stun>=.6f*M.BowlRules.CaughtMinS;
            TestTrue(TEXT("Blind guard cannot pre-commit under"),M.A[D].Bowl.BlindScreen && !M.A[D].Free());
        }
    }
    UE_LOG(LogTemp,Display,TEXT("BLIND SCREEN clipped=%d total=%d"),Clips,Blind);
    TestEqual(TEXT("All blind contacts bump even with dominant guard"),Clips,Blind);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenBalanceTest,"T3.Defense.ScreenRoster",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenBalanceTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,true,FString(),3);
    M.Gain(0);
    TArray<FAthleteRow*> Rows;
    LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"))->GetAllRows(TEXT("Screen balance"),Rows);
    int Flat=0,Total=0;
    M.A[1].P={};
    M.A[3].P={0,1};
    for (const auto* S:Rows) for (const auto* D:Rows) if (S!=D)
    {
        M.Data[1]=*S;
        M.Data[3]=*D;
        for (int K=0;K<8;++K)
        {
            M.A[1].Fuel=M.A[3].Fuel=65;
            M.A[3].Bowl={};
            M.A[3].Stun=M.A[3].Lock=0;
            M.A[1].Bowl.TurboHeld=(K&1)!=0;
            M.A[3].Bowl.TurboHeld=(K&2)!=0;
            M.A[3].Face=(K&4) ? V2(0,-1) : V2(0,1);
            Flat+=M.ResolveScreen(1,3)==EScreenResult::LaidOut;
            ++Total;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("SCREEN ROSTER laidOut=%d contested=%d"),Flat,Total);
    // Uniform pairs include weak setters. Live offenses choose stronger
    // screeners more often, so track actual game frequency separately.
    TestTrue(TEXT("Uniform roster and commitments yield 5 to 9 percent"),
        Total>0 && Flat*100>=5*Total && Flat*100<=9*Total);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenImpactTest,"T3.Defense.ScreenImpactPairs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenImpactTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    const FTrioMotion Motion(M,M.T.Trio);
    TSet<FName> Seen;
    const auto Seed=M.Rand.GetCurrentSeed();
    for (int K=0;K<96;++K)
    {
        const bool Flat=K%2==0,Left=(K/2)%2==0;
        auto& P=M.A[2];
        auto& S=M.A[1];
        P.P={0,0};
        S.P={1,0};
        P.Face={1,0};
        S.Face=Left ? V2(0,-1) : V2(0,1);
        P.Lock=P.Stun=0;
        M.Data[2].Power=M.Data[2].Steal=Flat ? 30 : 45;
        M.Data[1].Power=Flat ? 99 : 55;
        ++M.Id;
        M.ResolveScreen(1,2);
        const auto A=Motion.ScreenImpact(2),B=Motion.ScreenImpact(1);
        const auto* Row=M.T.Trio.Find(A.Clip);
        const auto* Partner=M.T.Trio.Find(B.Clip);
        if (!TestTrue(TEXT("Both actors have baked takes"),Row && Partner)) return false;
        Seen.Add(A.Clip);
        TestTrue(TEXT("Matched pair"),Row->Pair==B.Clip && Partner->Pair==A.Clip && A.Mirror==B.Mirror);
        TestTrue(TEXT("Side matched once"),Left==(A.Mirror || A.Clip=="Trio_LaidOutAMirror"));
        // Round-tripping through normalized float time costs a fraction of a frame.
        TestTrue(TEXT("Same frame six contact"),
            FMath::IsNearlyEqual(A.NormalizedTime*Row->RecoverS()*FTrioTiming::Hz,6.f,.00001f) &&
            FMath::IsNearlyEqual(B.NormalizedTime*Partner->RecoverS()*FTrioTiming::Hz,6.f,.00001f) &&
            A.RootM.IsNearlyZero() && B.RootM.IsNearlyZero());
        const float Span=P.Bowl.ScreenSpan;
        if (Flat) TestTrue(TEXT("Bounded knockdown"),Span>=1.2f && Span<=1.6f);
        const float Release=(Row->ReleaseS-Row->ContactS)/(Row->RecoverS()-Row->ContactS);
        M.UpdateScreen(2,Span*Release);
        M.UpdateScreen(1,Span*Release);
        const auto Pose=Motion.ScreenImpact(2);
        TestTrue(TEXT("Release and root applied once"),FMath::IsNearlyEqual(Pose.NormalizedTime*Row->RecoverS(),Row->ReleaseS,.0001f) &&
            P.P.Equals(Pose.RootM,.0001) && Pose.PlantMask==Row->PlantMaskAt(Row->ReleaseS,Pose.Mirror));
        M.UpdateScreen(1,Span);
        M.UpdateScreen(2,Span);
        TestTrue(TEXT("Both released"),!P.Bowl.ImpactLeft && !S.Bowl.ImpactLeft);
    }
    TestEqual(TEXT("All defender takes including authored mirror"),Seen.Num(),6);
    TestEqual(TEXT("Impact choices leave gameplay randomness untouched"),M.Rand.GetCurrentSeed(),Seed);
    return true;
}
#endif

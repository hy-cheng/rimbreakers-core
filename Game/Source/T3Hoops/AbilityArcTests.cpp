#include "ArcProof.h"
#include "AbilityGrip.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// Ability shots use the game's shot arc (design/live/BASKETBALL_FIRST.md, 18 Dec). Each ability
// shot flies beside a regular jumper by the same athlete from its release spot. The peak may be
// higher, never lower. The ARC APEX lines are the acceptance table.
namespace
{
FMatch ArcCourt(const ArcProof::FCase& Case)
{
    FMatch M;
    // 3v3: the hero shoots from slot 0; slots 3-5 defend. None of the five others is a case hero.
    const FName Names[]={Case.Hero,"freya_lindqvist","saran_batbayar","mina_takahashi","amara_okafor","defne_aksoy"};
    M.Start(-1,119,Names,0,false,FString(),3);
    M.Human=1;
    M.Selected=M.First(1);
    ArcProof::Stage(M,0,Case);
    M.Live=2;
    return M;
}

// Fly the live shot to its end at 240 Hz. Heights count once the ball has left the hand.
float FlyApex(FMatch& M,FVector& Release)
{
    float Top=-1;
    for (int F=0;F<960 && (M.Phase==EPlay::Tell || M.Phase==EPlay::Shot);++F)
    {
        if (ArcProof::Released(M))
        {
            if (Top<0) Release=FVector(M.Ball,M.Z);
            Top=FMath::Max(Top,M.Z);
        }
        M.Travel(1.f/240);
    }
    return Top;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAbilityArcTest,"T3.Ultimate.AbilityArcs",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAbilityArcTest::RunTest(const FString&)
{
    for (const auto& Case:ArcProof::Cases())
    {
        const FString Name=Case.Name;
        auto M=ArcCourt(Case);
        const V2 Spot=ArcProof::ReleaseSpot(M,0,Case);
        if (!TestTrue(Name+TEXT(" launches"),ArcProof::Launch(M,0,Case,false))) continue;
        if (Name==TEXT("Glass Comet")) TestTrue(Name+TEXT(" banks"),M.Bank);
        if (Name==TEXT("Tremor Hook"))
            TestTrue(Name+TEXT(" keeps its release point and flies the jumper's time"),
                M.HookFlight && M.ShotSocketOffset.IsZero() && M.Duration==M.T.ShotTime);
        if (Name==TEXT("Lantern Drop")) TestTrue(Name+TEXT(" floats"),M.Floater && M.Duration==M.FloaterFlightS);
        FVector Release;
        const float Apex=FlyApex(M,Release);
        auto Shot=ArcCourt(Case);
        Shot.A[0].P=Spot;
        TestTrue(Name+TEXT(" comparison jumper"),ArcProof::Launch(Shot,0,Case,true));
        FVector JumperRelease;
        const float Jumper=FlyApex(Shot,JumperRelease);
        UE_LOG(LogTemp,Display,TEXT("ARC APEX ability=\"%s\" athlete=%s spot=%.2f release=%.3f apex=%.3f jumper=%.3f margin=%+.3f"),
            Case.Name,Case.Hero,V2::Distance(Spot,M.Rim(0)),Release.Z,Apex,Jumper,Apex-Jumper);
        TestTrue(Name+TEXT(" peak is at least the regular jumper's"),Jumper>4 && Apex>=Jumper);
        if (Name==TEXT("Lantern Drop"))
            TestTrue(Name+TEXT(" floats higher than the jumper"),Apex>=Jumper+FMatch::FloaterAboveJumperM-.01f);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAbilityGripTest,"T3.Ultimate.AbilityGrip",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAbilityGripTest::RunTest(const FString&)
{
    using namespace AbilityGrip;
    for (const auto& Case:ArcProof::Cases())
    {
        auto M=ArcCourt(Case);
        auto& P=M.A[0];
        const FString Name=Case.Name;
        const bool Ultimate=Name=="Orbital Three" || Name=="Double Helix";
        if (!Ultimate)
        {
            P.Comet=Name=="Glass Comet";
            P.FloatShot=Name=="Lantern Drop";
            P.Hook=Name=="Tremor Hook";
            if (P.Hook) P.Wind=.275f;
            else P.Hold=M.ShotTarget(0)*.5f;
            if (Name=="Second Sight") P.ReadTimer=1;
            TestTrue(Name+TEXT(" held before release"),Hand(M)!=EHand::None);
            if (Signature(P)) TestTrue(Name+TEXT(" gather at half time"),FMath::IsNearlyEqual(Gather(M,0,.55f),.275f));
        }
        if (!TestTrue(Name+TEXT(" launch"),ArcProof::Launch(M,0,Case,false))) continue;
        if (Ultimate)
        {
            TestTrue(Name+TEXT(" held into the tell"),Hand(M)!=EHand::None);
            for (int N=0;N<960 && !ArcProof::Released(M);++N)
            {
                if (!TestTrue(Name+TEXT(" held until release"),Hand(M)!=EHand::None)) break;
                M.Travel(1.f/240);
            }
        }
        else if (Name!="Second Sight")
            TestTrue(Name+TEXT(" retains its skill pose"),M.ReleasedSkill==M.Data[0].SignatureClip && !M.ReleasedSkill.IsNone());
        TestTrue(Name+TEXT(" shared flight"),ArcProof::Released(M) && Hand(M)==EHand::None);
    }
    const FVector Palm(43,12,175);
    for (const FVector Guide:{Palm,Palm+FVector(3,4,5),Palm-FVector(12,7,1)})
        TestTrue(TEXT("Palm contact"),FMath::Abs(FVector::Dist(Palm,Center(Palm,Guide))-CarryBounce::RadiusCm)<.001);
    return true;
}
#endif

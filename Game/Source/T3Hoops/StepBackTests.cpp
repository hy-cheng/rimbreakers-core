#include "Match.h"
#include "ShotOpenness.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "OffenseView.h"
#include "Scouting.h"
#include "Animation/AnimSequence.h"
#include "CircuitData.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStepBackRecoveryTest,"T3.Rules.StepBackRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStepBackRecoveryTest::RunTest(const FString&)
{
    const FName Lineup[]={"val_kovacs","nour_el_sayed","ji_yeon_park","freya_lindqvist"};
    FMatch M;
    M.Start(-1,119,Lineup,60);
    M.Gain(3);
    M.Live=18.65f;
    auto& H=M.A[3];
    H.P=M.Rim(1)+V2(5,0);
    M.A[0].P=M.A[1].P={0,4};
    constexpr float Dt=1.f/60;
    FCommands Shot;
    Shot.Move={1,0};
    Shot.Shoot=true;
    M.Act(3,Shot,Dt);
    if (!TestTrue(TEXT("Recovery into pinned gather"),H.Finish==EFinish::StepBack &&
        M.T.StepBacks.Contains(H.MoveClip))) return false;

    // Only intercept diagnostics from the intentionally damaged fixtures below.
    auto Previous=SetEnsureHandler([](const FEnsureHandlerArgs& Args) {
        return FCString::Strstr(Args.Message,TEXT("Lost step-back clip")) ||
               FCString::Strstr(Args.Message,TEXT("Missing step-back profile")) ||
               FCString::Strstr(Args.Message,TEXT("Invalid shot gate curve"));
    });
    ON_SCOPE_EXIT { SetEnsureHandler(MoveTemp(Previous)); };
    H.MoveClip=NAME_None;
    for (int K=0;K<20 && H.Hold;++K) M.Act(3,{},Dt);
    TestTrue(TEXT("Lost clip cancels once without turnover, free shot or renewed dribble"),
        M.Phase==EPlay::Carry && M.Owner==3 && H.Free() && !H.Committed && !H.StepButtonS && H.DeadDribble);

    M.Gain(3);
    H.StepBackCard=true;
    H.CardWindowS=1;
    H.CardDistanceM=1;
    // Circuit.FastForward reached the selector from Look on a copied AI view.
    FMatch View=M;
    View.T.StepBacks.Reset();
    TestTrue(TEXT("A missing profile drops the AI candidate before motion or release"),
        View.Choose(3,Shot)==EFinish::StepBack && HoopsAI::FPlanRead(View,3).Look(Shot).Release==0);
    FCommands Flick;
    Flick.Flick=Shot.Move;
    M.Act(3,Flick,Dt);
    if (!TestTrue(TEXT("Circuit hop started"),H.CardHopActive)) return false;
    M.T.StepBacks.Reset();
    M.Act(3,{},Dt);
    TestTrue(TEXT("Missing hop cannot become a crossover or grant a bonus"),
        H.Free() && !H.CardHopActive && !H.StepBonusS && !H.DeadDribble);
    M.Act(3,Shot,Dt);
    TestTrue(TEXT("Empty table preserves a standing shot"),H.Hold>0 && H.Finish==EFinish::Jumper);
    M.T.Shot.EvByTimeS.Reset();
    TestEqual(TEXT("Empty threshold cannot stall a match"),HoopsAI::Gate(M,1),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoveScaleTest,"T3.Rules.HandleMoveTimeScale",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMoveScaleTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    const auto* Raw=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_Rules.DT_Rules"))
        ->FindRow<FCourtRules>("QuickMatch",TEXT("Scale"));
    const float Scale=Raw->HandleMoveTimeScale;
    TestTrue(TEXT("Positive handle scale"),Scale>0);
    for (const auto& Pair : Raw->MoveTiming)
    {
        const auto& D=M.MoveTiming(Pair.Key);
        for (auto Field : {&FMoveTiming::DurationS,&FMoveTiming::BreakResolveS,&FMoveTiming::SetupBounceS,
            &FMoveTiming::GatherS,&FMoveTiming::FirstExposureSStart,&FMoveTiming::FirstExposureSEnd,
            &FMoveTiming::RepeatExposureSStart,&FMoveTiming::RepeatExposureSEnd,&FMoveTiming::FumbleS,
            &FMoveTiming::FumbleDurationS,&FMoveTiming::ChainCancelStartS,&FMoveTiming::ChainCancelEndS,
            &FMoveTiming::LayTime,&FMoveTiming::LaneOpenS,&FMoveTiming::ClipDurationS,&FMoveTiming::ReleaseS})
            TestTrue(*Pair.Key.ToString(),FMath::IsNearlyEqual(D.*Field,(Pair.Value.*Field)*Scale,.0001f));
        FHooper Forecast;
        Forecast.MoveClip=Pair.Key;
        const float End=D.LayTime ? D.LayTime : D.BreakResolveS;
        (D.LayTime ? Forecast.Lay : Forecast.CrossAge)=End*.5f;
        HoopsAI::Project(M,0,Forecast,End*.49f);
        TestTrue(TEXT("AI still in move"),D.LayTime ? Forecast.Lay<D.LayTime : Forecast.CrossAge>0);
        HoopsAI::Project(M,0,Forecast,End*.011f);
        TestTrue(TEXT("AI reaches scaled end"),D.LayTime ? Forecast.Lay==D.LayTime : !Forecast.CrossAge);
    }
    for (const auto& Pair : Raw->HandleBranches)
    {
        const auto& B=M.T.HandleBranches.FindChecked(Pair.Key);
        TestTrue(*Pair.Key.ToString(),FMath::IsNearlyEqual(B.DurationS,Pair.Value.DurationS*Scale) &&
            FMath::IsNearlyEqual(B.ResumeS,Pair.Value.ResumeS*Scale));
    }
    for (const auto& Pair : Raw->StepBacks)
    {
        const auto& D=M.T.StepBacks.FindChecked(Pair.Key);
        TestTrue(TEXT("Only the gather stretches"),FMath::IsNearlyEqual(D.HopStartS,Pair.Value.HopStartS*Scale,.0001f));
        for (auto Field : {&FStepBackProfile::HopStartS,&FStepBackProfile::LandS,&FStepBackProfile::ShotReleaseS,
                          &FStepBackProfile::ContactS,&FStepBackProfile::DurationS})
            TestTrue(*Pair.Key.ToString(),FMath::IsNearlyEqual(D.AuthoredAge(D.*Field),Pair.Value.*Field,.0001f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStepBackTest,"T3.Rules.StepBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStepBackTest::RunTest(const FString&)
{
    FMatch Base;
    Base.Start(-1,119);
    Base.Gain(0);
    Base.Live=2;
    auto& H=Base.A[0];
    H.P=Base.Rim(0)-V2(Base.T.Arc-.5,0);
    H.Face={1,0};
    Base.A[2].P=Base.A[3].P={0,4};
    FCommands C;
    C.Shoot=true;
    C.Move={-1,0};
    TestTrue(TEXT("Live"),Base.Choose(0,C)==EFinish::StepBack);
    H.DeadDribble=true;
    TestTrue(TEXT("Pickup"),Base.Choose(0,C)==EFinish::Fade);
    H.DeadDribble=false;
    C.Stance=true;
    TestTrue(TEXT("Post"),Base.Choose(0,C)==EFinish::Fade);
    C.Stance=false;
    constexpr float Dt=1.f/60;
    for (bool Left : {false,true})
    for (bool Fast : {false,true})
    {
        FMatch M=Base;
        auto& P=M.A[0];
        P.StrongLeft=Left;
        P.Velocity={Fast ? M.T.StaggeredSpeedMps+1. : 0.,0};
        const auto* Default=M.StepBackProfile(0,C.Move);
        const auto* Override=M.StepBackProfile(0,{-1,Left?.4:-.4});
        if (!TestNotNull(TEXT("Default take"),Default) || !TestNotNull(TEXT("Directional take"),Override)) return false;
        const auto& D=*Default;
        TestTrue(TEXT("Foot and base"),D.LeftPush!=Left && D.Staggered==Fast);
        TestEqual(TEXT("Stick overrides hand"),Override->LeftPush,Left);
        for (auto Rig : {TEXT("Guard"),TEXT("Forward")})
        {
            const FString Path=OffenseView::Sequence(M,FString(TEXT("/Game/Hoops/"))+Rig,D.Clip)+"."+D.Clip.ToString();
            auto* Anim=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Anim)) return false;
            TestTrue(*Path,FMath::IsNearlyEqual(Anim->GetPlayLength(),D.AuthoredAge(D.DurationS),.0001f));
        }
        const V2 Target=M.StepBackTarget(0,D);
        M.Act(0,C,Dt);
        TestEqual(TEXT("Pinned take"),P.MoveClip,D.Clip);
        const int Frames=FMath::CeilToInt(D.ShotReleaseS/Dt-.0001f);
        for (int K=1;K<Frames;++K)
        {
            FCommands Input;
            Input.Release=K==FMath::RoundToInt(M.T.Perfect/Dt);
            M.Act(0,Input,Dt);
        }
        TestTrue(TEXT("Button grade stays locked until launch"),
            FMath::IsNearlyEqual(P.StepButtonS,M.T.Perfect,Dt) && P.StepButtonS<D.ShotReleaseS);
        TestTrue(TEXT("Held to marker"),M.Phase==EPlay::Carry && P.P.Equals(Target,.002));
        if (Left)
        {
            auto& Defender=M.A[2];
            Defender.P=Target+V2(.85,0);
            Defender.Face={-1,0};
            TestFalse(TEXT("Forward step-back clears a grounded closeout"),M.ShotContested(0,Target,true));
            Defender.Palm=M.T.PalmTime;
            TestTrue(TEXT("High hand contests the same release"),M.ShotContested(0,Target,true));
        }
        // The release grades on the shared openness read at the marker.
        const auto Open=ShotOpenness::Read(M,0,Target,EFinish::StepBack);
        const auto G=M.Grade(0,Target,EFinish::Jumper,M.T.Perfect,P.PressD,false,Left,&Open);
        M.Act(0,{},Dt);
        TestTrue(TEXT("Release clears the meter"),!P.Hold && !P.StepButtonS);
        TestTrue(TEXT("Live release"),M.Phase==EPlay::Shot && M.Perfect && !M.Fading && M.Contested==Left);
        TestTrue(TEXT("Three without fade penalty"),M.Points==3 && M.DeepPenalty>0 &&
            FMath::IsNearlyEqual(M.ChancePct,G.Pct,.001f) && P.Lock>0);
    }
    const auto& Card=Circuit::Row("step_back");
    H.StepBackCard=true;
    H.CardDistanceM=FCString::Atof(*Card.Get("value"));
    H.CardGapM=FCString::Atof(*Card.Get("bonusGapM"));
    H.CardWindowS=FCString::Atof(*Card.Get("bonusWindowS"));
    FCommands Flick;
    Flick.Flick=C.Move;
    const V2 Start=H.P;
    Base.Act(0,Flick,Dt);
    for (int N=0;N<180 && H.CrossAge;++N) Base.Act(0,{},Dt);
    TestTrue(TEXT("Card hop"),FMath::IsNearlyEqual(V2::Distance(Start,H.P),double(H.CardDistanceM),.002) &&
        H.StepBonusS>0 && Base.Choose(0,C)==EFinish::Jumper);
    Base.T.HandRange=H.CardGapM+1;
    auto& Q=Base.A[2];
    Q.Palm=1; Q.Face={-1,0}; Q.P=H.P+V2(H.CardGapM+.1,0);
    TestFalse(TEXT("Card gap"),Base.ShotContested(0,H.P,true));
    Q.P=H.P+V2(H.CardGapM,0);
    TestTrue(TEXT("Defender closed"),Base.ShotContested(0,H.P,true));
    H.StepBonusS=0;
    Q.P+=V2(.1,0);
    TestTrue(TEXT("Bonus expired"),Base.ShotContested(0,H.P,true));
    return true;
}
#endif

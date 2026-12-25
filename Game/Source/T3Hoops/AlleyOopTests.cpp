#include "Match.h"
#include "DunkFlight.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "CourtControls.h"

namespace
{
FMatch AlleyFixture()
{
    FMatch M;
    M.Start(-1,119);
    M.Gain(0);
    for (auto& P:M.A)
    {
        P.Cancel();
        P.Fuel=M.T.MaxTurbo;
        P.Velocity={};
    }
    M.A[0].P=M.Rim(0)-V2(8,3);
    M.A[1].P=M.Rim(0)-V2(4.2,0);
    M.A[1].Velocity={};
    M.A[2].P=M.Rim(0)-V2(1,4);
    M.A[3].P=M.Rim(0)-V2(1,-4);
    return M;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyClockTest,"T3.AlleyOop.Apex",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyClockTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    for (bool Forward:{false,true})
    for (double Distance:{3.25,4.2,4.5,5.2})
    {
        auto M=AlleyFixture();
        M.A[1].ForwardRig=Forward;
        M.A[1].P=M.Rim(0)-V2(Distance,0);
        const int Seed=M.DunkRolls.GetCurrentSeed();
        const auto Plan=M.SolveAlleyOop(0);
        if (!TestTrue(TEXT("Has authored take"),Plan.Valid())) return false;
        TestEqual(TEXT("Preview consumes no draw"),Seed,M.DunkRolls.GetCurrentSeed());
        M.BeginPass(0,true);
        TestEqual(TEXT("Same live draw"),M.DunkIndex,Plan.Index);
        TestEqual(TEXT("Receiver pays"),M.A[1].Fuel,M.T.MaxTurbo-M.AlleyRules.TurboCost);
        const auto* K=M.DunkTrack();
        if (!K) return false;
        const auto& Local=K->Rig[Forward].CatchM[Plan.Grip];
        const FVector Grip(M.DunkStart+V2(Local.Y,-Local.X)+(M.Origin-M.DunkStart)*K->OriginWeight(K->Apex),DunkFlight::Peak(M.T.RimHeight,V2::Distance(Plan.BurstEnd,M.Rim(0))));
        float Age,Weight;
        const auto& Layer=Plan.Layer(Plan.Apex,M.AlleyRules.LayerRate,Age,Weight);
        TestTrue(TEXT("Full arm mask on F10"),Layer.Marker==10 && FMath::IsNearlyEqual(Age*Layer.FPS,10.f) && Weight==1);
        TestTrue(TEXT("Analytic rendezvous"),Plan.At(Plan.Apex,M.AlleyRules.GravityMps2).Equals(Grip,.001));
        auto Replay=M;
        for (int N=0;N<150 && M.Elapsed+Dt<Plan.Apex-.00001f;++N) M.Travel(Dt);
        TestFalse(TEXT("No early catch"),M.AlleyCaught);
        M.Travel(Dt);
        TestTrue(TEXT("Within one frame"),M.AlleyCaught && FMath::Abs(M.Elapsed-K->Apex)<Dt+.0001);
        TestTrue(TEXT("Actual ball meets grip"),FVector(M.Ball,M.Z).Equals(Grip,.001));
        TestEqual(TEXT("No score at apex"),M.Score[0],0);
        M.Travel(M.Duration-M.Elapsed);
        TestTrue(TEXT("RimContact two and slam"),M.Score[0]==2 && M.Action.Kind==EActionBanner::Slam);
        Replay.Alley.Chance=Replay.Alley.ScreenedChance=0;
        Replay.Travel(Plan.Apex);
        TestTrue(TEXT("Fumbled catch is live"),Replay.Phase==EPlay::Loose && Replay.A[1].Stun>0 && !Replay.Score[0]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyBoundsTest,"T3.AlleyOop.CatchRange",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyBoundsTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    TestTrue(TEXT("Inclusive horizontal catch limit"),M.InCatchRange(M.Rim(0)-V2(0,4.5)));
    TestFalse(TEXT("Outside the cylinder"),M.InCatchRange(M.Rim(0)-V2(0,4.501)));
    M.A[1].P=M.Rim(0)-V2(5.2,0);
    const auto Plan=M.SolveAlleyOop(0);
    if (!TestTrue(TEXT("Start outside, catch inside"),Plan.Valid() && M.InCatchRange(V2(Plan.Catch)))) return false;
    auto Denied=M;
    Denied.AlleyRules.MaxCatchM=0;
    TestFalse(TEXT("No projected catch"),Denied.SolveAlleyOop(0).Valid());
    TestEqual(TEXT("Forecast rejects impossible catch"),Denied.AlleyOopForecast(0,1),0.f);
    Denied.BeginPass(0,true);
    TestTrue(TEXT("Outside catch falls back to normal pass"),Denied.Phase==EPlay::Pass && !Denied.LobFlight);
    M.BeginPass(0,true);
    M.Alley.Catch=FVector(M.Rim(0)-V2(4.51,0),M.Alley.Catch.Z);
    M.Travel(M.Alley.Apex);
    TestTrue(TEXT("Actual outside catch fails"),M.Phase==EPlay::Loose && !M.Score[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyChanceTest,"T3.AlleyOop.Chance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyChanceTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    M.Data[1].Finish=86;
    M.Data[0].Handle=90;
    auto Check=[&](float Expected){return FMath::IsNearlyEqual(M.AlleyChance(0,M.AlleyLane(0,1),1),Expected,.0001f);};
    TestTrue(TEXT("Ji-Yeon to Ruby"),Check(.88f));
    M.A[2].P=M.Rim(0)-V2(2,0);
    TestTrue(TEXT("Standing path penalty"),Check(.53f));
    M.Live=12;
    M.AlleyAttempts[0]={2,3,10};
    M.AlleyAttempts[1]={11};
    TestTrue(TEXT("Only two recent pair attempts"),Check(.33f));
    M.Live=20;
    TestTrue(TEXT("Expires exactly at ten seconds"),Check(.53f));
    M.A[2].P=M.Rim(0)-V2(1,4);
    M.Data[0].Handle=38;
    M.Data[1].Finish=50;
    TestTrue(TEXT("Amara to Saran"),Check(.44f));
    M.Data[0].Handle=M.Data[1].Finish=100;
    TestTrue(TEXT("Never a guaranteed Spotlight catch"),Check(.95f));
    M.Data[0].Handle=M.Data[1].Finish=0;
    TestTrue(TEXT("Minimum"),Check(.15f));
    const float Preview=M.EstimateAlleyOop(0);
    M.BeginPass(0,true);
    TestEqual(TEXT("Live plan matches preview"),M.Alley.Chance,Preview);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyContestTest,"T3.AlleyOop.Contest",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyContestTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    M.BeginPass(0,true);
    if (!M.Alley.Valid()) return false;
    auto& Q=M.A[2];
    Q.Face=V2(-1,0);
    Q.P=V2(M.Alley.Catch)-Q.Face*M.T.HandOffset;
    TestFalse(TEXT("Standing is not a rejection"),M.AlleyBlock(2,M.Alley.Apex));
    M.BeginJump(2,{},M.T.Jump*.5f,false);
    TestEqual(TEXT("Heavy Legs cost"),Q.Fuel,M.T.MaxTurbo-M.Legs.TurboCost);
    for (float Sign:{-1.f,1.f})
    {
        TestTrue(TEXT("Inclusive 80 ms window"),M.AlleyBlock(2,M.Alley.Apex+Sign*.08f));
        TestFalse(TEXT("Outside at 81 ms"),M.AlleyBlock(2,M.Alley.Apex+Sign*.081f));
    }
    const FVector Grip=M.Alley.Catch;
    const FVector Hand(Q.P+Q.Face*M.T.HandOffset,M.T.Hand+M.AirHeight(Q));
    for (const FVector& Axis:{FVector::ForwardVector,FVector::UpVector})
    {
        M.Alley.Catch=Hand+Axis*.35;
        TestTrue(TEXT("35 cm hand contact"),M.AlleyBlock(2,M.Alley.Apex));
        M.Alley.Catch=Hand+Axis*.351;
        TestFalse(TEXT("Near the ball is not a rip"),M.AlleyBlock(2,M.Alley.Apex));
    }
    M.Alley.Catch=Grip;
    M.Travel(M.Alley.Apex);
    TestTrue(TEXT("Clean rejection"),M.Phase==EPlay::Loose && M.Action.Kind==EActionBanner::Rejected && M.Posters==0);
    const float Lift=M.Height(1);
    M.A[1].Stun=FMath::Lerp(M.A[1].Stun,M.AlleyRules.StumbleS,.5f);
    TestTrue(TEXT("Miss descends from catch height"),Lift>0 && M.Height(1)>0 && M.Height(1)<Lift);
    M.A[1].Stun=M.AlleyRules.StumbleS;
    TestEqual(TEXT("Stumble starts on floor"),M.Height(1),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyReadTest,"T3.AlleyOop.Reaction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyReadTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    M.BeginPass(0,true);
    if (!M.Alley.Valid()) return false;
    auto& Q=M.A[2];
    Q.Face=V2(-1,0);
    Q.P=V2(M.Alley.Catch)-Q.Face*M.T.HandOffset;
    const float Dt=1.f/M.T.Verification.SimulationHz;
    const float Delay=M.T.Decision.PerceptionS;
    M.Samples.Reset();
    M.NextRead=M.Live=0;
    for (int N=0; N*Dt<Delay-UE_KINDA_SMALL_NUMBER; ++N)
    {
        M.Elapsed=M.Live=N*Dt;
        M.ObserveCourt(Dt);
        TestTrue(TEXT("No jump plan before the delayed lob sample"),M.Plans[2].JumpAt<0 && !M.Steer(2,Dt).Jump);
    }
    M.Elapsed=M.Live=Delay;
    M.ObserveCourt(Dt);
    TestTrue(TEXT("The defender can schedule a read after perception"),M.Plans[2].JumpAt>=Delay);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyFallbackTest,"T3.AlleyOop.NormalPass",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyFallbackTest::RunTest(const FString&)
{
    for (int Reason=0;Reason<6;++Reason)
    {
        auto M=AlleyFixture();
        auto& Q=M.A[1];
        if (Reason==0) Q.Fuel=24.99f;
        if (Reason==1) Q.P=M.Rim(0)-V2(M.AlleyRules.MaxStartM+.01,0);
        if (Reason==2) M.AlleyRules.BurstMps=0;
        if (Reason==3) M.AlleyRules.MaxLobMps=1;
        if (Reason==4) Q.Down=1;
        const float Fuel=Q.Fuel;
        const int Seed=M.DunkRolls.GetCurrentSeed();
        M.BeginPass(0,true,Reason==5?M.A[0].P-Q.P:V2{});
        TestTrue(TEXT("Normal pass and no charge"),M.Phase==EPlay::Pass && !M.LobFlight && !M.Oop &&
            !M.Alley.Valid() && Q.Fuel==Fuel && M.DunkRolls.GetCurrentSeed()==Seed);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyPosterTest,"T3.AlleyOop.Poster",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyPosterTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    M.A[1].P=M.Rim(0)-V2(3.25,0);
    M.BeginPass(0,true);
    const auto* K=M.DunkTrack();
    if (!TestTrue(TEXT("Short take with post-catch impact"),K && K->Impact>K->Apex)) return false;
    M.Travel(M.Alley.Apex);
    if (!TestTrue(TEXT("Clean catch before the rim challenge"),M.AlleyCaught)) return false;
    // Reproduce a swept hit on the descent before the paired impact marker.
    for (float Advantage:{0.f,1.f})
    {
        auto Hit=M;
        auto& Guard=Hit.A[2];
        Guard.Air=Hit.T.Jump*.5f;
        Guard.NormalJump=true;
        Guard.Fuel=Hit.A[1].Fuel-Advantage;
        Guard.P=V2(Hit.Ball)-Guard.Face*Hit.T.HandOffset;
        Hit.Z=Hit.T.Hand+Hit.AirHeight(Guard);
        Hit.Elapsed=K->Impact-.05;
        Hit.Travel(1.f/60);
        TestTrue(TEXT("Confirmed ordinary contact compares turbo before awarding a block"),
            Advantage>0 ? Hit.PosterLocked && Hit.Posters==1 : Hit.Phase==EPlay::Loose && !Hit.Posters);
    }
    auto& D=M.A[2];
    D.P=V2(K->World(M.DunkStart,M.DunkDir,D.ForwardRig,K->Impact,true));
    D.NormalJump=true;
    D.Air=M.T.Jump*.5f;
    D.Fuel=20;
    M.Travel(K->Impact-M.Elapsed);
    TestTrue(TEXT("Paired contact after catch"),M.PosterLocked && D.Down>0 && M.Posters==1);
    M.Travel(M.Duration-M.Elapsed);
    TestTrue(TEXT("Poster takes precedence over slam"),M.Action.Kind==EActionBanner::Poster && M.Score[0]==2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlleyCalibrationTest,"T3.AlleyOop.Forecast",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAlleyCalibrationTest::RunTest(const FString&)
{
    constexpr int Trials=17;
    // Stratify only the random input, independent of ratings and outcomes.
    // The live catch resolver still consumes its normal FRandomStream draw.
    TArray<int> Seeds;
    Seeds.Init(INDEX_NONE,Trials);
    for (int Seed=0;Seed<10000 && Seeds.Contains(INDEX_NONE);++Seed)
    {
        const int Bin=int(FRandomStream(Seed).FRand()*Trials);
        if (Seeds[Bin]==INDEX_NONE) Seeds[Bin]=Seed;
    }
    if (!TestFalse(TEXT("One independent draw in each stratum"),Seeds.Contains(INDEX_NONE))) return false;
    const FMatch Base=AlleyFixture();
    const float Dt=1.f/Base.T.Verification.SimulationHz;
    TestEqual(TEXT("Wrong receiver"),Base.AlleyOopForecast(0,3),0.f);
    enum {Open, Late, Rip, Strong, Weak, Recovery};
    const TCHAR* Label[]={TEXT("open"),TEXT("late"),TEXT("rip"),TEXT("strong"),TEXT("weak"),TEXT("recovery")};
    for (int Handle:{38,90})
    for (int Setup:{Open,Late,Rip,Strong,Weak,Recovery})
    {
        auto Start=Base;
        Start.Data[0].Handle=Handle;
        Start.Data[1].Finish=Handle==90 ? 86 : 50;
        const bool Rim=Setup==Strong || Setup==Weak;
        if (Rim) Start.A[1].P=Start.Rim(0)-V2(3.25,0);
        const auto Lob=Start.SolveAlleyOop(0);
        if (!TestTrue(TEXT("Forced lob available"),Lob.Valid())) return false;
        FAlleyDefense Defense;
        Defense.Read[1]=EAlleyRead::Hold;
        auto& Guard=Start.A[2];
        Guard.Face=V2(-1,0);
        if (Rim)
        {
            Guard.P=Start.Rim(0)-Guard.Face*Start.T.HandOffset;
            Guard.Fuel=Setup==Strong ? Start.T.MaxTurbo : Start.Legs.TurboCost;
            Start.A[1].Fuel=70;
        }
        else if (Setup==Open) Defense.Read[0]=EAlleyRead::Hold;
        else
        {
            Guard.P=V2(Lob.Catch)-Guard.Face*Start.T.HandOffset;
            Defense.Read[0]=EAlleyRead::Apex;
            // One helper reacts inside the final windup, the other misses
            // the rip but can still reach the descending ball.
            if (Setup==Late) Defense.DelayS[0]=PowerDunks::Timing(Lob.Index)->Contact-
                Start.T.Decision.PerceptionS-Start.T.BlockStart*.5f;
            if (Setup==Recovery) Defense.DelayS[0]=Lob.Apex+Start.AlleyRules.BlockWindowS;
        }
        const int Draw=Start.DunkRolls.GetCurrentSeed();
        const int CatchDraw=Start.CatchRolls.GetCurrentSeed();
        // For a late rotation the defender arrives after the lane read. Use
        // the pre-approved plan for both projections and live resolution.
        const float Forecast=Setup==Open ? Start.AlleyOopForecast(0,1,Defense) :
            Start.ForecastAlleyFlight(0,1,Lob,Defense);
        TestTrue(TEXT("Preview leaves state intact"),Start.Owner==0 && Start.AlleyAttempts[0].IsEmpty() &&
            Start.CatchRolls.GetCurrentSeed()==CatchDraw && Start.DunkRolls.GetCurrentSeed()==Draw);
        int Made=0,Posters=0,Rejected=0;
        for (int Seed:Seeds)
        {
            auto M=Start;
            M.CatchRolls.Initialize(Seed);
            if (Setup==Open) M.BeginPass(0,true);
            else M.LaunchAlleyOop(0,1,Lob);
            if (!TestTrue(TEXT("Live lob, same variant"),M.Alley.Valid() && M.DunkIndex==Lob.Index)) return false;
            // Independent scripted input. Do not call the forecast or copy
            // its outcome, catch odds, jump trajectory or contact decisions.
            const float JumpAt=Setup==Late ? M.Duration-M.T.BlockStart*.5f :
                Setup==Recovery ? Lob.Apex+M.AlleyRules.BlockWindowS+M.T.Decision.PerceptionS :
                (Rim ? M.Duration : Lob.Apex)-M.T.Jump*.5f;
            bool Jumped=false;
            for (int Frame=0;Frame<200 && M.Phase==EPlay::Dunk;++Frame)
            {
                M.Live+=Dt;
                for (int J:{1,2})
                {
                    M.A[J].Rest=FMath::Max(0.f,M.A[J].Rest-Dt);
                    M.RecoverTurbo(M.A[J],Dt);
                }
                FCommands Input;
                Input.Jump=Setup!=Open && !Jumped && M.Elapsed+UE_KINDA_SMALL_NUMBER>=JumpAt;
                Jumped|=Input.Jump;
                if (Input.Jump || M.A[2].Air) M.Act(2,Input,Dt);
                M.Travel(Dt);
            }
            Made+=int(M.Score[0]>Start.Score[0]);
            Posters+=M.Posters-Start.Posters;
            Rejected+=int(M.Action.Kind==EActionBanner::Rejected);
        }
        const float Actual=float(Made)/Trials;
        const FString Cell=FString::Printf(TEXT("Handle %d Finish %d %s"),Handle,int(Start.Data[1].Finish),Label[Setup]);
        UE_LOG(LogTemp,Display,TEXT("OOP GRID %s predicted=%.3f made=%d/%d posters=%d rejected=%d"),
            *Cell,Forecast,Made,Trials,Posters,Rejected);
        TestTrue(Cell,FMath::Abs(Forecast-Actual)<=.10f);
        if (Setup==Rip) TestEqual(TEXT("Timed read denies every lob"),Rejected,Trials);
        if (Setup==Recovery) TestTrue(TEXT("Late jump blocks only after the catch"),!Made && Rejected>0 && Rejected<Trials);
        if (Setup==Strong) TestTrue(TEXT("Stronger rim defender blocks caught lobs"),!Made && Rejected>0);
        if (Setup==Weak) TestTrue(TEXT("Weaker rim defender gets posterized"),Made>0 && Posters==Made);
        if (Setup==Open || Setup==Late) TestTrue(TEXT("Unblocked catches score"),Made>0 && !Rejected);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanOopTest,"T3.AlleyOop.Human",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FHumanOopTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    enum ECase { Directed, Neutral, Reserved, Outside, Downed, Guarded, Path, Poster };
    for (int Size:{2,3})
    for (auto Mode:{Directed,Neutral,Reserved,Outside,Downed,Guarded,Path,Poster})
    {
        FMatch M;
        M.Start(0,119,nullptr,180,false,FString(),Size);
        M.Gain(0);
        M.Live=2;
        for (int I:M.Players())
        {
            M.A[I].Cancel();
            M.A[I].Velocity={};
            M.A[I].Fuel=M.T.MaxTurbo;
            M.A[I].P=M.Rim(1);
        }
        const int J=Size-1;
        M.A[0].P=M.Rim(0)-V2(Size==3 ? 4.8 : 8.,3);
        M.A[1].P=M.Rim(0)-V2(2.1,2.5);
        M.A[1].Route=ERoute::Roll;
        M.A[J].P=M.Rim(0)-V2(Mode==Outside ? 1 : 4.2,0);
        const int D=Size;
        if (Mode==Guarded || Mode==Poster || Mode==Path)
        {
            M.A[D].P=M.A[J].P+(Mode==Path ? V2(2.3,0) : V2(1.1,.65));
            M.A[D].Fuel=Mode==Poster ? M.Legs.TurboCost : M.T.MaxTurbo;
        }
        M.A[J].Route=Mode==Neutral ? ERoute::Roll : ERoute::Space;
        if (Size==3 && Mode==Neutral) M.A[1].Route=ERoute::Space;
        if (Mode==Downed) for (int K:M.Teammates(0)) M.A[K].Down=1;
        M.Data[0].Handle=90;
        M.Data[J].Finish=86;
        const auto Aim=(M.A[J].P-M.A[0].P).GetSafeNormal();
        M.A[0].Face=-Aim;
        auto Active=[&](const FKey& Key) { return Key==EKeys::Gamepad_FaceButton_Bottom ||
            Key==(Mode==Reserved ? EKeys::Gamepad_LeftTrigger : FCourtBindings::Get(Size).AlleyModifier().Pad); };
        auto Up=[](const FKey&) { return false; };
        auto C=FCourtBindings::Get(Size).Buttons(true,Active,Active,Up);
        FCameraBasis View;
        View.Yaw=90;
        if (Mode!=Neutral) C.Move=Aim.GetRotated(-View.Yaw-90);
        FCourtInput Device;
        Device.Decode(M,0,C,Dt,false,View);
        if (Mode==Reserved)
        {
            M.Act(0,C,Dt);
            TestTrue(TEXT("LT+A requests non-lob pass"),
                C.Pass && C.SigHeld && !C.Lob);
            continue;
        }
        FAlleyOopPlan Plan;
        M.AlleyOopForecast(0,J,{},&Plan,C.Move);
        auto Ordinary=M;
        // A alone cannot select either outlet when both are down in 3v3.
        // Compare to the same pass with that outlet selectable at release.
        Ordinary.A[J].Down=0;
        Ordinary.BeginPass(0,false,C.Move,J);
        const auto Read=M.OopDecision(0,J);
        const auto Expected=Mode==Poster ? EOopDecision::PosterOop :
            Mode==Directed || Mode==Neutral ? EOopDecision::Oop : EOopDecision::Pass;
        TestTrue(TEXT("Shared read matches forecast"),Read==Expected && Plan.Valid()==(Read!=EOopDecision::Pass));
        M.OrientForPass(0,C,Dt);
        for (int N=0;N<60 && M.A[0].Throw.Left>0;++N) M.OrientForPass(0,{},Dt);
        if (Mode==Directed || Mode==Neutral || Mode==Poster)
        {
            if (!TestTrue(TEXT("Forecast arc survives the turn"),Plan.Valid() && M.Owner==J &&
                M.Alley.Index==Plan.Index && M.Alley.Catch.Equals(Plan.Catch,.001))) return false;
            const V2 From=M.A[J].P;
            M.Travel(Plan.Reaction);
            TestTrue(TEXT("Receiver reacts in place"),M.A[J].P.Equals(From));
            M.Travel(M.DunkTrack()->Takeoff-M.Elapsed);
            TestTrue(TEXT("Burst closes the lane"),M.A[J].P.X>From.X);
            M.Travel(Plan.Apex-M.Elapsed);
            TestTrue(TEXT("Clean catch"),M.AlleyCaught);
            M.Travel(M.Duration-M.Elapsed);
            if (Mode==Poster)
                TestTrue(TEXT("Won guard gets the paired reaction"),M.Score[0]==2 && M.Posters==1 &&
                    M.PosterDefender==D && M.A[D].Down>0 && M.Action.Kind==EActionBanner::Poster);
            else TestTrue(TEXT("Two at contact"),M.Score[0]==2 && M.Action.Kind==EActionBanner::Slam);
        }
        else TestTrue(FString::Printf(TEXT("Normal A pass size=%d case=%d"),Size,int(Mode)),
            M.Phase==EPlay::Pass && Ordinary.Phase==EPlay::Pass && M.Goal.Equals(Ordinary.Goal) &&
            M.PassReceiver==J && !M.LobFlight && !M.Alley.Valid() && M.A[J].Fuel==M.T.MaxTurbo &&
            M.PassRate==Ordinary.PassRate && M.BounceFlight==Ordinary.BounceFlight &&
            M.A[0].Pose==Ordinary.A[0].Pose);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLongOopTest,"T3.AlleyOop.LongLob",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FLongOopTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    M.A[1].P=M.Rim(0)-V2(7,0);
    M.A[1].Velocity={};
    M.A[2].P=M.A[3].P=M.Rim(1);
    M.Data[1].Finish=M.Data[1].Power=M.AlleyRules.LongLobRating-1;
    M.A[1].P=M.Rim(0)-V2(M.AlleyRules.MaxStartM,0);
    const auto Run=M.SolveAlleyOop(0);
    TestTrue(TEXT("Non-elite runs into a shorter take"),Run.Valid() &&
        !M.DunkLimits.LongClips.Contains(PowerDunks::Timing(Run.Index)->Clip) && M.InCatchRange(V2(Run.Catch)));
    M.Data[1].Power=M.AlleyRules.LongLobRating;
    const auto Elite=M.SolveAlleyOop(0);
    TestTrue(TEXT("Open long roller qualifies at threshold"),Elite.Valid() &&
        M.DunkLimits.LongClips.Contains(PowerDunks::Timing(Elite.Index)->Clip));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOopMarginTest,"T3.AlleyOop.PosterMargin",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FOopMarginTest::RunTest(const FString&)
{
    auto M=AlleyFixture();
    M.Data[0].Handle=90;
    M.Data[1].Finish=86;
    const auto Open=M.SolveAlleyOop(0);
    M.A[2].P=M.A[1].P+V2(1.1,.65);
    M.A[2].Fuel=M.A[1].Fuel-M.AlleyRules.TurboCost-M.T.MaxTurbo*M.PosterMarginPct*.01f;
    const auto Close=M.SolveAlleyOop(0);
    M.A[2].Fuel=0;
    FAlleyDefense Hold;
    Hold.Read[0]=Hold.Read[1]=EAlleyRead::Hold;
    FAlleyOopPlan Wide;
    const float Forecast=M.AlleyOopForecast(0,1,Hold,&Wide);
    TestTrue(TEXT("Bigger win reduces partial contest"),Close.Valid() && Wide.Valid() &&
        Close.ScreenedChance<Close.Chance && Close.Chance<Wide.Chance && Wide.Chance<Open.Chance);
    TestEqual(TEXT("Help replaces rather than stacks"),Wide.ScreenedChance,Open.ScreenedChance);
    M.BeginPass(0,true);
    TestEqual(TEXT("Live penalty matches forecast"),M.Alley.Chance,Forecast);
    return true;
}

// Matched controller trials. Replay the original proof pair and the four
// observed pairings in the six-game 201246-777 Scout sample in both formats.
// Keep help out of the lane to isolate the branch from late defensive reads.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOopConversionTest,"T3.AlleyOop.Conversion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FOopConversionTest::RunTest(const FString&)
{
    struct FPair { FName Handler, Finisher; };
    const FPair Pairs[]={
        {"ji_yeon_park","sina_taufa"}, {"ishani_menon","luana_ferraz"},
        {"defne_aksoy","luana_ferraz"}, {"ishani_menon","val_kovacs"},
        {"saran_batbayar","luana_ferraz"}
    };
    constexpr int Trials=50;
    constexpr float Dt=1.f/60;
    auto Up=[](const FKey&) { return false; };
    for (int Size:{2,3})
    for (int PairIndex=0;PairIndex<UE_ARRAY_COUNT(Pairs);++PairIndex)
    {
        const auto& Pair=Pairs[PairIndex];
        FName Lineup[]={Pair.Handler,Pair.Finisher,"mina_takahashi","camille_laurent","freya_lindqvist","dani_reyes"};
        if (Size==3) Swap(Lineup[1],Lineup[2]);
        FMatch Base;
        Base.Start(0,119,Lineup,180,false,FString(),Size);
        Base.Gain(0);
        Base.Live=2;
        const int J=Size-1;
        for (int I:Base.Players())
        {
            Base.A[I].Cancel();
            Base.A[I].Fuel=Base.T.MaxTurbo;
            Base.A[I].Velocity={};
            Base.A[I].P=Base.Rim(1);
        }
        Base.A[0].P=Base.Rim(0)-V2(Size==3 ? 4.8 : 8.,3);
        Base.A[J].P=Base.Rim(0)-V2(4.2,0);
        const auto Aim=(Base.A[J].P-Base.A[0].P).GetSafeNormal();
        Base.A[0].Face=-Aim;
        for (auto Branch:{EOopDecision::Oop,EOopDecision::PosterOop,EOopDecision::Pass})
        {
            int Made=0,Miss=0,Rip=0,Block=0,Timing=0,Pass=0;
            // Independent series for each duo and format, matched across decisions.
            FRandomStream Seeds(119+Size+PairIndex*101);
            for (int N=0;N<Trials;++N)
            {
                auto M=Base;
                M.CatchRolls.Initialize(Seeds.RandHelper(MAX_int32));
                M.DunkRolls.Initialize(Seeds.RandHelper(MAX_int32));
                if (Branch!=EOopDecision::Oop)
                {
                    M.A[Size].P=M.A[J].P+V2(1.1,.65);
                    if (Branch==EOopDecision::PosterOop) M.A[Size].Fuel=M.Legs.TurboCost;
                }
                auto Held=[&](const FKey& K) { return K==FCourtBindings::Get(Size).AlleyModifier().Pad || K==EKeys::Gamepad_FaceButton_Bottom; };
                auto C=FCourtBindings::Get(Size).Buttons(true,Held,Held,Up);
                FCourtInput Pad;
                C.Move=Aim;
                Pad.Decode(M,0,C,Dt,false,{});
                if (!TestTrue(TEXT("Expected alley decision"),C.Pass && C.OopHeld && C.Lob &&
                    M.OopDecision(0,J)==Branch)) return false;
                M.OrientForPass(0,C,Dt);
                for (int F=0;F<60 && M.A[0].Throw.Left>0;++F) M.OrientForPass(0,{},Dt);
                if (Branch==EOopDecision::Pass)
                {
                    if (!TestTrue(TEXT("Normal delivery"),M.Phase==EPlay::Pass && M.PassReceiver==J &&
                        !M.LobFlight && !M.Alley.Valid())) return false;
                    ++Pass;
                    continue;
                }
                if (!TestTrue(TEXT("Timed lob launched"),M.Alley.Valid() && M.Owner==J)) return false;
                const float Apex=M.Alley.Apex;
                bool Caught=false;
                for (int F=0;F<240 && M.Phase==EPlay::Dunk;++F)
                {
                    M.Live+=Dt;
                    M.Travel(Dt);
                    Caught|=M.AlleyCaught;
                }
                if (M.Score[0]==2)
                {
                    ++Made;
                    TestEqual(TEXT("Scored with expected reaction"),M.Posters,int(Branch==EOopDecision::PosterOop));
                }
                else if (M.Action.Kind==EActionBanner::Rejected)
                {
                    if (Caught && M.Live-Base.Live>Apex+M.AlleyRules.BlockWindowS+UE_KINDA_SMALL_NUMBER) ++Block;
                    else ++Rip;
                }
                else if (!Caught && M.Phase==EPlay::Loose && M.InCatchRange(M.Ball) &&
                    FMath::Abs(M.Live-Base.Live-Apex)<=Dt+UE_KINDA_SMALL_NUMBER) ++Miss;
                else ++Timing;
            }
            UE_LOG(LogTemp,Display,TEXT("OOP SAMPLE size=%d handler=%s receiver=%s branch=%s trials=%d made=%d miss=%d rip=%d block=%d timing=%d pass=%d"),
                Size,*Pair.Handler.ToString(),*Pair.Finisher.ToString(),Branch==EOopDecision::Oop ? TEXT("open") :
                Branch==EOopDecision::PosterOop ? TEXT("poster") : TEXT("pass"),Trials,Made,Miss,Rip,Block,Timing,Pass);
            TestEqual(TEXT("All launches resolve at their markers"),Timing,0);
        }
    }
    return true;
}
#endif

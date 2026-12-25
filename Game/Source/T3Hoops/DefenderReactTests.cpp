#include "Match.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Scouting.h"
#include "OffenseView.h"
#include "Animation/AnimSequence.h"
#include "CourtMarker.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDownhillEuroTest,"T3.Rules.DownhillEuro",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDownhillEuroTest::RunTest(const FString&)
{
    for (int Side : {0,1})
    {
        FMatch M;
        M.Start(-1,119);
        const int I=Side*M.TeamSize;
        M.Gain(I);
        auto& H=M.A[I];
        const V2 In(Side ? -1 : 1,0);
        const V2 Rim=M.Rim(Side);
        H.P=Rim-In*2.7;
        H.Velocity=In*4.;
        auto& Mark=M.A[(1-Side)*M.TeamSize];
        Mark.P=H.P+In;
        Mark.Face=-In;
        TestTrue(TEXT("Downhill gather with a defender ahead selects Euro"),
            M.DownhillEuro(I) && OffenseView::LayClip(M,I)=="OB_Euro_Step");
        for (V2 Speed : {V2(0,0),In*2.,In*(-4.),V2(0,5),In*3.+V2(0,4)})
        {
            H.Velocity=Speed;
            TestFalse(TEXT("Standing, slow, retreating and crossing drives cannot select Euro"),
                M.DownhillEuro(I) || OffenseView::LayClip(M,I)=="OB_Euro_Step");
        }
        H.Velocity=In*4.;
        H.P=Rim-In*1.5;
        TestFalse(TEXT("Too little space for two plants"),M.DownhillEuro(I));
        H.P=Rim-In-V2(0,2.6);
        H.Velocity=In*2.+V2(0,4);
        TestFalse(TEXT("Baseline attack lacks downhill runway"),M.DownhillEuro(I));
        H.P=Rim-In*2.7;
        H.RunIn=In*4.;
        H.Velocity={};
        H.Finish=EFinish::Lay;
        M.StartLay(I,"OB_Euro_Step",true);
        TestTrue(TEXT("Queued Euro after stopping keeps a regular layup"),
            H.Lay>0 && H.MoveClip=="OB_Finger_Roll");
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLateBitePlantTest,"T3.Rules.LateBitePlant",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLateBitePlantTest::RunTest(const FString&)
{
    // A late dribble read must still sell the wrong foot. It cannot use
    // one frame for the entire step or extend the defender's lock.
    FMatch M;
    M.Start(-1,119,nullptr,300,true,FString(),3);
    constexpr float Dt=1.f/60;
    for (int Side : {0,1})
        for (int Sign : {-1,1})
            for (int Kind : {0,1,2})
            {
                M.Gain(M.First(Side));
                const int J=M.First(1-Side);
                auto& Guard=M.A[J];
                Guard.P={};
                Guard.Face=Side ? V2(1,0) : V2(-1,0);
                M.SetBite(J,V2(0,Sign),Kind==1,Kind==2);
                if (!TestFalse(TEXT("Reaction selected"),Guard.Bite.Clip.IsNone())) return false;
                Guard.Bite.PlantAt=.001f;
                const auto& Track=M.T.DefenderReads.Profiles.FindChecked(Guard.Bite.Clip);
                const V2 Face=Guard.Face, Across(-Face.Y,Face.X);
                const FVector Plant=Track.Sample(Track.WrongPlantS);
                FHooper Prediction=Guard;
                M.ProjectBite(Prediction,Dt,nullptr);
                TestTrue(TEXT("A late read does not warp to the plant"),
                    Prediction.Bite.Age<=2*Dt+UE_SMALL_NUMBER && Prediction.P.Size()<.12);
                M.ProjectBite(Prediction,.5f*Track.WrongPlantS-Dt,nullptr);
                TestTrue(TEXT("Full overcommit is preserved"),
                    Prediction.P.Equals(Face*Plant.Y+Across*Plant.X,.0001));
                M.ProjectBite(Prediction,Track.RecoverStart-.5f*Track.WrongPlantS,nullptr);
                TestTrue(TEXT("Defender recovers on schedule"),Prediction.Lock<.0001f);
            }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBiteTests,"T3.Rules.DefenderBite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBiteTests::RunTest(const FString&)
{
    FMatch Base;
    Base.Start(-1,119);
    Base.Gain(0);
    Base.Basics=true;
    Base.Live=5;
    auto& H=Base.A[0];
    H.P={0,0}; H.Mark=2; H.Face={1,0};
    Base.A[2].P={1,0}; Base.A[2].Face={-1,0};
    Base.A[3].P={0,4};
    auto& R=Base.T.DefenderReads;
    if (!TestTrue(TEXT("Both Ultimate reach takes"),R.Profiles.Contains("DefReach_Miss_L") &&
        R.Profiles.Contains("DefReach_Miss_R"))) return false;
    if (!TestEqual(TEXT("All takes"),R.Profiles.Num(),R.Beaten.Num()+R.TotallyBit.Num()+R.Euro.Num()+2)) return false;
    for (auto& Band : Base.T.HandleBands) Band.StartPct=Band.EndPct=0;
    for (const auto& Pair : R.Profiles)
    {
        const auto& D=Pair.Value;
        for (auto Rig : {TEXT("Guard"),TEXT("Forward")})
        {
            const FString Path=OffenseView::Sequence(Base,FString(TEXT("/Game/Hoops/"))+Rig,Pair.Key)+"."+Pair.Key.ToString();
            auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Seq)) return false;
            float Start=-1,End=-1;
            for (auto& N : Seq->Notifies)
                if (auto* Cue=Cast<UCourtMarker>(N.Notify))
                {
                    if (Cue->Cue=="recover_start") Start=N.GetTime();
                    if (Cue->Cue=="recover_end") End=N.GetTime();
                }
            TestTrue(*Path,FMath::IsNearlyEqual(Start,D.RecoverStart,.0001f) &&
                FMath::IsNearlyEqual(End,D.RecoverEnd,.0001f));
        }
        // Reach takes use UltimateReaches, never the ordinary dribble bite selector.
        if (Pair.Key=="DefReach_Miss_L" || Pair.Key=="DefReach_Miss_R") continue;
        FMatch M=Base;
        auto& Q=M.A[2];
        const V2 Start=Q.P;
        M.SetBite(2,Pair.Key.ToString().EndsWith(TEXT("_L")) ? V2(0,1) : V2(0,-1),
            R.TotallyBit.Contains(Pair.Key),R.Euro.Contains(Pair.Key));
        TestEqual(TEXT("Defender local side"),Q.Bite.Clip,Pair.Key);
        TestEqual(TEXT("Data lock"),Q.Lock,D.RecoverStart);
        FHooper Predicted=Q;
        const V2 Target=Q.P+V2(3,0);
        FCommands Attempt;
        Attempt.Move={1,0}; Attempt.Jump=true;
        HoopsAI::Project(M,2,Predicted,D.RecoverStart,&Target);
        M.Act(2,Attempt,D.RecoverStart);
        const FVector Plant=D.Sample(D.RecoverStart);
        TestTrue(TEXT("Only authored motion while locked"),Q.P.Equals(Start-V2(Plant.Y,Plant.X),.0001) &&
            !Q.Air && !Q.Lock && !Q.Broken && Q.Bite.Clip==Pair.Key);
        TestTrue(TEXT("Prediction reaches same recovery point"),Q.P.Equals(Predicted.P,.0001) && !Predicted.Lock);
        FMatch Chase=M;
        Attempt.Jump=false;
        Chase.Act(2,Attempt,(D.RecoverEnd-D.RecoverStart)/2);
        TestTrue(TEXT("Progressive control"),Chase.A[2].Velocity.X>0 && Chase.A[2].Velocity.X<M.Speed(2));
        M.Act(2,{},D.RecoverEnd-D.RecoverStart);
        const FVector End=D.Root.Last();
        TestTrue(TEXT("No second displacement"),Q.P.Equals(Start-V2(End.Y,End.X),.0001) && Q.Bite.Clip.IsNone());
    }
    TestTrue(TEXT("Reference handle scale"),FMath::IsNearlyEqual(Base.T.HandleMoveTimeScale,1.08f));
    for (FName Clip : {FName("OB_Quick_R"),FName("OB_Hesitation_L"),FName("OB_Euro_Step"),FName("OB_Spin_L")})
    for (bool Hard : {false,true})
    {
        auto M=Base;
        auto& P=M.A[0];
        auto& Q=M.A[2];
        P.MoveClip=Clip;
        const auto& D=M.MoveTiming(Clip);
        P.TargetMark=2;
        P.Read.Fake={0,1};
        P.Read.Committed=Hard;
        // A dribble read is the defender's own stick (DribbleRead.h): toward the fake, with turbo
        // for the hard commit.
        Q.ReadMove=P.Read.Fake;
        Q.ReadTurbo=Hard;
        M.Odds=100;
        M.T.DefenderReads.AnkleBreakerPct=0;
        const float Dt=1.f/60;
        float Age=0;
        while (Age<D.FumbleS && Q.Bite.Clip.IsNone())
        {
            (D.ReleaseS ? P.Lay : P.CrossAge)=Age+UE_SMALL_NUMBER;
            M.TrackRead(0,Age,Age+Dt);
            if (Q.Bite.Clip.IsNone()) Age+=Dt;
        }
        const auto* Reaction=R.Profiles.Find(Q.Bite.Clip);
        if (!TestNotNull(*Clip.ToString(),Reaction)) return false;
        TestTrue(TEXT("Lean starts after sell"),Age>=D.SellS);
        TestTrue(TEXT("Recovery clock starts at lean"),FMath::IsNearlyEqual(Q.Lock,Reaction->RecoverStart));
        const float Start=Age;
        while (Q.Bite.Age+UE_KINDA_SMALL_NUMBER<Reaction->WrongPlantS && Age<D.FumbleS+Dt)
        {
            M.ProjectBite(Q,Dt,nullptr);
            Age+=Dt;
        }
        TestTrue(*FString::Printf(TEXT("%s plant at %.3f vs cut %.3f"),*Clip.ToString(),Age,D.FumbleS),
            Q.Bite.Age+UE_KINDA_SMALL_NUMBER>=Reaction->WrongPlantS && FMath::Abs(Age-D.FumbleS)<=1.f/30);
        TestTrue(TEXT("Retiming preserves lock"),FMath::IsNearlyEqual(Q.Lock,Reaction->RecoverStart-(Age-Start),.0001f));
    }
    for (int Case=0;Case<9;++Case)
    {
        FMatch M=Base;
        auto& P=M.A[0];
        auto& Q=M.A[2];
        int Count=0;
        M.UI_AnkleBreaker.AddLambda([&](int32 Handler,int32 Defender)
        {
            TestTrue(TEXT("Correct participants"),Handler==0 && Defender==2);
            ++Count;
        });
        M.Data[2].Steal=50;
        M.Data[0].Handle=50+int(R.HandleMargin)-(Case==6);
        M.T.DefenderReads.AnkleBreakerPct=Case==5 || Case==6 ? 100 : 0;
        if (Case==7)
        {
            P.PressD=2.7f;
            P.P=M.Rim(0)-V2(P.PressD,0);
            P.Velocity={4,0};
            Q.P=P.P+V2(1,0);
            M.StartLay(0,"OB_Euro_Step",false);
            if (!TestTrue(TEXT("Running Euro targets the defender"),P.MoveClip=="OB_Euro_Step" && P.TargetMark==2)) return false;
        }
        else M.StartCross(0,{0,1},Case==8);
        const auto& D=M.MoveTiming(P.MoveClip);
        if (Case==1 || Case==8) Q.Reach=.1f;
        if (Case==2) Q.Air=.1f;
        if (Case==3) Q.Step=.1f;
        // Crossovers resolve on the defender's stick: toward the fake bites; with turbo, terribly.
        if (Case==0 || Case==4 || Case==5 || Case==6) Q.ReadMove=P.Read.Fake;
        Q.ReadTurbo=Case==4 || Case==5;
        const bool Severe=(Case>=1 && Case<=5) || Case==8;
        const auto& Group=Severe ? R.TotallyBit : Case==7 ? R.Euro : R.Beaten;
        const float Start=D.BiteStart(R.Profiles.FindChecked(Group[0]).WrongPlantS);
        M.TrackRead(0,0,Start);
        M.TrackRead(0,Start,Start+1.f/60);
        Q.Reach=Q.Air=Q.Step=0;
        Q.Velocity={};
        Q.ReadMove={};
        Q.ReadTurbo=false;
        TestTrue(TEXT("Successful read only once"),P.Read.Won && !M.ResolveRead(0));
        TestEqual(TEXT("Severe event only"),Count,Severe ? 1 : 0);
        TestTrue(TEXT("Correct tier"),(Severe ? R.TotallyBit : Case==7 ? R.Euro : R.Beaten).Contains(Q.Bite.Clip));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDefenderResponseTests,"T3.Rules.DefenderResponses",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDefenderResponseTests::RunTest(const FString&)
{
    for (int Size:{2,3})
    {
        FMatch M;
        M.Start(-1,119,nullptr,0,false,FString(),Size);
        M.Gain(0);
        M.Live=5;
        M.Transition=4;
        auto& R=M.T.DefenderReads.Visual;
        if (!TestEqual(TEXT("Three visual profiles"),R.Num(),3)) return false;
        if (Size==2)
        for (const auto& Entry:R)
        for (const auto* Rig:{TEXT("Guard"),TEXT("Forward")})
        {
            const auto& Profile=Entry.Value;
            const FString Path=FString::Printf(TEXT("/Game/Hoops/%s/TimingV2/%s.%s"),Rig,
                *Profile.Clip.ToString(),*Profile.Clip.ToString());
            const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Seq)) return false;
            for (const auto& Marker:Profile.Cues)
            {
                bool Found=false;
                for (const auto& N:Seq->Notifies)
                    if (auto* Cue=Cast<UCourtMarker>(N.Notify); Cue && Cue->Cue==Marker.Key)
                        Found=FMath::IsNearlyEqual(N.GetTime(),Marker.Value,.0001f);
                TestTrue(Path+TEXT(" ")+Marker.Key.ToString(),Found);
            }
        }
        auto& Q=M.A[Size];
        Q.P={5,0};
        Q.Face={1,0};
        M.A[0].P={6,0};
        const auto Feet=Q.P;
        const float Fuel=Q.Fuel;
        for (int Side:{-1,1})
        {
            M.Ball={6,double(Side)};
            Q.Whiff=Q.Lock=M.T.Miss;
            M.UpdateDefenderResponses();
            TestEqual(TEXT("Miss side"),Q.Response.Clip,FName(Side<0?"A21_SwipeMiss_L":"A21_SwipeMiss_R"));
            const FName Clip=Q.Response.Clip;
            M.Ball.Y*=-1;
            Q.Whiff=M.T.Miss*(1-9.f/21.f);
            M.UpdateDefenderResponses();
            TestTrue(TEXT("No flip at wrong plant"),Q.Response.Clip==Clip &&
                FMath::IsNearlyEqual(Q.Response.Age,9.f/30.f,.0001f) && Q.Lock==M.T.Miss);
            Q.Whiff=Q.Lock=0;
            M.UpdateDefenderResponses();
            TestTrue(TEXT("No miss without whiff"),Q.Response.Clip.IsNone());
        }
        M.Phase=EPlay::Shot;
        M.Scoop=M.Contested=true;
        M.Economy.Challenger=Size;
        M.Elapsed=0;
        M.UpdateDefenderResponses();
        TestTrue(TEXT("Trailing lay contest at F10"),Q.Response.Clip=="A21_ChaseContest" &&
            FMath::IsNearlyEqual(Q.Response.Age,10.f/30));
        M.Elapsed=.3f;
        M.UpdateDefenderResponses();
        TestTrue(TEXT("Retracted"),Q.Response.Clip.IsNone());
        M.Elapsed=0;
        M.Scoop=false;
        M.UpdateDefenderResponses();
        TestTrue(TEXT("No jumpers"),Q.Response.Clip.IsNone());
        M.Phase=EPlay::Dunk;
        M.Origin=M.A[0].P;
        M.Duration=.4f;
        M.Elapsed=.4f-4.f/30;
        Q.Air=.2f;
        M.Transition=-1;
        M.UpdateDefenderResponses();
        TestTrue(TEXT("No half-court chase"),Q.Response.Clip.IsNone());
        M.Transition=4;
        Q.P.X=7;
        M.UpdateDefenderResponses();
        TestTrue(TEXT("No frontal chase"),Q.Response.Clip.IsNone());
        Q.P=Feet;
        M.UpdateDefenderResponses();
        TestTrue(TEXT("Dunk extension at F6"),Q.Response.Clip=="A21_ChaseContest" &&
            FMath::IsNearlyEqual(Q.Response.Age,6.f/30,.0001f));
        TestTrue(TEXT("Pose only"),Q.Air==.2f && Q.P==Feet && Q.Fuel==Fuel && M.Owner==0);
    }
    return true;
}
#endif

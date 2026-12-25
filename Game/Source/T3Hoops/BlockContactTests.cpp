#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "CourtMarker.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "RimStride.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockContactTest,"T3.Block.Contact",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBlockContactTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FMatch Game;
    Game.Start(-1,119,nullptr,180,false,FString(),3);
    Game.Gain(0);
    Game.Live=2; // Signature inputs require the opening whistle.
    auto& Shooter=Game.A[0];
    Shooter.P=Game.Rim(0)-V2(4,0);
    Shooter.Face=V2(1,0);
    Shooter.Hold=Game.ShotTarget(0);
    Shooter.PressD=4;
    Shooter.Finish=EFinish::Jumper;
    const V2 Launch=Shooter.P+V2(Game.ReleaseOffset(0,Shooter.Finish));
    const int J=Game.First(1);
    auto& Defender=Game.A[J];
    Defender.Face=V2(-1,0);
    Defender.NormalJump=true;
    Defender.Air=Game.T.Jump*.5f;
    Defender.P=Launch+V2(3,0);
    auto Miss=Game;
    Miss.Shoot();
    Miss.Travel(Dt);
    TestTrue(TEXT("Unreachable remains in flight"),Miss.Phase==EPlay::Shot && !Miss.Swat.Active(Miss));
    // Even an active jumper inside the old coarse sphere must miss a
    // ball above the fully extended palm.
    Defender.P=Launch-Defender.Face*Game.T.HandOffset;
    const FVector Beyond(Defender.P+Defender.Face*Game.T.HandOffset,Game.T.Hand+Game.AirHeight(Defender)+.42);
    float ErrorM;
    FBlockContact HighHit;
    TestTrue(TEXT("Inside coarse sphere"),Game.HandGap(J,Defender,Beyond,Beyond,false,ErrorM)<=0);
    TestFalse(TEXT("Above physical reach"),HighHit.Sweep(Game,J,Beyond,Beyond));
    Defender.P=Launch+V2(.56,.16);
    auto BeforeGather=Game;
    BeforeGather.A[0].Hold=Dt;
    BeforeGather.Shoot();
    TestEqual(TEXT("Jump before shooting motion is excluded"),BeforeGather.PendingBlock.Player,INDEX_NONE);
    auto Early=Game;
    Early.A[J].Air=Early.T.BlockStart-Dt;
    Early.Shoot();
    Early.Travel(Dt);
    TestTrue(TEXT("No award in anticipation"),Early.Phase==EPlay::Shot && !Early.Swat.Active(Early));

    // A low scoop gives a reacting jumper enough time to get a hand up.
    // Use the same command path as human and CPU input.
    auto Scoop=Game;
    Scoop.A[J].Air=0;
    Scoop.A[J].NormalJump=false;
    Scoop.A[J].P=Shooter.P+V2(1.6,.12);
    Scoop.A[0].Lay=.2f;
    Scoop.Ball=Shooter.P;
    Scoop.Z=Scoop.T.Hand;
    Scoop.Shoot();
    TestEqual(TEXT("Default reaction grace"),Scoop.BlockReactionS,.30f);
    TestEqual(TEXT("No block yet"),Scoop.PendingBlock.Player,INDEX_NONE);
    auto Quick=Scoop;
    Quick.Travel(.05f);
    Quick.BeginJump(J,{},Dt,false);
    TestEqual(TEXT("In-window jump changes the call"),Quick.PendingBlock.Player,J);
    for (int N=0;N<15 && Quick.Phase==EPlay::Shot;++N)
    {
        Quick.Act(J,{},Dt);
        Quick.Travel(Dt);
    }
    TestTrue(TEXT("Reaction reaches the palm"),Quick.Swat.Active(Quick));
    auto Closed=Scoop;
    Closed.BlockReactionS=.04f;
    Closed.CallShotBlock(.2f);
    Closed.Travel(.05f);
    Closed.BeginJump(J,{},Dt,false);
    TestEqual(TEXT("Same jump after configured close is locked out"),Closed.PendingBlock.Player,INDEX_NONE);
    auto Passed=Scoop;
    Passed.A[J].P=Shooter.P+V2(.5,0);
    Passed.CallShotBlock(.2f);
    TestTrue(TEXT("Near palm closes before global limit"),Passed.BlockClose[J]>0 && Passed.BlockClose[J]<.05f);
    Passed.Travel(.05f);
    Passed.BeginJump(J,{},Dt,false);
    TestEqual(TEXT("Already past the palm"),Passed.PendingBlock.Player,INDEX_NONE);
    auto Late=Game;
    Late.A[J].Air=0;
    Late.A[J].P=Launch+V2(2,0);
    Late.Shoot();
    TestEqual(TEXT("Distant palm capped by clock"),Late.BlockClose[J],.30f);
    Late.Travel(.301f);
    Late.BeginJump(J,{},Dt,false);
    TestEqual(TEXT("After 300 ms is final"),Late.PendingBlock.Player,INDEX_NONE);

    // Evaluate the real post-process AnimBP at the marked frame, then read
    // the final palm from the skinned mesh, independently of the IK goal.
    if (!TestNotNull(TEXT("Animation world"),GWorld.GetReference())) return false;
    int Samples=0, ChaseSamples=0;
    double Worst=0, ChaseWorst=0;
    TArray<FString> Sections;
    GConfig->GetSectionNames(GGameIni,Sections);
    Sections.RemoveAll([](const FString& Key){ return !Key.StartsWith(TEXT("Athlete.")); });
    TestEqual(TEXT("All shipping athletes"),Sections.Num(),17);
    Sections.Add(TEXT("Guard"));
    Sections.Add(TEXT("Forward"));
    for (const FString& Section : Sections)
    {
        FString Base=Section,Asset;
        float Scale=1;
        if (Section.StartsWith(TEXT("Athlete.")))
        {
            GConfig->GetString(*Section,TEXT("Base"),Base,GGameIni);
            GConfig->GetString(*Section,TEXT("Mesh"),Asset,GGameIni);
            GConfig->GetFloat(*Section,TEXT("Scale"),Scale,GGameIni);
        }
        const bool Forward=Base==TEXT("Forward");
        const FString Folder=Forward ? TEXT("/Game/Hoops/Forward") : TEXT("/Game/Hoops/Guard");
        if (Asset.IsEmpty()) Asset=Folder/(Forward?TEXT("SK_Base_Forward.SK_Base_Forward"):TEXT("SK_Base_Guard.SK_Base_Guard"));
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*Asset);
        if (!TestNotNull(TEXT("Block bind"),Mesh)) return false;
        auto* Body=NewObject<USkeletalMeshComponent>();
        Body->SetSkeletalMesh(Mesh);
        Body->SetWorldScale3D(FVector(Scale));
        Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Body->RegisterComponentWithWorld(GWorld);
        for (bool High : {false,true})
        for (int Side : {-1,1})
        {
            auto M=Game;
            auto& P=M.A[J];
            P.ForwardRig=Forward;
            P.P=Launch+V2(.68,Side*.24);
            P.Air=M.T.Jump*.5f-.075f;
            if (High)
            {
                P.NormalJump=false;
                P.Air=0;
                P.P=Launch+V2(2.2,Side*.86);
                M.Shoot();
                M.Travel(.31f);
                TestTrue(TEXT("Still rising after 310 ms"),M.Rising());
                auto Normal=M;
                Normal.BeginJump(J,{},Dt,false);
                TestEqual(TEXT("Identical ordinary input too late"),Normal.PendingBlock.Player,INDEX_NONE);
                auto Down=M;
                Down.Travel(.3f);
                Down.A[J].Roof=true;
                Down.A[J].Air=Dt;
                TestFalse(TEXT("No late override on descent"),Down.ReadBlockJump(J));
                TestEqual(TEXT("Roofline loaded"),M.Data[J].Id,FName("amara_okafor"));
                P.Fuel=100;
                P.Meter=100;
                // Roofline's late hand is a retired RB skill (19 Dec); its clips stay, so replay the dormant path.
                M.RBSkills=true;
                M.Economy.Power[M.TeamOf(J)]=M.ChargeCost(J,false);
                if (!TestTrue(TEXT("Late signature accepted"),M.Signature(J,{},Dt,false))) continue;
            }
            else M.Shoot();
            if (!TestEqual(High?TEXT("Ability picks the late hand"):TEXT("Jump during rise called at release"),
                M.PendingBlock.Player,J)) continue;
            const V2 JumpFrom=P.P;
            const float Contact=M.PendingBlock.ContactS;
            for (int N=0;N<20 && M.Phase==EPlay::Shot;++N)
            {
                const float At=M.Elapsed+Dt;
                M.Act(J,{},Dt);
                M.Travel(Dt);
                if (At<Contact) TestTrue(TEXT("Ball in flight before impact"),M.Phase==EPlay::Shot);
                else TestTrue(TEXT("First contact step"),M.Phase==EPlay::Loose);
            }
            if (!TestTrue(TEXT("Reachable resolves on this step"),M.Swat.Active(M) && M.Elapsed==0 && M.Last==J))
                continue;
            if (High)
            {
                TestTrue(TEXT("High leap"),M.Z>4.6 && M.AirHeight(P)>M.T.JumpLift);
                TestTrue(TEXT("Closes without teleport"),V2::Distance(JumpFrom,P.P)>.2 &&
                    V2::Distance(JumpFrom,P.P)<=M.Data[J].SignatureBlock.ClosingMps*(Contact-.31+Dt)+.001);
            }
            TestTrue(TEXT("Contact is loose origin"),FVector(M.Origin,M.LooseZ).Equals(M.Swat.Point,.0001));
            TestTrue(TEXT("No flash or shake"),M.Shake==Game.Shake && M.Flash==Game.Flash);
            for (const TCHAR* Take : {TEXT("Def_Crowd_Spike"),TEXT("Def_Glass_Pin"),TEXT("Def_Two_Hand_Wall"),TEXT("A21_ChaseContest")})
            {
                const bool Chase=FCString::Strcmp(Take,TEXT("A21_ChaseContest"))==0;
                if (Chase && High) continue; // Ultimate takes own the high rejection.
                const FString Path=((Chase ? Folder/TEXT("TimingV2") : Folder)/Take)+TEXT(".")+Take;
                auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
                if (!TestNotNull(TEXT("Block take"),Seq)) continue;
                float Marker=-1;
                for (const auto& Notify:Seq->Notifies)
                    if (auto* Cue=Cast<UCourtMarker>(Notify.Notify); Cue && Cue->Cue=="contact")
                        Marker=Notify.GetTime();
                if (!TestTrue(TEXT("Contact marker"),Marker>0)) continue;
                if (Chase) TestTrue(TEXT("Chase contact at frame 10"),FMath::IsNearlyEqual(Marker,10.f/30,.0001f));
                Body->SetAnimation(Seq);
                Body->SetPlayRate(0);
                Body->SetPosition(Marker,false);
                Body->SetWorldLocationAndRotation(FVector(P.P,M.AirHeight(P)+.015)*100,FRotator(0,90,0));
                URimStride::Drive(Body,M,J,Dt,Folder,{});
                Body->TickAnimation(0,false);
                Body->RefreshBoneTransforms();
                const FVector Palm=Body->GetSocketLocation(M.Swat.Left?"ball_socket_l":"ball_socket_r");
                const double Gap=FVector::Dist(Palm,FVector(M.Ball,M.Z)*100);
                TestTrue(FString::Printf(TEXT("%s %s side=%d palm %.4f cm <=8"),*Folder,Take,Side,Gap),Gap<=8.);
                // HeightResults consumes exactly twelve standard samples per athlete.
                if (Chase)
                {
                    UE_LOG(LogTemp,Display,TEXT("CHASE SAMPLE hero=%s rig=%s side=%d palmCm=%.5f"),*Section,*Folder,Side,Gap);
                    ChaseWorst=FMath::Max(Gap,ChaseWorst);
                    ++ChaseSamples;
                    continue;
                }
                UE_LOG(LogTemp,Display,TEXT("BLOCK SAMPLE hero=%s rig=%s clip=%s side=%d inputS=%.5f contactS=%.5f heightM=%.4f palmCm=%.5f boosted=%d"),
                    *Section,*Folder,Take,Side,M.Swat.StartS,Contact,M.Z,Gap,int(M.Swat.Boosted));
                Worst=FMath::Max(Gap,Worst);
                ++Samples;
            }
            M.Travel(Dt);
            const FVector Exit=FVector(M.Ball,M.Z)-M.Swat.Point;
            UE_LOG(LogTemp,Display,TEXT("BLOCK EXIT side=%d boosted=%d alignment=%.5f"),Side,int(High),Exit.GetSafeNormal()|M.Swat.Swing);
            TestTrue(TEXT("Deflection follows striking hand"),(Exit.GetSafeNormal()|M.Swat.Swing)>.99);
        }
        Body->UnregisterComponent();
    }
    UE_LOG(LogTemp,Display,TEXT("Block resolved poses=%d worstPalmCm=%.5f"),Samples,Worst);
    TestEqual(TEXT("All three clips, both sides on roster and binds at two elevations"),Samples,228);
    UE_LOG(LogTemp,Display,TEXT("Chase resolved poses=%d worstPalmCm=%.5f"),ChaseSamples,ChaseWorst);
    TestEqual(TEXT("Chase contact, both sides on roster and binds"),ChaseSamples,38);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockAbilityPairs,"T3.Block.AbilityPairs",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBlockAbilityPairs::RunTest(const FString&)
{
    // RB skill pairs (Roofline, Nadege's chase skill) retired 19 Dec with team POWER.
    enum class EInput { Jump, Ultimate };
    struct FCase { const TCHAR* Hero; EInput Input; double Range; bool Trail=false, Lay=false; };
    const FCase Cases[]={
        {TEXT("amara_okafor"),EInput::Ultimate,3},
        {TEXT("freya_lindqvist"),EInput::Ultimate,3.95},
        {TEXT("defne_aksoy"),EInput::Ultimate,5},
        {TEXT("nadege_pierre_louis"),EInput::Jump,1.5,true,true},
        {TEXT("nadege_pierre_louis"),EInput::Ultimate,1.5,true,true}
    };
    constexpr float Dt=1.f/60;
    constexpr int J=3;
    for (const auto& C:Cases)
    {
        FMatch M;
        const FName Names[]={"val_kovacs","camille_laurent","dani_reyes",FName(C.Hero),"sina_taufa","ishani_menon"};
        M.Start(-1,119,Names,180,false,FString(),3);
        M.Gain(0);
        M.Live=2;
        auto& H=M.A[0];
        auto& P=M.A[J];
        const auto& D=M.Data[J];
        const bool Paid=C.Input==EInput::Ultimate;
        const FString Name=Paid ? D.UltimateName : FString(TEXT("Rear Claw"));
        H.P=M.Rim(0)-V2(C.Range,0);
        H.Face=V2(1,0);
        H.PressD=C.Range;
        H.Finish=C.Lay ? EFinish::Lay : EFinish::Jumper;
        H.Hold=C.Lay ? 0 : M.ShotTarget(0);
        H.Lay=C.Lay ? .2f : 0;
        M.Ball=H.P;
        M.Z=M.T.Hand;
        P.P=C.Trail ? H.P-V2(.35,0) : M.Rim(0)-V2(1.5,.25);
        P.Face=C.Trail ? H.Face : -H.Face;
        P.Meter=M.ChargeCost(J,true);
        P.Fuel=100;
        P.Plant=M.T.PlantTime;
        M.Shoot();
        // A chase from behind is already past the ordinary reach plane.
        // Layups crest sooner than jumpers, so press during their ascent.
        M.Travel(C.Lay ? .18f : .31f);
        TestTrue(Name+TEXT(" past normal close, still rising"),M.Elapsed>=M.BlockClose[J] && M.Rising());
        auto Plain=M;
        Plain.BeginJump(J,{},Dt,true);
        TestEqual(Name+TEXT(" same unassisted jump locked"),Plain.PendingBlock.Player,INDEX_NONE);
        if (Paid)
        {
            if (!TestTrue(Name+TEXT(" legal paid press"),M.Commit(J,{}))) continue;
            if (M.LegendaryLeft>0) M.Step(M.LegendaryDurationS,{});
        }
        else M.BeginJump(J,{},Dt,false);
        if (!TestTrue(Name+TEXT(" extends reach"),M.PendingBlock.Player==J && M.PendingBlock.Boosted)) continue;
        const float Press=M.PendingBlock.StartS;
        for (int N=0;N<20 && M.Phase==EPlay::Shot;++N)
        {
            M.Act(J,{},Dt);
            M.Travel(Dt);
        }
        TestTrue(Name+TEXT(" resolves exactly once at the hand"),M.Swat.Active(M) && M.Swat.Player==J &&
            (Paid ? M.Owner==J && M.Phase==EPlay::Carry : M.Last==J && M.Phase==EPlay::Loose));
        UE_LOG(LogTemp,Display,TEXT("BLOCK PAIR ability=%s gather=%.5f release=%.5f BlockClose=%.5f pressS=%.5f contactS=%.5f z=%.4f plain=%d boosted=%d"),
            *Name,M.BlockGatherAt,M.BlockReleaseAt,M.BlockReleaseAt+M.BlockClose[J],Press,M.Swat.ContactS,M.Swat.Point.Z,
            Plain.PendingBlock.Player==J,M.Swat.Active(M));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockPopTest,"T3.Block.RimPop",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBlockPopTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/120;
    for (int Side:{0,1})
    for (bool Forward:{false,true})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,false,FString(),3);
        const int H=M.First(Side), J=M.First(1-Side);
        M.Gain(H);
        M.Live=2;
        for (int I:M.Players()) M.A[I].P={double(I),5};
        auto& Q=M.A[J];
        Q.ForwardRig=Forward;
        Q.Face=-M.Rim(Side).GetSafeNormal();
        Q.P=M.Rim(Side)+Q.Face*1.5;
        Q.NormalJump=true;
        M.A[H].P=M.Ball=Q.P+Q.Face;
        FBlockContact Hit;
        bool Reached=false;
        for (int Step=1;Step<=30;++Step)
        {
            Q.Air=Step*Dt;
            if (!M.BlockActive(Q)) continue;
            const FVector Palm=Hit.Palm(M,Q);
            if (Palm.Z<M.T.RimHeight) continue;
            const FTransform World(FRotator(0,Side?-90:90,0),FVector(Q.P,M.AirHeight(Q)+.015)*100);
            const auto Pose=FBlockPose::Sample(M,J,World);
            TestTrue(TEXT("Full extension at rim height"),Pose.Weight>.99f &&
                World.TransformPosition(Pose.Target).Z>=M.T.RimHeight*100-.01);
            M.Phase=EPlay::Dunk;
            Reached=Hit.Sweep(M,J,Palm,Palm);
            if (Reached) break;
        }
        if (!TestTrue(TEXT("Rim-high palm reaches a real contact"),Reached)) continue;
        Hit.Resolve(M);
        TestTrue(TEXT("No automatic catch"),M.Phase==EPlay::Loose && M.Last==J &&
            M.Reserved<0 && M.BlockedAttempt && M.Swat.Pop && M.Owner==H);
        const float Start=M.Z;
        float Peak=Start;
        for (int Step=0;Step<16;++Step)
        {
            M.Travel(Dt);
            Peak=FMath::Max(Peak,M.Z);
        }
        TestTrue(TEXT("Ball rises clear of the hand"),Peak>Start+.3f && M.Phase==EPlay::Loose);
        Q.P={0,-5};
        M.A[H].P={1,-5};
        const int Board=Side ? J+1 : H+1;
        M.A[Board].P=M.Goal;
        for (int Step=0;Step<120 && M.Phase==EPlay::Loose;++Step) M.Travel(Dt);
        TestTrue(TEXT("Either team can recover the deflection"),M.Phase==EPlay::Carry && M.Owner==Board);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOrdinaryBlockTiming,"T3.Block.OrdinaryTiming",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FOrdinaryBlockTiming::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    const FName Names[]={"val_kovacs","camille_laurent","dani_reyes","amara_okafor","sina_taufa","ishani_menon"};
    FMatch Base;
    Base.Start(-1,73,Names,180,false,FString(),3);
    Base.Gain(0);
    Base.Live=2;
    auto& H=Base.A[0];
    H.Face=V2(1,0);
    H.PressD=4;
    H.P=Base.Rim(0)-H.Face*H.PressD;
    H.Finish=EFinish::Jumper;
    H.Hold=Base.ShotTarget(0);
    Base.A[3].Face=-H.Face;
    // Identical rise timings and distances for both grades and both defenders.
    // The human and CPU use this same call without an extra random draw.
    auto Count=[&](int Guard,bool Clean)
    {
        int Hits=0;
        for (double Gap:{.95,1.15,1.35})
        for (int Frames=3;Frames<=14;++Frames)
        {
            auto M=Base;
            M.Data[3].Block=Guard;
            M.A[3].P=H.P+H.Face*Gap;
            M.A[3].NormalJump=true;
            M.A[3].Air=Frames*Dt;
            if (!Clean) M.A[0].Hold=M.ShotLimit(0);
            M.Shoot();
            Hits+=M.PendingBlock.Player==3;
        }
        return Hits;
    };
    const int Strong=Count(90,true), Weak=Count(40,true), OffTarget=Count(90,false);
    TestTrue(TEXT("A good rise can block a perfect jumper without guaranteeing it"),Strong>0 && Strong<36);
    TestTrue(TEXT("Guard and release quality affect the same timed jump"),Weak<Strong && Strong<OffTarget);
    UE_LOG(LogTemp,Display,TEXT("BLOCK TIMING n=36 strong=%d weak=%d imperfect=%d"),Strong,Weak,OffTarget);

    // The jump begins on the ascent. A low scoop can crest before the
    // contact marker, even while it is still short of the defender's palm.
    auto Low=Base;
    Low.A[0].P=Base.Rim(0)-H.Face*1.65;
    Low.A[0].Lay=.3f;
    Low.A[0].Finish=EFinish::Lay;
    Low.Ball=Low.A[0].P;
    Low.Z=Low.T.Hand;
    Low.A[3].P=Low.Ball+H.Face*1.35;
    Low.Shoot();
    auto Expired=Low;
    Expired.Travel(.301f);
    Expired.BeginJump(3,{},Dt,false);
    TestEqual(TEXT("A late ordinary jump cannot take the scoop"),Expired.PendingBlock.Player,INDEX_NONE);
    Low.Travel(.21f);
    Low.BeginJump(3,{},Dt,false);
    TestTrue(TEXT("Reachable rising scoop earns a later contact"),Low.PendingBlock.Player==3 &&
        Low.PendingBlock.ContactS>Low.Duration*.52f && !Low.PendingBlock.Boosted);
    for (int Frame=0;Frame<16 && Low.Phase==EPlay::Shot;++Frame)
    {
        Low.Act(3,{},Dt);
        Low.Travel(Dt);
    }
    TestTrue(TEXT("The actual jump resolves at the palm"),Low.Swat.Active(Low) && Low.Swat.Player==3 &&
        Low.Swat.Point.Equals(Low.Swat.Palm(Low,Low.A[3]),.001));
    return true;
}
#endif

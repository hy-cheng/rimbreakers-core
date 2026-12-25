#include "TrioMotion.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Match.h"
#include "OffenseView.h"
#include "Animation/AnimSequence.h"
#include "CourtMarker.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"

namespace TrioMotionTests
{
using FProfiles=FTrioMotion::FProfiles;
constexpr float Dt=1.f/60;

FString Source()
{
    return FPaths::ProjectDir()/TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/Trio/profiles.json");
}

bool Fixture(FAutomationTestBase& Test,FCourtRules& Rules,FProfiles& Rows)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_Rules.DT_Rules"));
    const auto* Row=Table ? Table->FindRow<FCourtRules>("QuickMatch",TEXT("TrioMotion")) : nullptr;
    if (!Test.TestNotNull(TEXT("Cooked QuickMatch"),Row)) return false;
    Rules=*Row;
    Rows=Rules.Trio;
    return Test.TestTrue(TEXT("Baked Trio profiles"),Rows.Num()>=15);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioIngestTest,"T3.Trio.Motion.Profiles",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioIngestTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    FMatch M;
    FProfiles Rows;
    if (!Fixture(*this,M.T,Rows)) return !HasAnyErrors();
    TestTrue(TEXT("Discovered all actions"),Rows.Num()>=15);
    if (FPaths::FileExists(Source()))
    {
        FCourtRules SourceRules;
        if (!TestTrue(TEXT("Load both binds from source"),FTrioMotion::ReadProfiles(SourceRules,SourceRules.Trio)))
            return false;
        TestEqual(TEXT("Bake includes all profiles"),Rows.Num(),SourceRules.Trio.Num());
        for (const auto& Pair:SourceRules.Trio)
        {
            const auto* Baked=Rows.Find(Pair.Key);
            const auto* Root=M.T.MoveTiming.Find(Pair.Key);
            if (!TestTrue(*Pair.Key.ToString(),Baked && Root &&
                FTrioTiming::StaticStruct()->CompareScriptStruct(Baked,&Pair.Value,0) &&
                Root->Root==SourceRules.MoveTiming.FindChecked(Pair.Key).Root)) return false;
        }
    }
    for (const auto& Pair:Rows)
    {
        const auto& Row=Pair.Value;
        const auto& Track=M.MoveTiming(Pair.Key);
        if (!TestTrue(TEXT("One root sample per key"),Row.Plants.Num()>1 && Track.Root.Num()==Row.Plants.Num()))
            return false;
        TestEqual(TEXT("End on recovery"),Track.DurationS,Row.RecoverS());
        for (int Tick=0;Tick<=2*(Row.Plants.Num()-1);++Tick)
        {
            const uint8 Feet=Row.Plants[Tick/2]&Row.Plants[(Tick+1)/2];
            for (float Start:{0.f,175.f})
            for (bool Mirror:{false,true})
            {
                FTrioMotion::FPose Pose;
                const float Live=Start+Tick*Dt;
                Pose.PlantMask=Row.PlantMaskAt(Live-Start,Mirror);
                TestTrue(TEXT("Stride side zero locks the right ankle through each inclusive span"),
                    Pose.StridePlanted(0)==bool(Feet&(Mirror ? 1 : 2)) &&
                    Pose.StridePlanted(1)==bool(Feet&(Mirror ? 2 : 1)));
            }
        }
        for (const TCHAR* Rig:{TEXT("Guard"),TEXT("Forward")})
        {
            const FString Folder=FString(TEXT("/Game/Hoops"))/Rig;
            const FString Path=OffenseView::Sequence(M,Folder,Pair.Key)+TEXT(".")+Pair.Key.ToString();
            const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Seq)) return false;
            TestTrue(*Path,Seq->bForceRootLock && FMath::IsNearlyEqual(Seq->GetPlayLength(),Track.DurationS,.001f));
            TMap<FName,float> Markers={{"contact",Row.ContactS},{"hold",Row.HoldS},
                                      {"release",Row.ReleaseS},{"recover",Row.RecoverS()}};
            for (const auto& Event:Seq->Notifies)
                if (const auto* Cue=Cast<UCourtMarker>(Event.Notify))
                {
                    float Expected;
                    TestTrue(*Path,Markers.RemoveAndCopyValue(Cue->Cue,Expected) &&
                        FMath::IsNearlyEqual(Expected,Event.GetTime(),.001f));
                }
            TestTrue(TEXT("All Court markers present"),Markers.IsEmpty());
        }
        V2 Previous{};
        for (int K=1;K<Track.Root.Num();++K)
        {
            const V2 Speed=(Track.Root[K]-Track.Root[K-1])*FTrioTiming::Hz;
            if (Pair.Key=="Trio_RotateSlide") TestTrue(TEXT("Slide cap"),Speed.Size()<=3.0001);
            if (K>1) TestTrue(TEXT("Authored acceleration"),(Speed-Previous).Size()*FTrioTiming::Hz<=30.002);
            Previous=Speed;
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioInvalidTest,"T3.Trio.Motion.InvalidProfiles",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioInvalidTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    if (!FPaths::FileExists(Source()))
    {
        AddInfo(TEXT("Importer corruption cases require the source lane."));
        return true;
    }
    FString Json;
    if (!FFileHelper::LoadFileToString(Json,*Source())) return false;
    FCourtRules Rules;
    FProfiles Rows;
    auto Both=[](FName,bool){ return true; };
    auto Rejected=[&](const FString& Input)
    {
        return !FTrioMotion::ReadProfiles(Rules,Rows,Input,Both) && Rows.IsEmpty() && Rules.MoveTiming.IsEmpty();
    };
    TestFalse(TEXT("Missing Forward bind"),FTrioMotion::ReadProfiles(Rules,Rows,Json,
        [](FName Key,bool Forward){ return !(Forward && Key=="Trio_ScreenBump"); }));
    TestTrue(TEXT("Duplicate clip before JSON coalescing"),Rejected(Json.Replace(TEXT("\"Trio_BoxOut\":"),
        TEXT("\"Trio_BoxOut\":{},\"Trio_BoxOut\":"))));
    TSharedPtr<FJsonObject> Doc;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Doc)) return false;
    const auto& Clip=Doc->GetObjectField(TEXT("Clips"))->GetObjectField(TEXT("Trio_BoxPinned"));
    const auto& Markers=Clip->GetObjectField(TEXT("Markers"));
    auto Corrupt=[&](int Frame)
    {
        Markers->SetNumberField(TEXT("contact"),Frame);
        Clip->SetNumberField(TEXT("ContactS"),double(Frame)/FTrioTiming::Hz);
        FString Modified;
        FJsonSerializer::Serialize(Doc.ToSharedRef(),TJsonWriterFactory<>::Create(&Modified));
        return Rejected(Modified);
    };
    TestTrue(TEXT("Paired offset mismatch"),Corrupt(Markers->GetIntegerField(TEXT("contact"))-1));
    TestTrue(TEXT("Outside clip"),Corrupt(-1));
    TestTrue(TEXT("Failure leaves rules reusable"),FTrioMotion::ReadProfiles(Rules,Rows,Json,Both));
    TestFalse(TEXT("Existing key collision"),FTrioMotion::ReadProfiles(Rules,Rows,Json,Both));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioContactTest,"T3.Trio.Motion.Contact",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioContactTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    using EScreen=FTrioMotion::EScreen;
    FMatch M;
    FProfiles Rows;
    if (!Fixture(*this,M.T,Rows)) return !HasAnyErrors();
    M.TeamSize=3;
    M.T.InitializeMoveTiming();
    FTrioMotion Motion(M,Rows);
    for (int Shoulder:{-1,1})
    for (bool A:{false,true})
    for (bool B:{false,true})
    {
        M.Owner=0;
        M.Phase=EPlay::Carry;
        const int I=M.TeamSize-1,J=M.PlayerCount()-1;
        M.A[I].P={1,0};
        M.A[I].Route=ERoute::Set;
        M.A[J].P=V2(1,Shoulder*M.T.Gap);
        M.A[J].Route=ERoute::Face;
        M.ScreenHit=false;
        auto Pose=[&](int Slot,const FTrioMotion::FCue& Cue,float Age)
        {
            return Motion.Sample(Slot,M.A[Slot].Route,Cue,Age,Slot==I ? A : B);
        };
        TestTrue(TEXT("No reaction on clean pass"),Pose(J,Motion.RequestScreen(I,J),Dt).Clip.IsNone());
        TestTrue(TEXT("No impact before sweep"),Pose(J,Motion.RequestScreen(I,J,EScreen::Impact),0).Clip.IsNone());
        TestTrue(TEXT("Reject spare slot"),Pose(I,Motion.RequestScreen(I,J+1),Dt).Clip.IsNone());
        for (EScreen Response:{EScreen::Over,EScreen::Under,EScreen::Impact})
        {
            if (Response==EScreen::Impact)
                TestTrue(TEXT("Defender sweep hits the pick"),M.Sweep(J,V2(0,-Shoulder*.05),Dt) && M.ScreenHit);
            const auto Pair=Motion.RequestScreen(I,J,Response);
            const auto First=Pose(I,Pair,0),Second=Pose(J,Pair,0);
            if (!TestTrue(TEXT("Both rig poses"),Rows.Contains(First.Clip) && Rows.Contains(Second.Clip) &&
                          First.ForwardRig==A && Second.ForwardRig==B)) return false;
            const auto& L=Rows[First.Clip];
            const auto& R=Rows[Second.Clip];
            const float Age=Response==EScreen::Impact ? 0 : FMath::Max(L.ContactS,R.ContactS);
            const auto Set=Pose(I,Pair,Age),Other=Pose(J,Pair,Age);
            TestTrue(TEXT("Exact contact on both partners"),Set.Forward==-Other.Forward &&
                FMath::IsNearlyEqual(Set.NormalizedTime*L.RecoverS(),L.ContactS) &&
                FMath::IsNearlyEqual(Other.NormalizedTime*R.RecoverS(),R.ContactS));
            TestTrue(TEXT("Only a confirmed impact bumps"),(Other.Clip=="Trio_ScreenBump")==(Response==EScreen::Impact));
            if (Response==EScreen::Impact)
                TestTrue(TEXT("No approach applied twice"),Other.RootM.IsNearlyZero() && Set.PlantMask==3);
        }

        M.Phase=EPlay::Shot;
        M.A[J].Sealed=true;
        M.A[J].Rival=I;
        M.A[J].Route=ERoute::Box;
        M.A[I].Route=ERoute::Crash;
        const auto Seal=Motion.RequestBoxOut(J,I);
        for (float Hold:{.25f,.5f,1.f})
        {
            const auto L=Pose(J,Seal,Hold),R=Pose(I,Seal,Hold);
            TestTrue(TEXT("Sustain facing and both world locks without looping"),L.Forward==R.Forward &&
                L.PlantMask==3 && R.PlantMask==3 && L.NormalizedTime==R.NormalizedTime &&
                L.RootM==Pose(J,Seal,Hold+Dt).RootM && R.RootM==Pose(I,Seal,Hold+Dt).RootM);
        }
        M.A[J].Sealed=false;
        TestTrue(TEXT("Release both on tip"),Pose(I,Seal,Dt).Clip.IsNone() && Pose(J,Seal,Dt).Clip.IsNone());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioSealBreakTest,"T3.Trio.Motion.SealBreak",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioSealBreakTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    using EAction=FTrioMotion::EAction;
    FMatch M;
    FProfiles Rows;
    if (!Fixture(*this,M.T,Rows)) return !HasAnyErrors();
    M.TeamSize=3;
    M.T.InitializeMoveTiming();
    const FTrioMotion Motion(M,Rows);
    auto& Requests=M.Audit.TrioMotion;
    const auto& Spin=Rows.FindChecked("Trio_BoxSpinOff");
    constexpr int Inside=3,Rival=1;
    M.Owner=M.Selected=M.Team=0;
    M.Phase=EPlay::Shot;
    M.ReboundSpot=M.Rim(0);
    M.A[Inside].P=M.ReboundSpot+V2(.643,0);
    M.A[Rival].P=M.ReboundSpot+V2(.943,0);
    M.Data[Inside].Power=35;
    M.Data[Rival].Power=95;
    for (bool Break:{false,true})
    {
        M.ClearGlass();
        M.A[Inside].Brace=true;
        FTrioMotion::FPlayback Outside,Boxer;
        M.Glass(.06f);
        const float Base=M.A[Inside].Rank;
        M.Glass(.06f);
        Requests.Update(M);
        const auto Pin=Motion.Sample(Rival,Outside);
        TestTrue(TEXT("Leading alone cannot escape"),M.A[Inside].Sealed && M.A[Rival].Leading>0 &&
            Pin.Clip=="Trio_BoxPinned");
        M.A[Inside].Brace=Break;
        M.Live+=.11f;
        M.Glass(.11f);
        Requests.Update(M);
        TestTrue(TEXT("Same rank and winner after release"),!M.A[Inside].Sealed &&
            M.A[Inside].Rank==Base && M.Leader==Rival && M.Owner==0);
        const auto Exit=Motion.Sample(Rival,Outside);
        if (!Break)
        {
            TestTrue(TEXT("No spin on ordinary release"),Exit.Clip.IsNone() &&
                Requests.Slots[Rival].Cue.Action==EAction::Route);
            continue;
        }
        TestTrue(TEXT("Only the escaped rival plays from authored contact"),
            Exit.Clip=="Trio_BoxSpinOff" && Exit.Forward==Pin.Forward && Exit.RootM.IsNearlyZero() &&
            Exit.PlantMask==Spin.PlantMaskAt(Spin.ContactS,false) &&
            FMath::IsNearlyEqual(Exit.NormalizedTime*Spin.RecoverS(),Spin.ContactS) &&
            Motion.Sample(Inside,Boxer).Clip.IsNone());
        const auto Event=Requests.Slots[Rival];
        M.Live+=Dt;
        M.Glass(Dt);
        Requests.Update(M);
        TestTrue(TEXT("Subsequent publication advances the same spin"),
            Requests.Slots[Rival].Started==Event.Started &&
            Motion.Sample(Rival,Outside).NormalizedTime>Exit.NormalizedTime);
        ++M.Id;
        TestTrue(TEXT("Stale possession cannot spin"),Motion.Sample(Rival,Outside).Clip.IsNone());
        --M.Id;
        M.A[Inside].Rival=2;
        TestTrue(TEXT("Reassignment ends the spin"),Motion.Sample(Rival,Outside).Clip.IsNone());
        M.A[Inside].Rival=Rival;
        M.Phase=EPlay::Loose;
        Requests.Update(M);
        TestTrue(TEXT("Tip cancels recovery"),Motion.Sample(Rival,Outside).Clip.IsNone());
        M.Phase=EPlay::Shot;
        Requests.Slots[Rival]=Event;
        M.Selected=Rival;
        Requests.Update(M);
        TestTrue(TEXT("Manual control cancels recovery"),Motion.Sample(Rival,Outside).Clip.IsNone());
        M.Selected=0;
        Requests.Slots[Rival]=Event;
        M.Live+=Spin.RecoverS();
        Requests.Update(M);
        TestTrue(TEXT("No replay after recovery"),Requests.Slots[Rival].Cue.Action==EAction::Route &&
            Motion.Sample(Rival,Outside).Clip.IsNone());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioPublishedTest,"T3.Trio.Motion.Published",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioPublishedTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    FMatch M;
    FProfiles Rows;
    if (!Fixture(*this,M.T,Rows)) return !HasAnyErrors();
    const FTrioMotion Motion(M,Rows);
    M.TeamSize=3;
    M.Phase=EPlay::Carry;
    M.Owner=M.Selected=0;
    M.A[M.Owner].Mark=5;
    M.A[2].ForwardRig=true;
    auto& Requests=M.Audit.TrioMotion;
    const auto& Bump=Rows.FindChecked("Trio_ScreenBump");
    for (ERoute Exit:{ERoute::Roll,ERoute::Pop})
    {
        ++M.Id;
        const int Id=M.Id;
        M.ScreenHit=false;
        M.A[2].P={1,0};
        M.A[2].Route=ERoute::Set;
        M.A[5].P=V2(1,M.T.Gap);
        M.A[5].Route=ERoute::Face;
        FTrioMotion::FPlayback Screen,Guard;
        Requests.Update(M);
        M.Sweep(5,V2(0,-.05),Dt,true);
        TestTrue(TEXT("Probe never bumps"),!M.ScreenHit && Motion.Sample(5,Guard).Clip!="Trio_ScreenBump");
        M.Live+=Dt;
        M.Sweep(5,V2(0,-.05),Dt);
        TestTrue(TEXT("Screen is legal"),M.ScreenHit && M.Owner==0 && M.Id==Id &&
                 M.Phase==EPlay::Carry && !M.A[2].Turnovers);
        const auto Set=Motion.Sample(2,Screen),Hit=Motion.Sample(5,Guard);
        const float HitAt=M.Live;
        TestTrue(TEXT("Paired collision from publication"),Set.Clip=="Trio_ScreenSet" && Set.ForwardRig &&
            Hit.Clip=="Trio_ScreenBump" && !Hit.ForwardRig && Hit.Forward==-Set.Forward &&
            Hit.RootM.IsZero() && Set.PlantMask==3);
        M.A[2].Route=Exit;
        M.Live+=Dt;
        Requests.Update(M);
        const auto Joined=Motion.Sample(2,Screen),Reaction=Motion.Sample(5,Guard);
        TestTrue(TEXT("Roll and pop leave set without a stride flash"),Joined.Blend==1 &&
            Joined.PlantMask==3 && Joined.NormalizedTime==0 && !Joined.Clip.IsNone());
        // A long plant releases the joined roll/pop. The live route can
        // change before the next publication, leaving an empty sample.
        auto Released=Screen;
        const V2 BeforeRelease=M.A[2].P;
        M.A[2].P+=V2(1,0);
        TestTrue(TEXT("Long plant releases the join"),Motion.Sample(2,Released).Clip.IsNone() &&
            Released.JoinedAt<0 && Released.ReleasedAt>=0);
        M.A[2].Route=ERoute::Space;
        TestTrue(TEXT("Empty route after release returns stride"),Motion.Sample(2,Released).Clip.IsNone());
        M.A[2].P=BeforeRelease;
        M.A[2].Route=Exit;
        FTrioMotion::FPlayback Slip;
        TestTrue(TEXT("A slip still blends from stride"),Motion.Sample(2,Slip).Blend==0);
        TestEqual(TEXT("Bump continues after reassignment"),Reaction.Clip,Hit.Clip);
        // Match.Live is a float. Its measured interval can differ from Dt
        // after addition, especially late in the game.
        const float SinceHit=M.Live-HitAt;
        TestTrue(TEXT("Recovery clock advances"),Reaction.NormalizedTime>Hit.NormalizedTime);
        TestEqual(TEXT("Original contact clock survives the switch"),Reaction.NormalizedTime,
                  (Bump.ContactS+SinceHit)/Bump.RecoverS());
        auto Manual=Guard;
        M.Selected=5;
        Requests.Update(M);
        TestTrue(TEXT("Manual control cancels the retained impact"),Motion.Sample(5,Manual).Clip.IsNone());
        M.Selected=0;
        M.Live+=Bump.RecoverS();
        Requests.Update(M);
        TestTrue(TEXT("No second bump from sticky match flag"),Motion.Sample(5,Guard).Clip.IsNone());
    }
    TestTrue(TEXT("Baked motion available in 3v3"),FTrioMotion::Enabled(M));
    M.T.Trio.Reset();
    FTrioMotion::FPlayback Playing;
    Playing.Slot=2;
    TestTrue(TEXT("Unpublished motion releases the previous slot"),
        !FTrioMotion::Enabled(M) && Motion.Sample(2,Playing).Clip.IsNone() && Playing.Slot==INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioStressTest,"T3.Trio.Motion.SixActive",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioStressTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    FMatch M;
    FProfiles Rows;
    if (!Fixture(*this,M.T,Rows)) return !HasAnyErrors();
    FTrioMotion Motion(M,Rows);
    M.TeamSize=3;
    M.Owner=INDEX_NONE; // synthetic loose-ball stress scene
    M.Phase=EPlay::Loose;
    const ERoute Routes[]={ERoute::Set,ERoute::Flash,ERoute::Backdoor,ERoute::Face,ERoute::Help,ERoute::Recover};
    FTrioMotion::FCue Cues[FMatch::MaxPlayers];
    for (int I:M.Players())
    {
        M.A[I].P=V2(I%3,I/3);
        M.A[I].Face=V2(1,0);
        M.A[I].Route=Routes[I];
        Cues[I]=Motion.RequestRoute(I);
    }
    Cues[0]=Cues[3]=Motion.RequestScreen(0,3,FTrioMotion::EScreen::Over);
    for (int Frame=1;Frame<=30;++Frame)
        for (int I:M.Players())
        {
            const auto Pose=Motion.Sample(I,Routes[I],Cues[I],Frame*Dt,I%2!=0);
            TestTrue(TEXT("All six sampled without moving a slot"),!Pose.Clip.IsNone() &&
                Pose.NormalizedTime>=0 && Pose.NormalizedTime<=1 && Pose.Blend>=0 && Pose.Blend<=1 &&
                M.A[I].P==V2(I%3,I/3));
        }
    M.Phase=EPlay::Carry;
    M.Owner=0;
    const int Slot=5;
    auto& P=M.A[Slot];
    for (bool Rig:{true,false})
    for (int Trial=0;Trial<10;++Trial)
    {
        P.Velocity=V2(0,Trial%2 ? 3 : -3);
        P.Route=ERoute::Recover;
        auto Cue=Motion.RequestRoute(Slot);
        const auto& Row=Rows.FindChecked("Trio_RotateSlide");
        for (int Key=0;Key<Row.Plants.Num()-1;++Key)
        {
            const auto Pose=Motion.Sample(Slot,P.Route,Cue,float(Key)/FTrioTiming::Hz,Rig);
            TestTrue(TEXT("Mirrored foot and root agree"),Pose.Mirror==(Trial%2!=0) &&
                (Pose.RootM|P.Velocity)>=0 && Pose.Planted(Trial%2)==bool(Row.Plants[Key]&1) &&
                Pose.Planted(1-Trial%2)==bool(Row.Plants[Key]&2));
        }
        Cue.ExitS=Row.BlendOutS;
        TestTrue(TEXT("Aborted slide returns to stride"),Motion.Sample(Slot,P.Route,Cue,Row.HoldS,Rig).Clip.IsNone());
        P.Route=Trial%2 ? ERoute::Roll : ERoute::Pop;
        Cue=Motion.RequestRoute(Slot);
        const auto Exit=Motion.Sample(Slot,P.Route,Cue,0,Rig);
        TestTrue(TEXT("Common screen seam"),Exit.RootM.IsNearlyZero() && Exit.PlantMask==3);
        M.Phase=EPlay::Pass;
        M.PassReceiver=Slot;
        TestTrue(TEXT("Grip wins on first receiving tick"),Motion.Sample(Slot,P.Route,Cue,Dt,Rig).Clip.IsNone());
        M.Phase=EPlay::Carry;
    }
    P.Route=ERoute::Space;
    auto Jog=Motion.RequestRoute(Slot);
    const auto& Track=M.MoveTiming("Trio_RelocateJog");
    Jog.DistanceM=float(Track.Root.Last().Size());
    const auto Seam=Motion.Sample(Slot,P.Route,Jog,1,false);
    TestTrue(TEXT("Single endpoint, no second blend"),Seam.NormalizedTime<.0001f && Seam.Blend==1 &&
        FMath::IsNearlyEqual(Seam.RootM.Size(),double(Jog.DistanceM),.0001));
    P.Down=Dt;
    TestTrue(TEXT("Fall takes priority"),Motion.Sample(Slot,P.Route,Jog,1,false).Clip.IsNone());
    P.Down=0;
    P.Throw.Left=Dt;
    TestTrue(TEXT("Throw takes priority"),Motion.Sample(Slot,P.Route,Jog,1,false).Clip.IsNone());
    P.Throw.Left=0;
    Jog.Interrupted=true;
    TestTrue(TEXT("Live input wins"),Motion.Sample(Slot,P.Route,Jog,1,false).Clip.IsNone());
    Jog.Interrupted=false;
    ++M.Id;
    TestTrue(TEXT("Turnover clears route"),Motion.Sample(Slot,P.Route,Jog,1,false).Clip.IsNone());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioMotionParityTest,"T3.Trio.Motion.SimulationParity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioMotionParityTest::RunTest(const FString&)
{
    using namespace TrioMotionTests;
    FCourtRules Authored;
    FProfiles Rows;
    if (!Fixture(*this,Authored,Rows)) return !HasAnyErrors();
    for (int Size:{2,3})
    {
        FMatch Control;
        Control.Start(0,119,nullptr,180,false,FString(),Size);
        Control.LocalTeams=true;
        Control.Gain(0);
        const int Receiver=Size-1;
        Control.A[Receiver].Route=ERoute::Backdoor;
        Control.A[Receiver].RouteTime=1;
        for (const auto& Row:Rows) Control.T.MoveTiming.Remove(Row.Key);
        FMatch Visible=Control;
        for (const auto& Row:Rows)
            Visible.T.MoveTiming.Add(Row.Key,Authored.MoveTiming.FindChecked(Row.Key));
        const FTrioMotion Motion(Visible,Rows);
        const auto Cue=Motion.RequestRoute(Receiver);
        int Samples=0;
        for (int Tick=0;Tick<120;++Tick)
        {
            const auto Pose=Motion.Sample(Receiver,ERoute::Backdoor,Cue,Tick*Dt,Visible.A[Receiver].ForwardRig);
            Samples+=!Pose.Clip.IsNone();
            for (auto* Game:{&Control,&Visible})
            {
                auto& Input=Game->Script[0];
                Input.Pass=Tick==20;
                Input.PassTarget=Receiver;
                Game->Step(Dt,{});
            }
            if (!TestTrue(TEXT("Same events, possession, ball, score and random stream each tick"),
                Control.Id==Visible.Id && Control.Owner==Visible.Owner && Control.Phase==Visible.Phase &&
                Control.Message==Visible.Message && Control.Actor==Visible.Actor && Control.Ball==Visible.Ball &&
                Control.Z==Visible.Z && Control.Score[0]==Visible.Score[0] && Control.Score[1]==Visible.Score[1] &&
                Control.Rand.GetCurrentSeed()==Visible.Rand.GetCurrentSeed())) return false;
            for (int I:Control.Players())
                if (!TestTrue(TEXT("Identical simulation roots"),Control.A[I].P==Visible.A[I].P)) return false;
        }
        TestTrue(TEXT("Visual branch exercised"),Samples>0);
    }
    return true;
}
#endif

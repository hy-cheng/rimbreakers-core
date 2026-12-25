#include "Match.h"
#include "SpinRig.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "OffenseView.h"
#include "CircuitData.h"
#include "SeatLobby.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "CourtHeadroom.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpinGestureTest,"T3.Rules.SpinGesture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpinGestureTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    const auto& G=M.T.Spin;
    const V2 Up(0,-1);
    for (int Sign : {-1,1})
    for (int Mode=0;Mode<3;++Mode)
    {
        FSpinGesture Pad;
        FCommands C;
        const float Arc=G.ArcDeg-(Mode==1 ? 1 : 0);
        const float Time=G.MaxS+(Mode==2 ? .01f : 0.f);
        Pad.Sample(M.T,Up,0,false,C);
        for (int K=1;K<=8;++K)
        {
            Pad.Sample(M.T,Up.GetRotated(Sign*K*Arc/8),Time/8,false,C);
            TestTrue(TEXT("Sweep cannot leak a flick"),C.Flick.IsNearlyZero());
            TestEqual(TEXT("Signed threshold and deadline"),int(C.Spin),Mode==0 && K==8 ? Sign : 0);
        }
        Pad.Sample(M.T,Up,.01f,false,C);
        Pad.Sample(M.T,{},.01f,false,C);
        TestTrue(TEXT("No trailing cross"),!C.Spin && C.Flick.IsNearlyZero());
    }
    FSpinGesture Pad;
    FCommands C;
    Pad.Sample(M.T,Up,0,false,C);
    Pad.Sample(M.T,{},.02f,false,C);
    TestTrue(TEXT("Quick flick on return"),C.Flick==Up && !C.Spin);
    Pad.Sample(M.T,Up,0,false,C);
    Pad.Sample(M.T,Up,G.FlickBufferS,false,C);
    TestTrue(TEXT("Straight hold commits once"),C.Flick==Up);
    Pad.Sample(M.T,Up,.1f,false,C);
    TestTrue(TEXT("No repeated held flick"),C.Flick.IsNearlyZero());
    Pad.Sample(M.T,{},0,false,C);
    for (int Angle : {0,60,120,60,120,180})
    {
        Pad.Sample(M.T,Up.GetRotated(Angle),.03f,false,C);
        TestTrue(TEXT("Reversal cancels"),!C.Spin && C.Flick.IsNearlyZero());
    }
    Pad.Sample(M.T,{},0,false,C);
    for (int Sign : {-1,1})
    {
        Pad.Sample(M.T,Up,0,true,C);
        Pad.Sample(M.T,{},.025f,true,C);
        TestTrue(TEXT("Arrow grace"),C.Flick.IsNearlyZero());
        Pad.Sample(M.T,V2(Sign,0),.04f,true,C);
        Pad.Sample(M.T,{},.025f,true,C);
        Pad.Sample(M.T,-Up,.04f,true,C);
        TestEqual(TEXT("Keyboard arrow direction"),int(C.Spin),Sign);
        Pad.Sample(M.T,{},.01f,true,C);
    }
    Pad.Sample(M.T,Up,0,true,C);
    Pad.Sample(M.T,{},G.ArrowGapS,true,C);
    TestTrue(TEXT("Single arrow tap"),C.Flick==Up);
    M.Gain(0);
    FSeatLobby Lobby;
    Lobby.Devices[1].Connected=true;
    Lobby.Move(1,-1);
    for (int K=0;K<=6;++K)
    {
        Lobby.Devices[1].Input.Flick=Up.GetRotated(30*K);
        Lobby.Route(M,.03f);
    }
    TestEqual(TEXT("Local seat spin (optional right stick)"),int(M.Script[0].Spin),1);
    Lobby.ClearPresses(M);
    TestTrue(TEXT("No replay on substep"),!M.Script[0].Spin && M.Script[0].Flick.IsNearlyZero());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpinCameraTest,"T3.Rules.SpinCamera",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpinCameraTest::RunTest(const FString&)
{
    float Pitch=0, Fov=0;
    if (!GConfig->GetFloat(TEXT("Broadcast"),TEXT("PitchDeg"),Pitch,GGameIni) ||
        !GConfig->GetFloat(TEXT("Broadcast"),TEXT("FovDeg"),Fov,GGameIni)) return false;
    FCourtCamera Camera;
    Camera.Load();
    for (auto Mode : {ECourtCameraMode::Broadcast,ECourtCameraMode::BehindPlay})
    for (int I : {0,2})
    for (int Sign : {1,-1})
    {
        FMatch M;
        M.Start(-1,119);
        M.Live=3;
        M.Gain(I);
        auto& P=M.A[I];
        P.P={0,0};
        P.Face=M.Rim(I/2).GetSafeNormal();
        M.A[I^2].P=P.Face*1.2;
        FCommands C;
        Camera.Advance(M,0);
        const bool Behind=Mode==ECourtCameraMode::BehindPlay;
        const FCameraBasis View=Behind ? Camera.Basis : FCameraBasis{};
        const FRotator Lens(-(Behind ? Camera.PitchDeg : Pitch),View.Yaw,0);
        FCourtSticks Sticks;
        // Screen Y increases down. A clockwise stick goes up, right, down.
        for (const V2 Stick : {V2(0,-1),V2(Sign,0),V2(0,1)})
            Sticks.Read(M,I,C,Stick,M.T.Spin.MaxS/3,false,View);
        M.Act(I,C,1.f/60);
        const FName Expected=Sign>0 ? FName("OB_Spin_L") : FName("OB_Spin_R");
        if (!TestEqual(TEXT("Gesture selects authored direction"),P.MoveClip,Expected)) return false;
        const FQuat Body=FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(P.Face.Y,P.Face.X))-90,0).Quaternion();
        for (const TCHAR* Rig : {TEXT("Guard"),TEXT("Forward")})
        {
            const FString Path=OffenseView::Sequence(M,FString(TEXT("/Game/Hoops/"))+Rig,P.MoveClip)+"."+P.MoveClip.ToString();
            const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
            if (!TestNotNull(*Path,Seq)) return false;
            const auto& Ref=Seq->GetSkeleton()->GetReferenceSkeleton();
            const int Hip=Ref.FindBoneIndex(TEXT("pelvis"));
            if (!TestTrue(TEXT("Spin has pelvis"),Hip!=INDEX_NONE)) return false;
            auto Rotation=[&](double At)
            {
                FQuat Q=FQuat::Identity;
                for (int Bone=Hip;Bone!=INDEX_NONE;Bone=Ref.GetParentIndex(Bone))
                {
                    FTransform Local;
                    Seq->GetBoneTransform(Local,FSkeletonPoseBoneIndex(Bone),FAnimExtractContext(At),false);
                    Q=Local.GetRotation()*Q;
                }
                return Q;
            };
            // Track a horizontal axis from the initial pose so bind differences
            // cannot reverse the sign. Positive winding in screen pixels is CW.
            const FVector Axis=Rotation(0).UnrotateVector(FVector::RightVector);
            V2 Previous{};
            double Winding=0;
            const int Samples=Seq->GetNumberOfSampledKeys()-1;
            if (!TestTrue(TEXT("Spin has motion samples"),Samples>2)) return false;
            for (int K=0;K<=Samples;++K)
            {
                const FVector Heading=Body.RotateVector(Rotation(Seq->GetPlayLength()*double(K)/Samples).RotateVector(Axis));
                const FVector LocalHeading=Lens.UnrotateVector(Heading);
                const V2 Screen(LocalHeading.Y,-LocalHeading.Z);
                if (K) Winding+=FMath::Atan2(Previous^Screen,Previous|Screen);
                Previous=Screen;
            }
            TestTrue(*FString::Printf(TEXT("%s seat %d projected turn %.1f deg"),*Path,I,FMath::RadiansToDegrees(Winding)),
                Sign*Winding>1.5*PI);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBaseSpinTest,"T3.Rules.BaseSpin",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBaseSpinTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119);
    M.Live=3;
    M.Gain(0);
    M.A[0].P={0,0};
    M.A[2].P={4,0};
    M.A[3].P={4,4};
    const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    TestTrue(TEXT("Forward bind height ratio"),FMath::IsNearlyEqual(SpinRig::Scale("amara_okafor"),194./185.,.0001));
    TestTrue(TEXT("Guard bind height ratio"),FMath::IsNearlyEqual(SpinRig::Scale("tala_dizon"),163./170.,.0001));
    for (const auto& Id : Roster->GetRowNames())
    for (int Sign : {-1,1})
    for (bool Repeat : {false,true})
    {
        FMatch Trial=M;
        Trial.Data[0]=*Roster->FindRow<FAthleteRow>(Id,TEXT("Spin"));
        auto& P=Trial.A[0];
        P.Face=Repeat ? V2(-1,0) : V2(1,0);
        if (Repeat) P.LastCross=Trial.Live-Trial.T.CooldownS;
        FCommands C;
        C.Spin=Sign;
        Trial.Act(0,C,1.f/60);
        TestEqual(*Id.ToString(),P.MoveClip,Trial.SpinClip(Sign,Repeat));
        TestTrue(TEXT("Signed turn with mirrored body"),P.Left==(Sign>0) && (P.Face^P.Stride)*Sign<0);
        const auto& D=Trial.MoveTiming(P.MoveClip);
        TestTrue(TEXT("Authored spin markers"),D.FumbleS>0 && D.ChainCancelStartS>D.FumbleS &&
            D.ChainCancelEndS<D.BreakResolveS && !D.FumbleClip.IsNone());
        TestTrue(TEXT("Authored side and forward travel"),FMath::IsNearlyEqual(P.TravelM,float(D.SpinExitM.Size()*SpinRig::Scale(Id)),.001f));
        const V2 Delta=Trial.HandleDelta(P,0,D.DurationS);
        TestTrue(TEXT("Scaled curve lands at forecast exit"),Delta.Equals(P.Stride*P.TravelM,.0001));
        P.CrossAge=Repeat ? D.RepeatExposureSStart : D.FirstExposureSStart;
        TestTrue(TEXT("Spin exposure"),Trial.Window(0));
        if (Id=="ji_yeon_park")
        {
            P.Cancel();
            Trial.StartCross(0,(Trial.Rim(0)-P.P).GetSafeNormal(),false);
            TestTrue(TEXT("Straight flick still crosses"),P.MoveClip.ToString().StartsWith(TEXT("OB_Quick_")));
        }
    }
    for (bool Upgrade : {false,true})
    {
        auto Trial=M;
        auto& P=Trial.A[0];
        P.Face={1,0};
        if (Upgrade) P.SpinClearanceM=FCString::Atof(*Circuit::Row("spin_cycle").Get("value"));
        Trial.StartCross(0,{},false,false,1);
        const auto& D=Trial.MoveTiming(P.MoveClip);
        TestTrue(TEXT("Spin Cycle upgrades lateral clearance"),FMath::IsNearlyEqual(
            FMath::Abs(P.Stride.Y*P.TravelM),FMath::Abs(D.SpinExitM.X)*SpinRig::Scale(Trial.Data[0].Id)+P.SpinClearanceM,.001));
        auto& Q=Trial.A[2];
        Trial.Data[2].ReplacesMove="Plant:Charge";
        Q.P=P.Stride*(Trial.T.Gap+.01);
        Q.Face=-P.Stride;
        Q.Plant=Trial.T.PlantTime;
        Trial.Sweep(0,P.Stride*.2,1.f/60);
        TestTrue(TEXT("Neither spin can be charged"),!P.Stun && Q.Stun && Trial.Owner==0);
    }
    return true;
}
#endif

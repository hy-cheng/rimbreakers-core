#include "PaintPair.h"
#include "ShotOpenness.h"
#include "OffenseView.h"

namespace
{
using EPairKind=FPaintPair::EKind;
struct FProjectedGap { float Across,Down; };
#include "PaintSpacing.inl"
struct FPairWindow
{
    EPairKind Kind;
    FName Attack,Guard;
    float Hit,End;
    const FProjectedGap* Gap;
};
// Both roles share source frame zero. The live contact clock owns retiming.
const FPairWindow PaintWindows[]={
    {EPairKind::Wall,"OB_Pair_Wall_A","OB_Pair_Wall_D",15,32,GapWall},
    {EPairKind::Veer,"OB_Pair_Veer_A","OB_Pair_Veer_D",13,20,GapVeer},
    {EPairKind::Air,"OB_Pair_Wall_A","OB_Pair_Wall_D",15,32,GapWall},
    {EPairKind::Power,"OB_Pair_Bump_A","OB_Pair_Bump_D",24,48,GapBump},
    {EPairKind::Ride,"OB_Pair_Ride_A","OB_Pair_Ride_D",8,20,GapRide},
    {EPairKind::Bump,"OB_Pair_Bump_A","OB_Pair_Bump_D",24,48,GapBump},
    {EPairKind::Chase,"OB_Pair_Chase_A","OB_Pair_Chase_D",11,35,GapChase},
    {EPairKind::Post,"OB_Pair_Post_A","OB_Pair_Post_D",12,17,GapPost},
};
bool PaintInterrupted(const FHooper& P)
{
    return P.Down || P.Stun || P.Seal || P.Sealed || P.Fallen || P.Broken || P.Whiff ||
        !P.Bite.Clip.IsNone() || !P.FinishClip.IsNone() || P.Bowl.ScreenLeft ||
        P.Bowl.ImpactLeft || P.Bowl.StumbleSpan || P.Throw.Left || P.Passing || P.Route==ERoute::Set;
}
}

void FPaintPair::Update(const FMatch& M)
{
    Attack=Guard={};
    if (M.Phase!=EPlay::Carry || !M.IsPlayer(M.Owner) || M.Live<Last || M.StopLeft ||
        M.Ultimate || M.PosterLocked || M.Alley.Valid() || M.PendingBlock.Player>=0 || M.Swat.Active(M))
    { *this={}; return; }
    Last=M.Live;
    const int Owner=M.Owner;
    const auto& P=M.A[Owner];
    const bool Lay=P.Lay && OffenseView::Lay(P.MoveClip);
    const bool Hook=P.Post.Active && P.Post.Hook;
    const bool Same=H==Owner && Trip==M.Id && M.IsPlayer(D);
    EKind Next=EKind::None;
    int Mark=-1;
    float U=-1;
    const auto& Contact=P.Bowl.Touch;
    if (PaintInterrupted(P)) { *this={}; return; }
    if (Lay || Hook)
    {
        U=Lay ? P.Lay/FMath::Max(.001f,M.MoveTiming(P.MoveClip).LayTime) :
            P.Post.Age/FMath::Max(.001f,M.PostRules.HookS);
        const bool Continue=Same && WasLay==Lay && U>=ULast && ULast>=0 && (Lay ? (Kind==EKind::Air || Kind==EKind::Wall || Kind==EKind::Veer) :
            (Kind==EKind::Power || Kind==EKind::Wall));
        if (Continue) { Mark=D; Next=Kind; }
        else
        {
            const auto Read=ShotOpenness::Read(M,Owner,P.P,EFinish::Lay);
            Mark=Read.Defender;
            if (Lay && P.LayContest!=ContestedLayup::ETake::Base)
                Next=P.LayContest==ContestedLayup::ETake::Hang ? EKind::Air :
                    P.LayContest==ContestedLayup::ETake::Contact ? EKind::Wall : EKind::Veer;
            else if (Hook && Read.Top>=.5f)
                Next=P.Post.Style==FPostState::EStyle::Power || P.Post.Style==FPostState::EStyle::Bump ? EKind::Power : EKind::Wall;
        }
    }
    else if (P.Post.Active && !P.Post.Drop)
    {
        Mark=M.ContainingDefender(Owner);
        if (Mark<0) Mark=M.BestContest(Owner,P.P,false);
        Next=EKind::Post;
    }
    else if (Contact.JoltLeft>0 && M.IsPlayer(Contact.JammedBy))
    {
        Mark=Contact.JammedBy;
        Next=EKind::Bump;
    }
    else if (P.GuardState.Burst && (P.CrossAge || P.Extra) && M.IsPlayer(P.TargetMark))
    {
        // A paid attempt alone is not a win. Require a resolved miss or pursuit.
        const auto& Defender=M.A[P.TargetMark];
        const auto& Reach=Defender.Bowl.Touch;
        const bool Miss=Reach.Other==Owner && (Reach.Clip=="DC_LateReach_L" || Reach.Clip=="DC_LateReach_R");
        if (Miss || Defender.GuardState.RunTarget==Owner)
        {
            Mark=P.TargetMark;
            Next=EKind::Chase;
        }
    }
    else if (!P.Post.Active && !P.Hold && !P.DeadDribble && !P.CrossAge && P.Velocity.Size()>.35)
    {
        Mark=M.ContainingDefender(Owner);
        if (Mark>=0) Next=EKind::Bump;
        else for (int J:M.RivalOrder(Owner))
        {
            const auto& Q=M.A[J];
            if (V2::Distance(P.P,Q.P)>M.DefenseRules.EngageM) continue;
            if (Q.GuardState.RunTarget==Owner) Next=EKind::Chase;
            else if (Q.GuardState.Assisting || M.IsLockedDown(J)) Next=EKind::Ride;
            else continue;
            Mark=J;
            break;
        }
    }
    if (Next==EKind::None || !M.IsPlayer(Mark) || M.TeamOf(Mark)==M.Team)
    { *this={}; return; }
    const auto& Q=M.A[Mark];
    const auto& Touch=Q.Bowl.Touch;
    const V2 Delta=Q.P-P.P;
    if (PaintInterrupted(Q) || !Q.Response.Clip.IsNone() || !P.Response.Clip.IsNone() ||
        (Touch.Other>=0 && Touch.Other!=Owner) || (Contact.Other>=0 && Contact.Other!=Mark) ||
        Delta.Size()>M.DefenseRules.EngageM || Delta.Size()<.38)
    { *this={}; return; }
    // A newly resolved jam gets its own contact clock even when it follows a held drive.
    if (!Same || D!=Mark || Kind!=Next || WasLay!=Lay || (U>=0 && U<ULast))
    {
        Trip=M.Id; H=Owner; D=Mark; Kind=Next; Start=M.Live;
        Mirror=Lay ? P.LayLeft : Hook ? P.Left : (P.Face^Delta)<0;
    }
    WasLay=Lay;
    ULast=U;
    for (const auto& W:PaintWindows) if (Kind==W.Kind)
    {
        const bool Jam=Contact.JoltLeft>0 && Contact.JammedBy==D;
        const auto& Timing=M.MoveTiming(P.MoveClip);
        const float Pivot=Lay ? FMath::Clamp(Timing.LaneOpenS/FMath::Max(.001f,Timing.LayTime),.15f,.85f) : .5f;
        const float F=U>=0 ? (U<Pivot ? W.Hit*U/Pivot : W.Hit+(W.End-W.Hit)*(U-Pivot)/(1-Pivot)) :
            Jam ? W.Hit+30*(Touch.Age-M.BowlRules.JamContactS) : (M.Live-Start)*30;
        if (F<0 || F>=W.End) return;
        // Preserve a single time and scale for the two roles. The camera can
        // only measure a projected gap. Never invent depth or move a plant.
        const int K=FMath::FloorToInt(F);
        const float Across=FMath::Lerp(W.Gap[K].Across,W.Gap[K+1].Across,F-K);
        const float Down=FMath::Lerp(W.Gap[K].Down,W.Gap[K+1].Down,F-K);
        const float DistanceCm=float(Delta.Size()*100);
        const float Fit=1-FMath::SmoothStep(85.f,145.f,FMath::Abs(DistanceCm-FMath::Sqrt(Across*Across+Down*Down)));
        const float Envelope=Fit*FMath::SmoothStep(0.f,4.f,F)*(1-FMath::SmoothStep(W.End-6,W.End,F));
        const float Strength=Jam ? .28f : U>=0 ? .45f : .55f;
        Attack={W.Attack,F,Envelope*Strength,Mirror};
        Attack.KeepArms=Lay || P.Post.Active || Jam || M.HandleBeat.Valid();
        Guard={W.Guard,F,Envelope*Strength,Mirror};
        return;
    }
}
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPaintPairTest,"T3.Stride.PaintPair",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPaintPairTest::RunTest(const FString&)
{
    for (const auto& W:PaintWindows)
    {
        for (const TCHAR* Rig:{TEXT("Guard"),TEXT("Forward")})
        {
            for (FName Clip:{W.Attack,W.Guard})
            {
                const FString Path=FString::Printf(TEXT("/Game/Hoops/%s/%s.%s"),Rig,*Clip.ToString(),*Clip.ToString());
                const auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path);
                if (TestNotNull(*Path,Seq))
                    TestTrue(TEXT("Matched duration and locked root"),Seq->bForceRootLock &&
                        FMath::Abs(Seq->GetPlayLength()*30-W.End)<.01f);
            }
        }
    }
    const FName Names[]={"camille_laurent","freya_lindqvist","tala_dizon","mina_takahashi","amara_okafor","sina_taufa"};
    FMatch M;
    M.Start(-1,119,Names,0,false,FString(),3);
    TestEqual(TEXT("Explicit trio"),int(M.PlayerCount()),6);
    M.Gain(0);
    M.Live=2;
    auto& P=M.A[0];
    P.P=M.Rim(0)-V2(1.8,0);
    P.Face=V2(1,0);
    for (int J:{1,2,4,5}) M.A[J].P=V2(-10,J-3);
    auto& Q=M.A[3];
    Q.P=P.P+V2(.8,0);
    Q.Face=-P.Face;
    Q.Velocity={};
    P.Velocity=V2(2,0);
    Q.GuardState.Assisting=true;
    Q.Stance=0;
    FPaintPair Pair;
    Pair.Update(M);
    M.Live+=.2f;
    Pair.Update(M);
    TestTrue(TEXT("Ride on assisting defender"),Pair.Claims(0) && Pair.Claims(3) &&
        !Pair.Claims(1) && Pair.Kind==EPairKind::Ride && Pair.Attack.Frame==Pair.Guard.Frame);
    Q.GuardState.Assisting=false;
    Q.GuardState.RunTarget=0;
    Pair.Update(M);
    M.Live+=.2f;
    Pair.Update(M);
    TestTrue(TEXT("Lost hip"),Pair.Claims(3) && Pair.Kind==EPairKind::Chase);
    Q.GuardState.RunTarget=-1;
    Q.GuardState.Handler=-1;
    P.CrossAge=.1f;
    P.GuardState.Burst=true;
    P.TargetMark=3;
    Pair.Update(M);
    TestFalse(TEXT("No assumed blow-by"),Pair.Claims(0));
    Q.Bowl.Touch.Other=0;
    Q.Bowl.Touch.Clip="DC_LateReach_R";
    Pair.Update(M);
    M.Live+=.2f;
    Pair.Update(M);
    TestTrue(TEXT("Confirmed reach miss"),Pair.Claims(3) && Pair.Kind==EPairKind::Chase);
    Q.Bowl.Touch.Clip="DC_Jam_L";
    Q.Bowl.Touch.Age=M.BowlRules.JamContactS;
    P.Bowl.Touch.JammedBy=P.Bowl.Touch.Other=3;
    P.Bowl.Touch.JoltLeft=.1f;
    Pair.Update(M);
    TestTrue(TEXT("Matched jam clock"),Pair.Kind==EPairKind::Bump && Pair.Attack.Frame==Pair.Guard.Frame && Pair.Claims(0));
    P.Bowl.Touch={};
    Q.Bowl.Touch={};
    P.GuardState.Burst=false;
    P.CrossAge=0;
    P.Velocity={};
    P.Post.Active=true;
    Pair.Update(M);
    M.Live+=.2f;
    Pair.Update(M);
    TestTrue(TEXT("Post pressure"),Pair.Claims(3) && Pair.Kind==EPairKind::Post);
    P.Post.Hook=true;
    P.Post.Style=FPostState::EStyle::Power;
    P.Post.Age=.5f*M.PostRules.HookS;
    Pair.Update(M);
    TestTrue(TEXT("Power finish"),Pair.Claims(3) && Pair.Kind==EPairKind::Power && Pair.Attack.KeepArms);
    P.Post={};
    M.StartLay(0,"OB_Finger_Roll",false);
    P.Lay=M.MoveTiming(P.MoveClip).LayTime*.5f;
    for (auto Choice:{ContestedLayup::ETake::Hang,ContestedLayup::ETake::Contact,ContestedLayup::ETake::Scoop,ContestedLayup::ETake::Reverse})
    {
        Pair={};
        P.LayContest=Choice;
        const auto Pos=P.P;
        const auto Age=P.Lay;
        Pair.Update(M);
        TestTrue(TEXT("One interior read for both meshes"),Pair.Claims(0) && Pair.Claims(3) &&
            Pair.Attack.Frame==Pair.Guard.Frame && Pair.Attack.KeepArms && Pair.Attack.Mirror==Pair.Guard.Mirror);
        TestTrue(TEXT("Preserve shot state"),P.P==Pos && P.Lay==Age && P.LayContest==Choice);
        M.PendingBlock.Player=3;
        Pair.Update(M);
        TestFalse(TEXT("Block takes both roles"),Pair.Claims(3) || Pair.Claims(0));
        M.PendingBlock={};
    }
    P.LayContest=ContestedLayup::ETake::Base;
    Pair.Update(M);
    TestFalse(TEXT("Open lay"),Pair.Claims(0));
    M.Ultimate=true;
    P.LayContest=ContestedLayup::ETake::Contact;
    Pair.Update(M);
    TestFalse(TEXT("Signature owns both"),Pair.Claims(3));
    return true;
}
#endif

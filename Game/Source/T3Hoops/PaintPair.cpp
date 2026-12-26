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

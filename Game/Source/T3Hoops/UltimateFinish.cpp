#include "LightsOut.h"
#include "DunkFlight.h"
#include "TrioUltimates.h"
#include "Match.h"

namespace UltimateTracks
{
#include "UltimateTracks.inl"

template <SIZE_T N>
FVector Sample(const FVector (&Track)[N],float Time)
{
    const float SampleFrame=FMath::Clamp(Time*30.f,0.f,float(N-1));
    const int Index=FMath::FloorToInt(SampleFrame);
    return FMath::Lerp(Track[Index],Track[FMath::Min(Index+1,int(N)-1)],SampleFrame-Index);
}

// Keep the same defender from the press through the paired reaction.
int Defender(const FMatch& M,int I,V2 At)
{
    const auto& D=M.Data[I];
    const bool Front=D.UltimatePrimary=="ShammgodDunk";
    const V2 Axis=(M.Rim(M.TeamOf(I))-At).GetSafeNormal();
    int Pick=INDEX_NONE;
    double Nearest=D.UltimateRangeM;
    for (int J : M.RivalOrder(I))
    {
        const V2 Gap=M.A[J].P-At;
        const double Distance=Gap.Size();
        if (Distance>Nearest || (Front && (Gap|Axis)<=0)) continue;
        if (Pick==INDEX_NONE || Distance<Nearest) { Pick=J; Nearest=Distance; }
    }
    return Pick;
}

// Mirror the release, hand, paired bite and footwork as a unit.
static double FadeSide(const FMatch& M,int I)
{
    return M.Data[I].UltimateMirrored ? -1. : 1.;
}

static FVector FadeTravel(const FMatch& M,int I,float Age)
{
    if (const auto* Setup=M.ShotSetup[I]; Setup && Setup->RootAt)
        return Setup->RootAt(Age);
    FVector Root=Sample(FadeRoot,Age);
    if (const auto* Setup=M.ShotSetup[I])
    {
        constexpr int Frames[]={12,24,36,54,73};
        int K=0;
        const float At=Age*30;
        while (K<4 && Frames[K]<At) ++K;
        const float U=FMath::SmoothStep(K ? float(Frames[K-1]) : 0.f,float(Frames[K]),At);
        const V2 Step=FMath::Lerp(K ? Setup->Travel[K-1] : V2::ZeroVector,Setup->Travel[K],U);
        Root.X=Step.X;
        Root.Y=Step.Y;
    }
    return Root;
}

bool FadeFits(const FMatch& M,int I,V2 Start,V2 Rim)
{
    const V2 Axis=(Rim-Start).GetSafeNormal(),Right(Axis.Y,-Axis.X);
    for (int Frame=0; Frame<int(sizeof(FadeRoot)/sizeof(*FadeRoot)); ++Frame)
    {
        const FVector Root=M.ShotSetup[I] ? FadeTravel(M,I,Frame/30.f) : FadeRoot[Frame];
        const V2 At=Start+Axis*Root.Y+Right*(Root.X*FadeSide(M,I));
        if (FMath::Abs(At.X)>(M.T.Length-M.T.Body)*.5 || FMath::Abs(At.Y)>(M.T.Width-M.T.Body)*.5) return false;
    }
    return true;
}

V2 Offset(const FHooper& P,const FVector& Point)
{
    const V2 Right(P.FinishAxis.Y,-P.FinishAxis.X);
    return Right*Point.X+P.FinishAxis*Point.Y;
}

static bool InsideArc(const FMatch& M,V2 At,V2 Rim)
{
    return V2::Distance(At,Rim)<=M.ThreeLine()-FadeInsideM &&
        (M.CornerThreeM<=0 || FMath::Abs(At.Y)<=M.CornerThreeM-FadeInsideM);
}

double FadeScale(const FMatch& M,int I,V2 Origin,V2 Axis,V2 Rim)
{
    if (M.ShotSetup[I]) return 1;
    // Scale the release frame's root offset; the whole take scales by the same share.
    const FVector Root=Sample(FadeRoot,M.Data[I].UltimateTiming.BallRelease);
    const V2 Right(Axis.Y,-Axis.X), Offset=Right*(Root.X*FadeSide(M,I))+Axis*Root.Y;
    if (InsideArc(M,Origin+Offset,Rim)) return 1;
    double Keep=0, Drop=1;
    for (int Step=0;Step<24;++Step)
    {
        const double Mid=(Keep+Drop)*.5;
        (InsideArc(M,Origin+Offset*Mid,Rim) ? Keep : Drop)=Mid;
    }
    return Keep;
}

V2 FadeRelease(const FMatch& M,int I,V2 Start,V2 Rim)
{
    const V2 Axis=(Rim-Start).GetSafeNormal(), Right(Axis.Y,-Axis.X);
    const FVector Root=FadeTravel(M,I,M.Data[I].UltimateTiming.BallRelease);
    return Start+(Right*(Root.X*FadeSide(M,I))+Axis*Root.Y)*FadeScale(M,I,Start,Axis,Rim);
}

V2 World(const FHooper& P,const FVector& Point)
{
    return P.FinishOrigin+Offset(P,Point);
}

// In 3v3 the press can be several metres outside the recorded spin.
// Spend that distance on the escape, after the mark's reach cue. Keep
// the short authored approach and the entire airborne take unchanged.
static V2 PivotCheck(V2 Origin,V2 Basket)
{
    return Origin+(Basket-Origin).GetSafeNormal()*.14;
}
}

void FMatch::SeekFinish(int I,float Age)
{
    using namespace UltimateTracks;
    auto& P=A[I];
    if (P.FinishClip==MissL || P.FinishClip==MissR)
    {
        const FVector Root=P.FinishClip==MissL ? Sample(MissRootL,Age) : Sample(MissRootR,Age);
        P.FinishAge=Age;
        P.FinishLift=Root.Z;
        P.Face=P.FinishAxis;
        const V2 Delta=World(P,Root)-P.P;
        MoveBy(I,Delta,Delta.Size());
        return;
    }
    if (P.FinishClip=="DefBite_Luana")
    {
        auto Root=Sample(FadeBite,Age);
        if (IsPlayer(Caller) && ShotSetup[Caller])
        {
            const double U=FMath::SmoothStep(0.f,.42f,Age)-.2*FMath::SmoothStep(.42f,P.FinishLand,Age);
            Root=FVector(ShotSetup[Caller]->Bite*U,0);
        }
        if (IsPlayer(Caller)) Root.X*=FadeSide(*this,Caller);
        P.FinishAge=Age;
        P.FinishLift=Root.Z;
        P.Face=P.FinishAxis;
        const V2 Delta=World(P,Root)-P.P;
        MoveBy(I,Delta,Delta.Size());
        return;
    }
    // Rebound history must never select the fake victim's root for a scorer.
    const bool Bit=P.FinishClip=="DefBite_UpAndUnder";
    if ((Data[I].UltimatePrimary=="ShammgodDunk" || Data[I].UltimatePrimary=="UpAndUnder") && !Bit)
    {
        LightsOut::Seek(*this,I,Age);
        return;
    }
    FVector Root=Bit ? Sample(BiteRoot,Age) :
        Data[I].UltimatePrimary=="PivotSpinDunk" ? Sample(PivotRoot,Age) : FadeTravel(*this,I,Age);
    const bool Pivot=!Bit && Data[I].UltimatePrimary=="PivotSpinDunk";
    if (!Bit && Data[I].UltimatePrimary=="DoubleSpinFade")
    {
        const double Keep=FadeScale(*this,I,P.FinishOrigin,P.FinishAxis,Rim(TeamOf(I)));
        Root.X*=Keep*FadeSide(*this,I);
        Root.Y*=Keep;
    }
    V2 Target;
    if (Pivot)
    {
        // PivotRoot and both hand tracks are cumulative in the same clip frame.
        // Rotate their remaining reach about the rim, never about the moving feet.
        const auto& U=Data[I].UltimateTiming;
        const V2 Basket=Rim(TeamOf(I));
        const V2 Approach=(Basket-P.FinishOrigin).GetSafeNormal();
        const FVector Reach=PivotRim-Sample(PivotRoot,FMath::Min(Age,U.RimContact));
        const double Start=FMath::Atan2(PivotRim.X,PivotRim.Y);
        const double End=FMath::Atan2(Reach.X,Reach.Y);
        const double Turn=FMath::SmoothStep(U.SpinStart,U.SpinEnd,Age);
        P.FinishAxis=Approach.GetRotated(FMath::RadiansToDegrees(FMath::Lerp(Start,End,Turn)));
        Target=Basket+Offset(P,Root-PivotRim);
        if (Phase==EPlay::Dunk && I==Owner && Age<U.Takeoff &&
            V2::Distance(Origin,Basket)>U.StartDistanceM)
        {
            const V2 Check=PivotCheck(Origin,Basket);
            const V2 Plant=Basket-Approach*DunkFlight::PivotDistance(U.Takeoff);
            const float Wrap=(U.SpinStart+U.SpinEnd)*.5f;
            const double Sell=FMath::SmoothStep(0.f,U.PivotPlant,Age);
            const double Exit=FMath::SmoothStep(U.SpinStart,Wrap,Age);
            const double Square=FMath::SmoothStep(Wrap,U.SpinEnd,Age);
            const V2 Centre=FMath::Lerp(Check,Plant,FMath::SmoothStep(U.SpinStart,U.Takeoff,Age));
            const V2 Side(Approach.Y,-Approach.X);
            Target=Centre+Side*(.18*Sell-.83*Exit+.65*Square);
            // Slide along the corner line instead of dropping the entire
            // side step when the near foot would cross it.
            if (CornerThreeM>0)
                Target.Y=FMath::Clamp(Target.Y,.001-CornerThreeM,CornerThreeM-.001);
            Root.Z=0;
        }
    }
    else Target=World(P,Root);
    const float StepS=Age-P.FinishAge;
    const V2 Before=P.P;
    P.FinishAge=Age;
    P.FinishLift=Root.Z;
    P.Face=Pivot ? (Rim(TeamOf(I))-Target).GetSafeNormal() : P.FinishAxis;
    if (Bit) P.Air=FMath::Max(UE_SMALL_NUMBER,Age);
    MoveBy(I,Target-P.P,V2::Distance(Target,P.P)+.001);
    if (!Bit && !Pivot && ShotSetup[I] && StepS>UE_SMALL_NUMBER)
        P.Velocity=(P.P-Before)/StepS;
}

double DunkFlight::PivotDistance(float Takeoff)
{
    using namespace UltimateTracks;
    return V2(PivotRim-Sample(PivotRoot,Takeoff)).Size();
}

void FMatch::AdvanceFinish(float Dt)
{
    using namespace UltimateTracks;
    const auto& D=Data[Caller];
    const auto& U=D.UltimateTiming;
    if (D.UltimatePrimary=="ShammgodDunk")
    {
        auto& H=A[Owner];
        const float Before=H.FinishAge;
        SeekFinish(Owner,FMath::Min(Duration,Elapsed));
        if (H.FinishClip.IsNone()) return;
        LightsOut::Follow(*this,Before,Elapsed);
        if (Elapsed>=D.UltimateRelayS && !ensureMsgf(Opponents(Owner).Contains(H.TargetMark),
            TEXT("Lights Out missing defender actor=%d"),Owner)) return;
        if (Before<D.UltimateRelayS && Elapsed>=D.UltimateRelayS)
        {
            auto& Q=A[H.TargetMark];
            Q.FinishOrigin=Q.P;
            Q.FinishClip=U.Reaction;
            Q.Bite={U.Reaction,Q.Face,0,float(Speed(H.TargetMark))};
        }
        if (H.TargetMark>=0 && A[H.TargetMark].FinishClip==U.Reaction)
        {
            // Seek on the attacker's clock. The follow and plant share one
            // endpoint and the same defender-local axes, including at low FPS.
            auto& Q=A[H.TargetMark];
            const auto* Reaction=T.DefenderReads.Profiles.Find(U.Reaction);
            if (!ensureMsgf(Reaction && !Reaction->Root.IsEmpty() && Reaction->RecoverEnd>0,
                TEXT("Missing Lights Out reaction %s"),*U.Reaction.ToString()))
            {
                Q.FinishClip=NAME_None;
                Q.Bite={};
                Q.Lock=Q.FinishLift=0;
                Q.Broken=false;
                return;
            }
            const auto& Track=*Reaction;
            // No Euro anticipation warp here. Keep the recovery clock in sync with the pose.
            Q.FinishAge=Q.Bite.Age=Q.Bite.Elapsed=FMath::Min(Elapsed-D.UltimateRelayS,Track.RecoverEnd);
            const FVector Root=Track.Sample(Q.FinishAge);
            const V2 Delta=World(Q,Root)-Q.P;
            MoveBy(H.TargetMark,Delta,Delta.Size());
            Q.FinishLift=Root.Z;
            Q.Lock=Elapsed+UE_KINDA_SMALL_NUMBER>=LightsOut::RecoveryStart() ? 0.f : BiteRecovery(Q);
            Q.Broken=Elapsed>=D.UltimateHitS && Q.Lock>0;
            if (Elapsed>=LightsOut::RecoveryEnd()-UE_KINDA_SMALL_NUMBER)
            {
                Q.FinishClip=NAME_None;
                Q.Bite={};
            }
        }
        if (Before<D.UltimateHitS && Elapsed>=D.UltimateHitS && H.TargetMark>=0 &&
            T.DefenderReads.Profiles.Contains(U.Reaction))
        {
            UI_AnkleBreaker.Broadcast(Owner,H.TargetMark);
            Event(TEXT("ANKLE BREAK"),Owner,true);
        }
        return;
    }
    const bool Fake=D.UltimatePrimary=="UpAndUnder";
    const bool Fade=D.UltimatePrimary=="DoubleSpinFade";
    if (!Fake && !Fade && Phase==EPlay::Tell)
    {
        // Borrow the dribble-run lead-in. All distance correction ends before clip frame zero.
        const V2 Axis=(Goal-Origin).GetSafeNormal();
        const V2 Start=V2::Distance(Origin,Goal)>U.StartDistanceM
            ? PivotCheck(Origin,Goal) : Goal-Axis*U.StartDistanceM;
        const V2 Target=FMath::Lerp(Origin,Start,FMath::SmoothStep(0.f,Duration,Elapsed));
        const V2 Delta=Target-A[Owner].P;
        MoveBy(Owner,Delta,Delta.Size());
        A[Owner].Face=Axis;
        Ball=Target+Axis*.4;
        return;
    }
    const float Age=Phase==EPlay::Tell ? FMath::Min(Elapsed,D.UltimateTellS) :
        FMath::Min(Elapsed,Duration)+((Fake || Fade) ? D.UltimateTellS : 0.f);
    auto& P=A[Owner];
    if (P.FinishClip.IsNone())
    {
        P.FinishClip=U.Clip;
        P.FinishOrigin=Origin;
        P.FinishAxis=(Goal-Origin).GetSafeNormal();
        if (P.FinishAxis.IsNearlyZero()) P.FinishAxis=V2(Team?-1:1,0);
        P.FinishAge=0;
        if (!Fade && !UltimateBindsMark(Owner)) P.TargetMark=INDEX_NONE;
        if (!Fake && !Fade)
        {
            P.FinishOrigin=Goal-P.FinishAxis*U.StartDistanceM;
        }
        P.FinishLand=U.Land;
    }
    const float Previous=P.FinishAge;
    const bool Peak=Fake && P.FinishAge<U.FakePeak && Age>=U.FakePeak;
    // A simulation step can straddle the marker. Sample the radius and facing
    // at the peak before advancing either take to the end of the step.
    const bool Release=Fade && Previous<U.BallRelease && Age>=U.BallRelease;
    SeekFinish(Owner,Peak ? U.FakePeak : Release ? U.BallRelease : Age);
    if (Fade)
    {
        if (Release)
        {
            // Classic fades are scaled inside the arc. Free step-backs score from the plant.
            Points=ShotSetup[Owner] ? Value(V2::Distance(P.P,Goal),false,P.P.Y) : D.UltimatePoints;
            if (Harness) UE_LOG(LogTemp,Display,TEXT("ULT FADE release=%.3f,%.3f range=%.3f arc=%.3f corner=%.3f keep=%.3f points=%d"),
                P.P.X,P.P.Y,V2::Distance(P.P,Goal),ThreeLine(),CornerThreeM,
                UltimateTracks::FadeScale(*this,Owner,P.FinishOrigin,P.FinishAxis,Goal),Points);
            if (Age>U.BallRelease) SeekFinish(Owner,Age);
        }
        if (Age>=D.UltimateRelayS && Previous<D.UltimateRelayS && P.TargetMark>=0)
        {
            auto& Q=A[P.TargetMark];
            Q.Cancel();
            Q.Velocity={};
            Q.Air=0;
            Q.NormalJump=false;
            Q.FinishOrigin=Q.P;
            Q.FinishAxis=-P.FinishAxis;
            Q.FinishClip=U.Reaction;
            Q.FinishLand=U.ReactionLand;
        }
        if (P.TargetMark>=0)
        {
            auto& Q=A[P.TargetMark];
            if (Q.FinishClip==U.Reaction)
            {
                SeekFinish(P.TargetMark,Age-D.UltimateRelayS);
                if (Q.FinishAge>=Q.FinishLand-UE_KINDA_SMALL_NUMBER) Q.FinishClip=NAME_None;
            }
        }
    }
    if (Fake)
    {
        for (int J : RivalOrder(Owner))
        {
            auto& Q=A[J];
            if (Peak && !Q.Air && V2::Distance(Q.P,P.P)<=D.UltimateRadiusM+UE_KINDA_SMALL_NUMBER)
            {
                BeginJump(J,{},UE_SMALL_NUMBER,true);
                Q.FinishClip=U.Reaction;
                Q.FinishLand=U.ReactionLand;
                Q.FinishOrigin=Q.P;
                Q.FinishAxis=(P.P-Q.P).GetSafeNormal();
                if (Q.FinishAxis.IsNearlyZero()) Q.FinishAxis=-P.FinishAxis;
            }
            if (Q.FinishClip!=U.Reaction) continue;
            SeekFinish(J,FMath::Min(Age-U.FakePeak,Q.FinishLand));
            if (Q.FinishAge+UE_KINDA_SMALL_NUMBER>=Q.FinishLand)
            {
                Q.FinishClip=NAME_None;
                Q.FinishLift=Q.Air=0;
                Q.NormalJump=false;
            }
        }
        if (Peak && Age>U.FakePeak) SeekFinish(Owner,Age);
        return;
    }
    if (Fade)
    {
        // BallM is already relative to the starting feet. Do not add root travel again.
        const float At=FMath::Min(Age,U.BallRelease);
        FVector Hand=P.ForwardRig ? Sample(FadeForward,At) : Sample(FadeGuard,At);
        // The hand rides the clamped root: drop the share of root travel SeekFinish removed.
        const double Cut=1-FadeScale(*this,Owner,P.FinishOrigin,P.FinishAxis,Goal);
        const FVector Root=Sample(FadeRoot,At);
        Hand.X=(Hand.X-Root.X*Cut)*FadeSide(*this,Owner);
        Hand.Y-=Root.Y*Cut;
        if (const auto* Setup=ShotSetup[Owner])
        {
            const float Frame=At*30;
            int K=1;
            while (K<11 && Setup->Hand[K].Frame<Frame && Setup->Hand[K+1].Frame) ++K;
            const auto& A0=Setup->Hand[K-1];
            const auto& A1=Setup->Hand[K];
            const float Mix=FMath::Clamp((Frame-A0.Frame)/(A1.Frame-A0.Frame),0.f,1.f);
            const FVector Socket=FMath::Lerp(A0.Position,A1.Position,Mix);
            const FVector Feet=FadeTravel(*this,Owner,At);
            Hand=FVector(Feet.X+Socket.X,Feet.Y+Socket.Y,Socket.Z+Feet.Z);
        }
        const float Fly=FMath::Clamp((Age-U.BallRelease)/(U.ScoreTime-U.BallRelease),0.f,1.f);
        // After the authored release the ball flies the shared shot arc, lifted to at least
        // the jumper's peak from the release spot. Release frame and score time stay authored.
        const FVector Flight=ShotArc(Owner,World(P,FVector(Hand.X,Hand.Y,0)),Goal,Fly,false,false,
            EShotShape::AtLeastJumper,FVector(0,0,Hand.Z-T.Hand));
        Ball=V2(Flight);
        Z=Flight.Z;
    }
    else
    {
        const FVector Hand=P.ForwardRig ? Sample(PivotForward,Age) : Sample(PivotGuard,Age);
        Ball=Goal+Offset(P,Hand-PivotRim);
        if (Age<U.Takeoff && V2::Distance(Origin,Goal)>U.StartDistanceM)
            Ball=P.P+Offset(P,Hand-Sample(PivotRoot,Age));
        Z=Hand.Z;
    }
}

// One missed steal per nearby defender. This pose never routes through a
// steal, knockdown or ankle-breaker event. Paired choreography has priority.
void FMatch::UltimateReaches(float Dt)
{
    using namespace UltimateTracks;
    const auto& D=Data[Caller];
    const auto& U=D.UltimateTiming;
    const auto& H=A[Owner];
    const int ReachMask=TrioUltimates::VictimMask(*this,Owner);
    for (int J : RivalOrder(Owner))
    {
        auto& Q=A[J];
        if (Q.FinishClip==MissL || Q.FinishClip==MissR)
        {
            SeekFinish(J,FMath::Min(Q.FinishAge+Dt,Q.FinishLand));
            if (Q.FinishAge>=Q.FinishLand) Q.FinishClip=NAME_None;
            continue;
        }
        if (!(ReachMask&(1<<J)) || (UltimateReached&(1<<J)) || !Q.FinishClip.IsNone() || !Q.Bite.Clip.IsNone() ||
            Q.Air || Q.Down || Q.Stun || Q.Lock || Q.Landing || (PosterLocked && PosterDefender==J) || (Victims&(1<<J))) continue;
        if ((D.UltimatePrimary=="ProtectedDunk" || D.UltimatePrimary=="ShammgodDunk" || D.UltimatePrimary=="DoubleSpinFade") && H.TargetMark==J) continue;
        if (D.UltimatePrimary=="UpAndUnder" && H.FinishAge<U.FakePeak &&
            V2::Distance(Q.P,H.P)<=D.UltimateRadiusM) continue;
        if (Z>T.Hand || V2::Distance(Q.P,Ball)>ReachRadius || Elapsed>=Duration) continue;
        if (U.BallRelease>0 && H.FinishAge>=U.BallRelease) continue;
        const V2 Axis=(Goal-Origin).GetSafeNormal();
        const bool Left=(Axis^(Q.P-H.P))>0;
        const float Peak=Left ? PeakL : PeakR;
        float Start=Elapsed;
        if (D.UltimatePrimary=="PivotSpinDunk")
        {
            Start=Left ? PivotStartL : PivotStartR;
            if (Elapsed+UE_KINDA_SMALL_NUMBER<Start) continue;
        }
        UltimateReached|=1<<J;
        Q.Cancel();
        Q.FinishClip=Left ? MissL : MissR;
        Q.FinishLand=Left ? EndL : EndR;
        Q.FinishOrigin=Q.P;
        Q.FinishAxis=(H.P-Q.P).GetSafeNormal();
        if (Q.FinishAxis.IsNearlyZero()) Q.FinishAxis=-Axis;
        Q.Velocity={};
        SeekFinish(J,FMath::Clamp(Elapsed-Start,0.f,Peak));
        if (Harness) UE_LOG(LogTemp,Display,TEXT("ULT REACH actor=%d defender=%d clip=%s age=%.3f"),Owner,J,*Q.FinishClip.ToString(),Elapsed);
    }
}

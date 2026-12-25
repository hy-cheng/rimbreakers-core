#include "SpinGesture.h"
#include "Match.h"
#include "SpinRig.h"
#include "QuickDrive.h"

void FSpinGesture::Sample(const FCourtRules& Rules,FVector2D Stick,float Dt,bool Keyboard,FCommands& Out)
{
    const auto& G=Rules.Spin;
    Out.Flick={};
    Out.Spin=0;
    const double Radius=Stick.Size();
    const bool Neutral=Radius<G.Neutral;
    if (Latched)
    {
        if (Neutral) *this={};
        return;
    }
    if (First.IsNearlyZero())
    {
        if (Radius>=Rules.InputMin) First=Previous=Stick.GetSafeNormal();
        return;
    }
    Age+=Dt;
    auto Finish=[&]()
    {
        *this={};
        Latched=!Neutral;
    };
    if (Neutral)
    {
        NeutralAge+=Dt;
        // Separate arrow presses briefly return through centre.
        if (Keyboard && NeutralAge<G.ArrowGapS && Age<G.MaxS) return;
        if (!Sweeping) Out.Flick=First;
        Finish();
        return;
    }
    NeutralAge=0;
    if (Radius>=Rules.InputMin)
    {
        const V2 Now=Stick.GetSafeNormal();
        const double Turn=FMath::RadiansToDegrees(FMath::Atan2(Previous^Now,Previous|Now));
        Previous=Now;
        if (FMath::Abs(Turn)>G.MaxStepDeg) { Finish(); return; }
        Arc+=Turn;
        if (!Sweeping && FMath::Abs(Arc)>G.StraightDeg) Sweeping=true;
        if (Sweeping)
        {
            if (Peak*Arc<0 || FMath::Abs(Arc)+G.ReverseToleranceDeg<FMath::Abs(Peak))
            {
                Finish();
                return;
            }
            if (FMath::Abs(Arc)>FMath::Abs(Peak)) Peak=Arc;
            if (Age<=G.MaxS+UE_SMALL_NUMBER && FMath::Abs(Arc)+UE_KINDA_SMALL_NUMBER>=G.ArcDeg)
            {
                if (G.Enabled) Out.Spin=Arc>0 ? 1 : -1;
                Finish();
                return;
            }
        }
    }
    if (!Sweeping && Age+UE_SMALL_NUMBER>=G.FlickBufferS)
    {
        Out.Flick=First;
        Finish();
    }
    else if (Age>G.MaxS+UE_SMALL_NUMBER) Finish();
}

void FMatch::ReadStick(int I,V2 Stick,float Dt,bool Keyboard,FCommands& C)
{
    C.Flick={};
    C.Spin=0;
    if (I<0 || I>=PlayerCount()) return;
    auto& Gesture=Gestures[I];
    if (Paused || Phase!=EPlay::Carry || I!=Owner || C.Pass || C.Shoot || C.Special || C.Ultimate ||
        (LegendaryFrozen() && LegendaryLeft>LegendaryBufferS))
    {
        Gesture={};
        Gesture.Latched=Stick.Size()>=T.Spin.Neutral;
        return;
    }
    Gesture.Sample(T,Stick,Dt,Keyboard,C);
    if (C.Spin) C.Flick=SpinDirection(I,C.Spin);
}

FName FMatch::SpinClip(int8 Spin,bool Repeat) const
{
    if (!Spin) return NAME_None;
    const auto& Clips=Spin>0 ? T.Spin.Clockwise : T.Spin.Counter;
    const int Index=Repeat ? 1 : 0;
    if (!ensureMsgf(Clips.IsValidIndex(Index) && T.MoveTiming.Contains(Clips[Index]),
        TEXT("Missing spin take direction=%d repeat=%d seed=%d"),int(Spin),Index,Audit.Seed))
        return NAME_None;
    return Clips[Index];
}

static V2 SpinExit(const FMatch& M,int I,int8 Spin,V2* FacingOut=nullptr)
{
    const auto& P=M.A[I];
    V2 Forward=P.Face.GetSafeNormal();
    if (Forward.IsNearlyZero()) Forward=(M.Rim(M.TeamOf(I))-P.P).GetSafeNormal();
    if (P.Mark>=0)
    {
        const V2 To=M.A[P.Mark].P-P.P;
        if ((Forward|To)>0 && To.Size()<=M.T.TargetRangeM)
        {
            const double Angle=FMath::RadiansToDegrees(FMath::Atan2(Forward^To,Forward|To));
            const double Max=M.T.Spin.MarkCorrectionDeg;
            Forward=Forward.GetRotated(FMath::Clamp(Angle,-Max,Max));
        }
    }
    if (FacingOut) *FacingOut=Forward;
    const auto& D=M.MoveTiming(M.SpinClip(Spin,P.Repeat));
    const V2 Root=D.SpinExitM*SpinRig::Scale(M.Data[I].Id);
    const double Side=Root.X+FMath::Sign(Root.X)*P.SpinClearanceM;
    return Forward*Root.Y+V2(-Forward.Y,Forward.X)*Side;
}

V2 FMatch::SpinDirection(int I,int8 Spin) const
{
    return Spin ? SpinExit(*this,I,Spin).GetSafeNormal() : V2::ZeroVector;
}

void FMatch::SelectSpin(int I,int8 Spin)
{
    auto& P=A[I];
    P.MoveClip=SpinClip(Spin,P.Repeat);
    const V2 Exit=SpinExit(*this,I,Spin,&P.Face);
    P.TravelM=Exit.Size();
    P.Stride=Exit.GetSafeNormal();
    P.Left=MoveTiming(P.MoveClip).SpinExitM.X<0;
}

V2 FMatch::HandleDelta(const FHooper& P,float From,float To) const
{
    const auto& Profile=MoveTiming(P.MoveClip);
    const V2 Step=Profile.Travel(To)-Profile.Travel(From);
    // Only add travel on the exit, after the plant. Prediction uses this same integral.
    const bool Clockwise=T.Spin.Clockwise.Contains(P.MoveClip);
    const float Plant=Clockwise ? DefenseRules.SpinPlantCW : DefenseRules.SpinPlantCCW;
    const float Start=Profile.SpinExitM.IsNearlyZero() ? Profile.FumbleS :
        Plant*T.HandleMoveTimeScale/DefenseRules.SpinHz;
    auto BurstAt=[&](float Age)
    {
        return P.GuardState.Burst ? DefenseRules.BurstM*FMath::SmoothStep(
            Start,Start+DefenseRules.BurstS,Age) : 0.f;
    };
    const V2 Burst=P.Stride*(BurstAt(To)-BurstAt(From));
    if (P.DrivingCross && Profile.SpinExitM.IsNearlyZero())
    {
        const double Advance=SigMoves::StickTake(P.MoveClip) ?
            QuickDrive::StickProgress(Profile,To)-QuickDrive::StickProgress(Profile,From) : Step.X;
        return P.Stride*(Advance*P.TravelM)+Burst+
            P.CrossEntryMps*(QuickDrive::Approach(To)-QuickDrive::Approach(From));
    }
    if (Profile.SpinExitM.IsNearlyZero()) return P.Stride*(Step.X*P.TravelM)+Burst;
    // Keep the authored root intact through the planted turn. The upgrade
    // clears the extra distance on entry, before the pivot foot touches down.
    const V2 Bonus=V2(-P.Face.Y,P.Face.X)*(P.SpinClearanceM*FMath::Sign(Profile.SpinExitM.X));
    const V2 Root=P.Stride*P.TravelM-Bonus;
    const auto Entry=[&](float Age) { return FMath::SmoothStep(0.f,Profile.FumbleS,Age); };
    // Brake the approach before the turning foot plants. Keep the signed
    // curve, clearance and post-plant burst identical for forecasts.
    const V2 Carry=P.CrossEntryMps*(QuickDrive::Approach(To)-QuickDrive::Approach(From));
    return Root*Step.X-V2(-Root.Y,Root.X)*Step.Y+Bonus*(Entry(To)-Entry(From))+Burst+Carry;
}

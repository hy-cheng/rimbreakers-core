#include "Match.h"
#include "AIAdvantage.h"
#include "CourtReport.h"

bool FMatch::CanJumpPass(int I) const
{
    if (I!=Owner || !IsPlayer(I) || !LivePlay() || Ultimate ||
        LegendaryFrozen() || StopLeft>0 || Clock<=0) return false;
    const auto& P=A[I];
    if (P.Down || P.Stun || P.Throw.Left>0 || P.JumpPassAge>=0) return false;
    // X release grades a layup. The ball stays live in hand until Shoot().
    if (Phase==EPlay::Carry)
        return P.Lay>0 || (P.Hold>0 && P.RimFinish()) ||
            (P.DirectionLocked && (P.CrossShot.Side || P.Hold>0));
    // An ordinary dunk carries to contact. Paired finishes have already resolved.
    return Phase==EPlay::Dunk && Elapsed<Duration && !OopFinish &&
        !Alley.Valid() && !PosterLocked && P.Finish!=EFinish::Putback;
}

bool FMatch::TryJumpPass(int I,const FCommands& C)
{
    if (!C.Pass || !IsPlayer(I) || I!=Owner) return false;
    const bool Gear=SeatRules[I].PassMode==2 && !C.Lob && !C.TrapOutlet && !CanJumpPass(I);
    const bool High=(C.TrapOutlet || Gear) && Phase==EPlay::Carry &&
        LivePlay() && !Ultimate && !LegendaryFrozen() && StopLeft<=0 && Clock>JumpPassReleaseS() &&
        A[I].Free() && !A[I].Stun && !A[I].Committed && !A[I].Post.Active && A[I].JumpPassAge<0;
    if (!High && !CanJumpPass(I)) return false;
    const int J=CommandReceiver(I,C);
    if (!IsTeammate(I,J) || !CanReceive(J)) return false;
    auto& P=A[I];
    const bool Dunk=Phase==EPlay::Dunk;
    const float Lift=FMath::Max(0.f,Height(I));
    const float Gravity=AlleyRules.GravityMps2;
    float Land=.5f;
    if (Dunk && Lift>0)
    {
        // A player already descending should not jump again on cancel.
        const auto* Track=DunkTrack();
        const double Peak=Track ? Track->Apex : Duration*.5;
        if (Elapsed>=Peak)
            Land=FMath::Clamp(FMath::Sqrt(2.f*Lift/Gravity),JumpPassReleaseS(),Land);
    }

    P.Cancel();
    P.JumpPassHigh=HighOutlet=High;
    P.JumpPassAge=0;
    P.JumpPassLift=Lift;
    P.JumpPassLandS=Land;
    P.JumpPassFacing=P.Face;
    P.JumpPassDir=(Lead(A[J])-P.P).GetSafeNormal();
    const double Side=P.Face^P.JumpPassDir;
    P.JumpPassLeft=FMath::Abs(Side)<T.InputMin ? P.StrongLeft : Side<0;
    P.Throw.GearPass=Gear && High;
    P.Throw.Left=P.Throw.Span=JumpPassReleaseS();
    P.Lock=Land;
    P.Pose="Pass_Chest";
    P.PoseTime=JumpPassClipS();
    P.Velocity={};
    P.Finish=EFinish::Jumper;
    P.FinishClip=NAME_None;
    P.Exposed=0;
    if (Dunk) ClearGlass();
    DunkActor=DunkIndex=INDEX_NONE;
    Made=Scoop=Fading=Oop=OopFinish=false;
    Points=0;
    Attempt=Elapsed=0;
    Duration=JumpPassReleaseS();
    Phase=EPlay::Carry;
    PassReceiver=J;
    HoopsAI::AcceptPass(*this,I,C);
    if (Harness || FParse::Param(FCommandLine::Get(),TEXT("FullMatchProof")))
        COURT_REPORT(TEXT("JUMP PASS id=%d live=%.3f actor=%d target=%d dunk=%d lift=%.3f"),
            Id,Live,I,J,int(Dunk),Lift);
    return true;
}

void FMatch::AdvanceJumpPass(float& Dt)
{
    // Recovery belongs to the passer even after a catch or interception.
    const float Slice=Dt;
    for (int I:Players())
    {
        auto& P=A[I];
        if (P.JumpPassAge<0) continue;
        const bool Winding=P.Throw.Left>0 && Phase==EPlay::Carry && I==Owner;
        if (P.Down || P.Stun || (P.Throw.Left>0 && !Winding) ||
            (P.JumpPassAge<JumpPassReleaseS()-UE_SMALL_NUMBER && !Winding))
        {
            P.JumpPassAge=-1;
            P.Throw={};
            continue;
        }
        P.JumpPassAge+=Slice;
        if (Winding)
        {
            const float Left=P.Throw.Left;
            P.Throw.Left=FMath::Max(0.f,Left-Slice);
            P.JumpPassDir=(Lead(A[PassReceiver])-P.P).GetSafeNormal();
            const V2 FacingAtStart=P.JumpPassFacing;
            const double Angle=FMath::RadiansToDegrees(FMath::Atan2(FacingAtStart^P.JumpPassDir,FacingAtStart|P.JumpPassDir));
            const double Cap=PassFacing.WrapDeg;
            P.Face=FacingAtStart.GetRotated(FMath::Clamp(Angle,-Cap,Cap)*(1-P.Throw.Left/P.Throw.Span));
            const float At=FMath::Min(P.JumpPassAge,JumpPassReleaseS());
            JumpReleaseLift=P.JumpPassHeight(At,AlleyRules.GravityMps2);
            Ball=P.P;
            Z=T.PassHeight+JumpReleaseLift+(HighOutlet ? FPassRelease::OverheadLift*At/JumpPassReleaseS() : 0.f);
            // Only the remainder after the clip marker belongs to PassFlight.
            Dt=FMath::Max(0.f,Slice-Left);
            if (P.Throw.Left<=UE_SMALL_NUMBER)
            {
                BeginPass(I,HighOutlet,{},PassReceiver,HighOutlet,true);
                P.Throw={};
            }
        }
        if (P.JumpPassAge>=JumpPassClipS()-UE_SMALL_NUMBER) P.JumpPassAge=-1;
    }
}

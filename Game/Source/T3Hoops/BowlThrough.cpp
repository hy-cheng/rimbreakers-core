#include "BowlThrough.h"
#include "Match.h"
#include "CourtReport.h"
#include "Misc/ConfigCacheIni.h"

void FBowlRules::Load()
{
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckM"),CheckM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckReleaseM"),CheckReleaseM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckViewDeg"),CheckViewDeg,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckSetS"),CheckSetS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckChance"),CheckChance,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckMinS"),CheckMinS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckMaxS"),CheckMaxS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckRestMinS"),CheckRestMinS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckRestMaxS"),CheckRestMaxS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckInS"),CheckInS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckOutS"),CheckOutS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckPlantS"),CheckPlantS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamContactS"),JamContactS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamEndS"),JamEndS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JoltEndS"),JoltEndS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("LateReachEndS"),LateReachEndS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamRangeM"),JamRangeM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamPathDot"),JamPathDot,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamSpeedScale"),JamSpeedScale,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamSlowS"),JamSlowS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamMinDeg"),JamMinDeg,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamMaxDeg"),JamMaxDeg,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamRecoveryS"),JamRecoveryS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamCost"),JamCost,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamRestS"),JamRestS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamCutMps"),JamCutMps,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamRimDot"),JamRimDot,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamSideDot"),JamSideDot,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckHipM"),CheckHipM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CheckOffsetM"),CheckOffsetM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamChestM"),JamChestM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamSpreadM"),JamSpreadM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("JamLeanDeg"),JamLeanDeg,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("BowlPowerGap"),BowlPowerGap,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("BowlClosingMps"),BowlClosingMps,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("DriveBase"),DriveBase,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("DriveSlope"),DriveSlope,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("DriveSlopeTrio"),DriveSlopeTrio,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("DrivePace"),DrivePace,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("MoveBonus"),MoveBonus,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("RecoverBonus"),RecoverBonus,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("LockChance"),LockChance,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("MinClosingMps"),MinClosingMps,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FullSpeedMps"),FullSpeedMps,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("SpeedWeight"),SpeedWeight,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("PowerPerPoint"),PowerPerPoint,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("TurboScale"),TurboScale,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("MinStumbleS"),MinStumbleS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("MaxStumbleS"),MaxStumbleS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("MinKeep"),MinKeep,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("MaxKeep"),MaxKeep,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("SlowS"),SlowS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("WeakStumbleS"),WeakStumbleS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("WeakKeep"),WeakKeep,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("SideTravelM"),SideTravelM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("PushS"),PushS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("ScreenPower"),ScreenPower,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("ScreenGuard"),ScreenGuard,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("ScreenDefensePower"),ScreenDefensePower,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("HardCost"),HardCost,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FightCost"),FightCost,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("HardBonus"),HardBonus,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FightBonus"),FightBonus,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("Awareness"),Awareness,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("ScreenViewDeg"),ScreenViewDeg,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CallRangeM"),CallRangeM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("EscapeEdge"),EscapeEdge,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FlatEdge"),FlatEdge,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("PeakEdge"),PeakEdge,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CaughtMinS"),CaughtMinS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("CaughtMaxS"),CaughtMaxS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FlatMinS"),FlatMinS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FlatMaxS"),FlatMaxS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("SlipS"),SlipS,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("ScreenClearM"),ScreenClearM,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("FallFraction"),FallFraction,GGameIni);
    GConfig->GetFloat(TEXT("Contact"),TEXT("RiseFraction"),RiseFraction,GGameIni);
}

float FMatch::DriveChance(int I,int J) const
{
    const auto& R=BowlRules;
    const auto& P=A[I];
    const auto& Q=A[J];
    // A late closeout cannot retroactively lock down a drive already underway.
    const bool Approach=Q.Bowl.Driver==I && Q.Bowl.DriveId==Id;
    if (IsLockedDown(J) && !Q.GuardState.Closing && (!Approach || Q.Bowl.Locked)) return R.LockChance*FMath::Clamp(1.f+R.DriveSlope*(Data[I].Handle-Data[J].Steal),0.f,2.f);
    const bool Move=P.CrossAge || P.Extra || ThreatState.Move==TripleThreat::EMove::BlowBy;
    const bool Recover=Approach ? Q.Bowl.Recovering :
        Q.Retreat || Q.GuardState.MovingCloseout(Q.Velocity.Size(),T.PlantSpeed) ||
        Q.Velocity.Size()>DefenseRules.SetSpeedMps || !Facing(Q,P.P);
    // Preserve the matched +/-10 curve. Ease into the elite slope beyond
    // that band, keeping the advantage continuous at both shoulders.
    const float Gap=Data[I].Handle-Data[J].Steal;
    const float Beyond=FMath::Max(0.f,FMath::Abs(Gap)-10.f);
    const float Ease=Beyond*FMath::SmoothStep(0.f,10.f,Beyond);
    const float Edge=Gap*R.DriveSlope+FMath::Sign(Gap)*Ease*(R.DriveSlopeTrio-R.DriveSlope);
    return FMath::Clamp(R.DriveBase+Edge
        +R.DrivePace*(Data[I].Pace-Data[J].Pace)+(Move && !P.Repeat ? R.MoveBonus : 0.f)
        +(Recover ? R.RecoverBonus : 0.f),0.f,1.f);
}

bool FMatch::ResolveDrive(int I,int J,V2 Dir,float SpeedMps)
{
    auto& P=A[I];
    auto& Q=A[J];
    auto& B=Q.Bowl;
    const bool Carry=I==Owner && Phase==EPlay::Carry && !P.Committed && !P.Lay &&
        !P.Hold && !P.Post.Active && !P.Throw.Left;
    if (Carry && B.Resolved) return false;
    // Starting a layup isn't a power move. Keep the grounded sweep and
    // allow the defender to challenge the release instead of stunning them.
    if (TeamSize==3 && I==Owner && P.Lay && !Ultimate && !P.Post.Drop)
    {
        if (P.Bowl.SlowLeft<=0)
        {
            P.Bowl.Keep=BowlRules.WeakKeep;
            P.Bowl.SlowLeft=BowlRules.SlowS;
            P.Bowl.CarryMps=FMath::Max(double(SpeedMps),P.Velocity.Size())*P.Bowl.Keep;
        }
        return false;
    }
    // Observe resolved carrier impacts before the collision cancels stance and
    // velocity. Probes, cutters and the launch of a finish are not dribbles.
    if (Harness && Audit.Tracking && Carry)
        COURT_REPORT(TEXT("AI IMPACT id=%d live=%.3f actor=%d guard=%d speed=%.3f stance=%d facing=%d slow=%d contained=%d cross=%d"),
            Id,Live,I,J,Q.Velocity.Size(),Q.Stance>0,Facing(Q,P.P),Q.Velocity.Size()<=DefenseRules.SetSpeedMps,
            IsContained(I),P.CrossAge>0 || P.Extra>0);
    const auto& R=BowlRules;
    // A square guard owns the chest line even when the handler is too
    // fast for slow-dribble containment. A cut past the hip stays live.
    const V2 Contact=(Q.P-P.P).GetSafeNormal();
    const bool Square=Carry && TeamSize==3 && !P.CrossAge && !P.Extra &&
        ThreatState.Move!=TripleThreat::EMove::BlowBy && Q.Free() && !Q.Broken &&
        Q.Stance>=2.f/60 && (Q.Face|Contact)<-.8 && (Dir|Contact)>.65 &&
        (Contact|(Rim(Team)-P.P).GetSafeNormal())>.7;
    if (!Carry || (!Square && Data[I].Power-Data[J].Power>=R.BowlPowerGap && SpeedMps>=R.BowlClosingMps &&
        !IsLockedDown(J)))
    {
        BowlThrough(I,J,Dir,SpeedMps);
        return true;
    }
    B.Resolved=true;
    FRandomStream Roll(HashCombineFast(HashCombineFast(Audit.Seed,Id),HashCombineFast(J,++B.Drives)));
    const float ShoulderRoll=Roll.FRand();
    if (!Square && ShoulderRoll<DriveChance(I,J))
    {
        // Turn around the near shoulder at the incoming speed, never through the body.
        B.Shoulder=(Dir^(P.P-Q.P))<0 ? -1.f : 1.f;
        SetBite(J,V2(Dir.Y,-Dir.X)*B.Shoulder,false,false);
        P.GuardState.Reaction={};
    }
    else
    {
        Q.GuardState.SealLeft=DefenseRules.SealS;
        P.Velocity={};
        P.GuardState.Reaction={};
        ProtectContact(I,J,Dir);
    }
    return false;
}

void FMatch::BowlThrough(int I,int J,V2 Dir,float SpeedMps)
{
    auto& P=A[I];
    auto& Q=A[J];
    const auto& R=BowlRules;
    const bool Weak=I==Owner && ((P.Post.Active && !P.Post.Drop) ||
        (SpeedMps<=DefenseRules.SetSpeedMps && IsContained(I)));
    const float Strength=FMath::Clamp(R.SpeedWeight*SpeedMps/FMath::Max(UE_SMALL_NUMBER,R.FullSpeedMps)
        +R.PowerPerPoint*(Data[I].Power-Data[J].Power),0.f,1.f);
    const float Span=FMath::Lerp(R.MinStumbleS,R.MaxStumbleS,Strength)*(P.Sprinting ? R.TurboScale : 1.f);
    const float Keep=FMath::Lerp(R.MinKeep,R.MaxKeep,Strength);
    P.Bowl.Keep=FMath::Min(Keep,Weak ? R.WeakKeep : R.MaxKeep);
    P.Bowl.SlowLeft=R.SlowS;
    P.Bowl.CarryMps=FMath::Max(double(SpeedMps),P.Velocity.Size())*P.Bowl.Keep;
    P.Velocity*=P.Bowl.Keep;
    P.GuardState.Reaction={};
    Q.Cancel();
    // Forced travel owns the body now. Do not keep showing a help run
    // through the stumble while the delayed court still sees the closeout.
    if (Q.Route == ERoute::Help) Q.Route = ERoute::Recover;
    Q.Stance=Q.Whiff=Q.PoseTime=0;
    Q.Brace=Q.Sealed=Q.Broken=Q.Sprinting=false;
    Q.Pose=NAME_None;
    Q.Velocity={};
    Q.Lock=Q.Stun=Q.Bowl.StumbleSpan=FMath::Clamp(Span,R.MinStumbleS,Weak ? R.WeakStumbleS : R.MaxStumbleS);
    Q.Bowl.BowledBy=I;
    Q.Bowl.PostPush=false;
    Q.Bowl.PushLeft=R.PushS;
    V2 Side(-Dir.Y,Dir.X);
    if (((Q.P-P.P)|Side)<0) Side=-Side;
    // At a boundary send the defender back onto the court.
    V2 Travel=Side*R.SideTravelM;
    if ((Bound(Q.P+Travel)-Q.P).SizeSquared()<(Bound(Q.P-Travel)-Q.P).SizeSquared())
        Travel=-Travel;
    Q.Bowl.Travel=Travel;
    Q.Face=-Dir;
}

void FMatch::BowlStep(int I,float Dt)
{
    auto& B=A[I].Bowl;
    if (B.PushLeft<=0) return;
    const float Before=B.PushLeft;
    B.PushLeft=FMath::Max(0.f,Before-Dt);
    const float Portion=(FMath::Square(Before)-FMath::Square(B.PushLeft))/FMath::Square(BowlRules.PushS);
    const V2 Delta=B.Travel*Portion;
    if (B.PostPush)
    {
        // A rotating helper may enter the lane after the shove was accepted.
        for (int J:Players())
            if (J!=I && J!=B.BowledBy && ((A[J].P-A[I].P)|Delta)>0 &&
                V2::Distance(A[I].P+Delta,A[J].P)<T.Body)
            {
                B.PushLeft=0;
                return;
            }
    }
    MoveBy(I,Delta,Delta.Size());
}

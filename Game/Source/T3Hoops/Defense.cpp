#include "Defense.h"
#include "StickCurve.h"
#include "PressureSlow.h"
#include "CourtReport.h"
#include "DriveSpace.h"
#include "Match.h"
#include "GuardFootwork.inl"
#include "Misc/ConfigCacheIni.h"

void FLockdownRules::Load()
{
    const TCHAR* Section=TEXT("Lockdown");
    GConfig->GetFloat(Section,TEXT("LockSpotM"),LockSpotM,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockSpeedScale"),LockSpeedScale,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockAccelScale"),LockAccelScale,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockFollowM"),LockFollowM,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockFineTune"),LockFineTune,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockBaseChance"),LockBaseChance,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockReserveS"),LockReserveS,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockBankS"),LockBankS,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockExposedBonus"),LockExposedBonus,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockThreatBonus"),LockThreatBonus,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockLateBonus"),LockLateBonus,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockHotBonus"),LockHotBonus,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockLateS"),LockLateS,GGameIni);
    GConfig->GetFloat(Section,TEXT("LockThreatRating"),LockThreatRating,GGameIni);
    GConfig->GetFloat(Section,TEXT("StickRangeM"),StickRangeM,GGameIni);
    GConfig->GetFloat(Section,TEXT("StickGuard"),StickGuard,GGameIni);
    GConfig->GetFloat(Section,TEXT("StickPace"),StickPace,GGameIni);
    GConfig->GetFloat(Section,TEXT("StickCap"),StickCap,GGameIni);
    GConfig->GetFloat(Section,TEXT("FollowGain"),FollowGain,GGameIni);
    GConfig->GetFloat(Section,TEXT("BaselineHelp"),BaselineHelp,GGameIni);
    GConfig->GetFloat(Section,TEXT("SealCapMps"),SealCapMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("SwingCapMps"),SwingCapMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("TurnCapMps"),TurnCapMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("SealS"),SealS,GGameIni);
    GConfig->GetFloat(Section,TEXT("SwingS"),SwingS,GGameIni);
    GConfig->GetFloat(Section,TEXT("StopRangeM"),StopRangeM,GGameIni);
    GConfig->GetFloat(Section,TEXT("StopLaneM"),StopLaneM,GGameIni);
    GConfig->GetFloat(Section,TEXT("StopSpeedMps"),StopSpeedMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("ProtectM"),ProtectM,GGameIni);
    GConfig->GetFloat(Section,TEXT("RetreatM"),RetreatM,GGameIni);
    GConfig->GetFloat(Section,TEXT("RedirectM"),RedirectM,GGameIni);
    GConfig->GetFloat(Section,TEXT("RedirectLaneM"),RedirectLaneM,GGameIni);
    GConfig->GetFloat(Section,TEXT("ExitStick"),ExitStick,GGameIni);
    GConfig->GetFloat(Section,TEXT("MinStick"),MinStick,GGameIni);
    GConfig->GetFloat(Section,TEXT("SpinPlantCW"),SpinPlantCW,GGameIni);
    GConfig->GetFloat(Section,TEXT("SpinPlantCCW"),SpinPlantCCW,GGameIni);
    GConfig->GetFloat(Section,TEXT("SpinHz"),SpinHz,GGameIni);
    GConfig->GetFloat(Section,TEXT("ScoringRangeM"),ScoringRangeM,GGameIni);
    GConfig->GetFloat(Section,TEXT("PoorShooterBelow"),PoorShooterBelow,GGameIni);
    TArray<FString> Drivers;
    GConfig->GetArray(Section,TEXT("ScoutedDriver"),Drivers,GGameIni);
    ScoutedDrivers.Reset();
    for (const FString& Id:Drivers) ScoutedDrivers.Add(FName(*Id));
    GConfig->GetFloat(Section,TEXT("ExitM"),ExitM,GGameIni);
    GConfig->GetFloat(Section,TEXT("EngageM"),EngageM,GGameIni);
    GConfig->GetFloat(Section,TEXT("SpotM"),SpotM,GGameIni);
    float ReachMarginM=.27f;
    GConfig->GetFloat(Section,TEXT("ReachMarginM"),ReachMarginM,GGameIni);
    EnterM=SpotM+FMath::Max(0.f,ReachMarginM);
    GConfig->GetFloat(Section,TEXT("LaneM"),LaneM,GGameIni);
    GConfig->GetFloat(Section,TEXT("SetSpeedMps"),SetSpeedMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("ShadeM"),ShadeM,GGameIni);
    GConfig->GetFloat(Section,TEXT("DropM"),DropM,GGameIni);
    GConfig->GetFloat(Section,TEXT("ReleaseDot"),ReleaseDot,GGameIni);
    GConfig->GetFloat(Section,TEXT("AssistM"),AssistM,GGameIni);
    GConfig->GetFloat(Section,TEXT("ShowM"),ShowM,GGameIni);
    GConfig->GetFloat(Section,TEXT("Redirect"),Redirect,GGameIni);
    GConfig->GetFloat(Section,TEXT("Brake"),Brake,GGameIni);
    GConfig->GetFloat(Section,TEXT("DrainPerS"),DrainPerS,GGameIni);
    GConfig->GetFloat(Section,TEXT("CloseoutCost"),CloseoutCost,GGameIni);
    GConfig->GetFloat(Section,TEXT("BlowByCost"),BlowByCost,GGameIni);
    GConfig->GetFloat(Section,TEXT("BurstM"),BurstM,GGameIni);
    GConfig->GetFloat(Section,TEXT("BurstS"),BurstS,GGameIni);
    GConfig->GetFloat(Section,TEXT("FumbleScale"),FumbleScale,GGameIni);
    GConfig->GetFloat(Section,TEXT("PokeScale"),PokeScale,GGameIni);
    GConfig->GetFloat(Section,TEXT("SmotherPct"),SmotherPct,GGameIni);
    GConfig->GetFloat(Section,TEXT("MotionMps"),MotionMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("CloseBrakeM"),CloseBrakeM,GGameIni);
    GConfig->GetFloat(Section,TEXT("CloseArrivalM"),CloseArrivalM,GGameIni);
    GConfig->GetFloat(Section,TEXT("ShuffleLimit"),ShuffleLimit,GGameIni);
    GConfig->GetFloat(Section,TEXT("ShuffleCapMps"),ShuffleCapMps,GGameIni);
    GConfig->GetFloat(Section,TEXT("RunGapM"),RunGapM,GGameIni);
    GConfig->GetFloat(Section,TEXT("RunLagM"),RunLagM,GGameIni);
    GConfig->GetFloat(Section,TEXT("ResetLagM"),ResetLagM,GGameIni);
    auto Clip=[&](const TCHAR* Key,FName& Value)
    {
        FString Name;
        if (GConfig->GetString(Section,Key,Name,GGameIni)) Value=FName(*Name);
    };
    Clip(TEXT("Cutoff_Decel_L"),Cutoff_Decel_L);
    Clip(TEXT("RetreatDribble_L"),RetreatDribble_L);
    Clip(TEXT("Redirect_R_Probe"),Redirect_R_Probe);
    Clip(TEXT("Redirect_L_Drive"),Redirect_L_Drive);
    Clip(TEXT("Def_Stance_Idle"),Def_Stance_Idle);
    Clip(TEXT("Def_Shuffle_L"),Def_Shuffle_L);
    Clip(TEXT("Def_Shuffle_R"),Def_Shuffle_R);
    Clip(TEXT("Def_Seal_L"),Def_Seal_L);
    Clip(TEXT("Def_Seal_R"),Def_Seal_R);
    Clip(TEXT("Def_Swing_L"),Def_Swing_L);
    Clip(TEXT("Def_Swing_R"),Def_Swing_R);
    Clip(TEXT("Def_Closeout"),Def_Closeout);
    Clip(TEXT("Def_AngleShow_L"),Def_AngleShow_L);
    Clip(TEXT("Def_AngleShow_R"),Def_AngleShow_R);
    Clip(TEXT("Def_DropStep"),Def_DropStep);
    Clip(TEXT("Def_Retreat"),Def_Retreat);
    Clip(TEXT("Cutoff_Decel"),Cutoff_Decel);
    Clip(TEXT("BallProtect_L"),BallProtect_L);
    Clip(TEXT("BallProtect_R"),BallProtect_R);
    Clip(TEXT("RetreatDribble"),RetreatDribble);
    Clip(TEXT("Redirect_L"),Redirect_L);
    Clip(TEXT("Redirect_R"),Redirect_R);
}

namespace
{
bool GuardReady(const FHooper& P)
{
    return P.Fuel>0 && !P.Down && !P.Air && !P.Lock && !P.Broken && !P.Stun && !P.Whiff &&
        !P.Landing && !P.Fallen && !P.Wind && !P.Step && !P.Sealed && P.Bite.Clip.IsNone();
}
}

V2 FLockdownRules::LimitSlide(V2 Face,V2 Velocity,bool Paid) const
{
    const V2 Right=V2(-Face.Y,Face.X).GetSafeNormal();
    const double Lateral=Velocity|Right;
    const double Limit=ShuffleCapMps*(Paid ? LockSpeedScale : 1.f);
    const double Backward=Velocity|Face;
    return Velocity+Right*(FMath::Clamp(Lateral,-Limit,Limit)-Lateral)
        +Face*FMath::Max(0.,-TurnCapMps-Backward);
}

int FMatch::ContainingDefender(int H) const
{
    if (H<0 || H>=PlayerCount() || H!=Owner || Phase!=EPlay::Carry) return -1;
    const auto& P=A[H];
    const auto& R=DefenseRules;
    if (P.GuardState.Burst && (P.CrossAge || P.Extra)) return -1;
    const V2 In=(Rim(Team)-P.P).GetSafeNormal();
    const FName Take=P.GuardState.Reaction.Clip;
    const bool Slow=P.Velocity.Size()<=R.SetSpeedMps || (!Take.IsNone() &&
        (Take==R.Cutoff_Decel || Take==R.Cutoff_Decel_L || Take==R.BallProtect_L || Take==R.BallProtect_R)) ||
        (P.PoseTime && (P.Pose==R.Cutoff_Decel || P.Pose==R.BallProtect_L || P.Pose==R.BallProtect_R));
    for (int D : RivalOrder(H))
    {
        const auto& Q=A[D];
        const V2 Gap=Q.P-P.P;
        const bool Held=HeldHandler==H && HeldDefender==D;
        if (Q.GuardState.RunTarget<0 && CanSprint(D) && GuardReady(Q) && Q.Stance && Facing(Q,P.P) && (Gap|In)>0 &&
            FMath::Abs(Gap^In)<=R.LaneM && Gap.Size()<=(Held ? R.ExitM : R.EnterM) &&
            (Held || Slow)) return D;
    }
    return -1;
}

bool FMatch::IsLockedDown(int D) const
{
    return D>=0 && D<PlayerCount() && Phase==EPlay::Carry && A[D].GuardState.RunTarget<0 && A[D].GuardState.Handler==Owner &&
        CanSprint(D) && GuardReady(A[D]) && V2::Distance(A[D].P,A[Owner].P)<=DefenseRules.EngageM;
}

V2 FMatch::AngleDirection(int H) const
{
    const V2 At=A[H].P, In=(Rim(TeamOf(H))-At).GetSafeNormal();
    const V2 Edge=T.Width*.5-FMath::Abs(At.Y)<=T.Length*.5-FMath::Abs(At.X) ?
        V2(0,At.Y<0 ? -1 : 1) : V2(At.X<0 ? -1 : 1,0);
    // Project onto the tangent so even the near baseline never funnels into the rim.
    const V2 Side(-In.Y,In.X);
    if (FMath::IsNearlyZero(Side|Edge)) return At.Y<0 ? -Side : Side;
    return (Side|Edge)<0 ? -Side : Side;
}

V2 FMatch::LockdownSpot(int D,V2 Stick) const
{
    const auto& R=DefenseRules;
    const V2 At=A[Owner].P, In=(Rim(Team)-At).GetSafeNormal(), Side(-In.Y,In.X);
    const double Drop=FMath::Max(0.,Stick|(A[D].P-At).GetSafeNormal());
    const double Depth=IsLockedDown(D) ? R.LockSpotM : R.SpotM;
    return Bound(At+In*(Depth+Drop*R.DropM)-AngleDirection(Owner)*R.ShowM+Side*((Stick|Side)*R.ShadeM));
}

void FMatch::AssistLockdown(int D,FCommands& C,bool HumanInput)
{
    auto& P=A[D];
    auto& G=P.GuardState;
    const auto& R=DefenseRules;
    G.Assisting=false;
    if (Phase!=EPlay::Carry || TeamOf(D)==Team) G.SealLeft=G.SwingLeft=0;
    if (Phase!=EPlay::Carry || TeamOf(D)==Team) { G.RunTarget=-1; return; }
    const auto& H=A[Owner];
    const bool Escape=H.GuardState.Burst && (H.CrossAge || H.Extra) &&
        H.TargetMark==D && Data[Owner].Handle>Data[D].Steal && !H.Read.Resolved;
    if (Escape || (P.Bowl.ScreenId==Id && P.Bowl.ScreenLeft>0) || P.Broken || !P.Bite.Clip.IsNone())
    {
        if (G.Handler>=0) OnLockdownEnded.Broadcast(G.Handler,D);
        G.Handler=G.RunTarget=-1;
        G.SealLeft=G.SwingLeft=0;
        return;
    }
    const V2 Offset=P.P-A[Owner].P;
    const double Gap=Offset.Size();
    const bool Away=(C.Move|Offset.GetSafeNormal())>=R.ReleaseDot;
    const V2 In=(Rim(Team)-A[Owner].P).GetSafeNormal();
    const bool Passed=(Offset|In)<=0;
    const V2 Outside=AngleDirection(Owner);
    const double Lateral=H.Velocity|Outside;
    const double Help=Lateral>R.MotionMps ? R.BaselineHelp : 1.;
    const double Lead=Help*R.FollowGain*Lateral/Speed(D);
    const bool Pursuing=G.RunTarget==Owner;
    // Keep normal manual movement while recovering. Neither a closeout nor
    // passive containment may spend the first few ticks of the refill.
    if (!CanSprint(D))
    {
        if (G.Handler>=0) OnLockdownEnded.Broadcast(G.Handler,D);
        G.Handler=G.RunTarget=-1;
        G.Exhausted=false;
        C.Turbo=false;
        return;
    }
    // The stance itself can drain Turbo through containment. Save a fresh
    // closeout on routine possessions, but protect a drive or a late shot.
    if (!HumanInput && TeamSize==3 && !P.Hot && !C.Jump && !C.Reach &&
        (C.Stance || P.Mark==Owner || H.Mark==D) && Gap<=R.EngageM)
    {
        const bool Danger=Gap<=R.EnterM && (C.Palm || (Rim(Team)-H.P).Size()<=DunkLimits.RimAttackM);
        const bool FinalStop=Danger && (Time<=T.Possession);
        const float Reserve=TurboCapacity(D)*(Danger || Clock<=2.f ? .08f : .20f);
        const bool Holding=G.Handler==Owner || Pursuing || (HeldDefender==D && HeldHandler==Owner);
        const float Start=Holding ? 0.f : R.DrainPerS*(Danger ? R.LockReserveS : R.LockBankS) +
            (Gap>R.EnterM ? R.CloseoutCost : 0.f);
        if (!FinalStop && P.Fuel<Reserve+Start)
        {
            if (G.Handler>=0) OnLockdownEnded.Broadcast(G.Handler,D);
            G.Handler=G.RunTarget=-1;
            G.Exhausted=false;
            if (C.Stance && C.Turbo)
                C.Move=((LockdownSpot(D)-P.P)/R.AssistM).GetClampedToMaxSize(1);
            C.Stance=C.Turbo=false;
            return;
        }
    }
    const bool Wants=C.Turbo && (HumanInput || C.Stance) && !Away && Gap<=R.EngageM;
    const bool Manual=C.Stance && !C.Turbo && P.Mark==Owner && !Away && Gap<=R.EngageM;
    const V2 Spot=LockdownSpot(D);
    const double Lag=FMath::Abs((Spot-P.P)^In);
    const bool Set=!Passed && Gap<=R.EnterM && Lag<=R.ResetLagM &&
        FMath::Abs(Offset^In)<=R.LaneM && P.Velocity.Size()<=R.ShuffleCapMps;
    // Compare to the unshaded lane so reversing the stick alone never forces a sprint.
    // RT owns the approach immediately. Only a lost hip after the closeout
    // needs pursuit. A deliberate drop still exits the lock.
    const bool Approach=Wants && !Pursuing && (G.Handler!=Owner || (G.Closing && !Passed));
    const double SlideCap=R.ShuffleCapMps*(Wants ? R.LockSpeedScale : 1.f);
    const bool NeedsRun=Pursuing ? !Set : !Approach && (Passed || Gap>R.RunGapM ||
        (Lag>R.RunLagM && Lag*Speed(D)>SlideCap*R.AssistM));
    if ((Wants || Manual) && NeedsRun && GuardReady(P) && !G.Exhausted)
    {
        if (!Pursuing && Gap>R.RunGapM && Wants) Spend(D,R.CloseoutCost);
        if (G.Handler>=0) OnLockdownEnded.Broadcast(G.Handler,D);
        G.Handler=-1;
        G.RunTarget=P.Fuel>0 ? Owner : -1;
        G.Exhausted=P.Fuel<=0;
        G.ChaseAge=-1;
        P.Brace=C.Stance=false;
        P.Plant=P.Stance=0;
        C.Move=((Spot-P.P)/R.CloseBrakeM).GetClampedToMaxSize(1);
        C.Analog=false; // steered, not the stick: no stick curve
        if (Harness && !Pursuing) UE_LOG(LogTemp,Display,TEXT("GUARD RUN h=%d d=%d live=%.3f gap=%.2f"),Owner,D,Live,Gap);
        return;
    }
    G.RunTarget=-1;
    if (!Wants) G.Exhausted=false;
    if (Away && C.Turbo) C.Stance=false;
    if (!Wants || !GuardReady(P) || G.Exhausted)
    {
        if (G.Handler>=0)
        {
            OnLockdownEnded.Broadcast(G.Handler,D);
            G.Handler=-1;
        }
        // An unpaid stance can spend the first fraction of every refill on
        // containment, restarting the regen delay forever. Track upright with
        // the planned stick until a new press is affordable. No free seal.
        if (!HumanInput && !C.Turbo && !C.Reach && !C.Jump && P.Mark==Owner &&
            !Passed && Gap<=R.EnterM && P.Fuel<R.DrainPerS*R.LockReserveS)
        {
            C.Stance=false;
            return;
        }
        // Add only a lateral command. Never overwrite deliberate human movement.
        if (!Wants && !C.Turbo && !Passed && GuardReady(P) && Gap<=R.StickRangeM &&
            (P.Mark==Owner || H.Mark==D) && !G.Recovering && G.ChaseAge<0 &&
            (C.Move|Offset)<=0 && Facing(P,H.P))
        {
            const V2 ManualMove=C.Analog ? FStickCurve::Get().Shape(C.Move) : C.Move;
            const double Max=FMath::Clamp(Data[D].Steal*R.StickGuard+Data[D].Pace*R.StickPace,0.f,R.StickCap);
            const double Error=((Spot-P.P)|Outside)/R.AssistM;
            // Help only with the unmet part of the slide. Do not stack a full
            // correction on top of a stick already matching the handler.
            const double Add=FMath::Clamp(Error*Help+Lead-(ManualMove|Outside),-Max,Max);
            if ((C.Move|Outside)*Add>=0 && !FMath::IsNearlyZero(Add))
            {
                const double Budget=FMath::Max(0.,1.-ManualMove.Size());
                C.Analog=false;
                C.Move=ManualMove+Outside*(FMath::Clamp(Add,-Budget,Budget)*PassivePressureScale(*this));
                G.Assisting=Budget>0;
                if (G.Assisting) C.Stance=true;
            }
        }
        if (Wants && (G.Exhausted || P.Fuel<=0))
        {
            C.Turbo=C.Stance=false;
            C.Move=((LockdownSpot(D)-P.P+(Rim(Team)-A[Owner].P).GetSafeNormal()*
                (T.Defense.CushionM-R.SpotM))/R.AssistM).GetClampedToMaxSize(1);
            C.Analog=false;
        }
        return;
    }
    if (G.Handler!=Owner)
    {
        if (G.Handler>=0) OnLockdownEnded.Broadcast(G.Handler,D);
        G.Closing=Gap>R.EnterM;
        if (G.Closing && !Pursuing && P.Fuel>R.CloseoutCost) Spend(D,R.CloseoutCost);
        if (P.Fuel<=0)
        {
            G.Handler=-1;
            G.Exhausted=true;
            C.Turbo=C.Stance=false;
            return;
        }
        G.Handler=Owner;
        OnLockdownStarted.Broadcast(Owner,D);
        if (Harness && Audit.Tracking) COURT_REPORT(TEXT("LOCKDOWN h=%d d=%d live=%.3f gap=%.2f id=%d human=%d"),Owner,D,Live,Gap,Id,HumanInput);
    }
    const V2 ToSpot=LockdownSpot(D,C.Move*R.LockFineTune)-P.P;
    G.CloseRemaining=ToSpot.Size();
    G.Closing=G.Closing && G.CloseRemaining>R.CloseArrivalM;
    G.ChaseAge=-1;
    // MovementLook turns the chest toward the handler at the normal rate.
    G.Shade=P.Face^C.Move;
    const double Mirror=R.FollowGain*Lateral/(Speed(D)*R.LockSpeedScale);
    V2 Aim=ToSpot;
    if (!HumanInput)
    {
        // Pay the closing speed relative to the mark. A matched stride
        // needs no braking, a hard close needs room to reach the spot.
        const V2 Direction=ToSpot.GetSafeNormal();
        const double Closing=(P.Velocity-H.Velocity)|Direction;
        Aim-=Direction*FMath::Min(ToSpot.Size(),StopDistance(D,Closing));
    }
    C.Move=(Aim/(G.Closing ? R.CloseBrakeM : R.LockFollowM)+Outside*Mirror).GetClampedToMaxSize(1);
    C.Analog=false;
    C.Stance=true;
    C.Turbo=false;
}

void FMatch::RefreshDefense(float Dt)
{
    for (int I=0;I<PlayerCount();++I)
        if (Phase!=EPlay::Carry || Owner!=I || !A[I].Free())
            A[I].GuardState.Reaction={};
    int D=ContainingDefender(Owner);
    if (D>=0 && Dt>0)
    {
        Spend(D,Dt*DefenseRules.DrainPerS);
        if (A[D].Fuel<=0)
        {
            A[D].GuardState.Exhausted=true;
            A[D].Stance=0;
            A[D].Brace=false;
            D=-1;
        }
    }
    if (D!=HeldDefender || Owner!=HeldHandler)
    {
        if (HeldDefender>=0) OnContainmentEnded.Broadcast(HeldHandler,HeldDefender);
        HeldDefender=D;
        HeldHandler=D>=0 ? Owner : -1;
        if (D>=0)
        {
            OnContainmentStarted.Broadcast(Owner,D);
            if (Harness) UE_LOG(LogTemp,Display,TEXT("CONTAIN h=%d d=%d live=%.3f"),Owner,D,Live);
        }
    }
    for (int I=0;I<PlayerCount();++I)
    {
        auto& G=A[I].GuardState;
        auto& P=A[I];
        if (Phase!=EPlay::Carry || TeamOf(I)==Team || G.RunTarget!=Owner || !CanSprint(I) || !GuardReady(P)) G.RunTarget=-1;
        if (Phase!=EPlay::Carry || TeamOf(I)==Team) { G.ChaseAge=-1; G.Recovering=false; }
        else if (!P.Bite.Clip.IsNone())
        {
            G.Recovering=true;
            G.ChaseAge=-1;
        }
        else if (G.Recovering)
        {
            G.Recovering=false;
            G.ChaseBasis=P.Face;
            G.ChaseSide=(P.Face^(A[Owner].P-P.P))<0 ? -1 : 1;
            G.ChaseAge=GuardFootwork::TurnS;
        }
        else if (G.ChaseAge>=0)
        {
            G.ChaseAge+=Dt;
            if (G.ChaseAge>=GuardFootwork::TurnS+GuardFootwork::PursuitS) G.ChaseAge=-1;
        }
        G.SealLeft=FMath::Max(0.f,G.SealLeft-Dt);
        G.SwingLeft=FMath::Max(0.f,G.SwingLeft-Dt);
        if (Dt>0 && IsLockedDown(I) && I!=D)
        {
            Spend(I,Dt*DefenseRules.DrainPerS);
            if (P.Fuel<=0) { G.Exhausted=true; P.Stance=0; P.Brace=false; }
        }
        if (Dt>0 && (IsLockedDown(I) || G.Assisting))
        {
            const float Lateral=(P.Face^(P.P-P.Prev))/Dt;
            const float Requested=FMath::Abs(Lateral)*100/GuardFootwork::MaxCmS;
            const float Rate=G.PlaybackRate=FMath::Min(Requested,DefenseRules.ShuffleLimit);
            const float Stride=Lateral<0 ? GuardFootwork::StrideL : GuardFootwork::StrideR;
            const float Weight=FMath::Min(1.f,Requested);
            const float Travel=FMath::Min(FMath::Abs(Lateral),Rate*GuardFootwork::MaxCmS*.01f);
            if (Lateral*G.LateralMps<0)
            {
                if (FMath::Abs(G.LateralMps)>UE_KINDA_SMALL_NUMBER) G.SwingLeft=DefenseRules.SwingS;
                G.ShufflePhase=0;
            }
            else if (Weight>UE_KINDA_SMALL_NUMBER)
                G.ShufflePhase=FMath::Frac(G.ShufflePhase+Travel*Dt/(Weight*Stride));
            G.LateralMps=Lateral;
            if (Harness && FParse::Param(FCommandLine::Get(),TEXT("LockdownProof")))
                UE_LOG(LogTemp,Display,TEXT("GUARD SPEED d=%d live=%.3f lateral=%.4f rate=%.3f clip=%s"),
                    I,Live,Lateral,Rate,*DefenseClip(I).ToString());
        }
        else if (G.Handler<0) G.PlaybackRate=G.LateralMps=G.ShufflePhase=0;
        if (G.Handler>=0 && !IsLockedDown(I))
        {
            OnLockdownEnded.Broadcast(G.Handler,I);
            G.Handler=-1;
        }
    }
}

V2 FMatch::AngleDrive(int H,V2 Desired)
{
    const V2 In=(Rim(Team)-A[H].P).GetSafeNormal();
    const double Toward=Desired|In;
    if (Toward<=0) return Desired;
    for (int D : RivalOrder(H))
    {
        const V2 Gap=A[D].P-A[H].P;
        const auto& B=A[D].Bowl;
        const bool Sealed=B.Driver==H && B.DriveId==Id && B.Resolved && !B.Shoulder && GuardReady(A[D]);
        if ((!IsLockedDown(D) && !Sealed) || Gap.Size()>DefenseRules.EnterM || (Gap|In)<=0 ||
            FMath::Abs(Gap^In)>DefenseRules.LaneM) continue;
        const V2 Across=Desired-In*Toward;
        const V2 Out=AngleDirection(H);
        if (Sealed) return Out*FMath::Clamp((Across|Out)+Toward*DefenseRules.Redirect,0.,Desired.Size());
        return (Across+Out*(Toward*DefenseRules.Redirect*DefenseRules.Brake))
            .GetClampedToMaxSize(Desired.Size());
    }
    return Desired;
}

bool FMatch::CanBlowBy(int H) const
{
    return IsContained(H) && A[H].Fuel>=DefenseRules.BlowByCost;
}

void FMatch::StartDefenseMove(int H,bool TurboHeld)
{
    auto& P=A[H];
    auto& G=P.GuardState;
    G.Pressured=G.Burst=false;
    const int D=ContainingDefender(H);
    if (D<0)
    {
        // A new dribble move has its own start frame, even during a held sprint.
        if (TurboHeld && P.CrossAge && H==Owner && Phase==EPlay::Carry)
        {
            P.Bowl.Touch.Driving=false;
            DefensiveContact::DriveStart(*this,H,P.Stride);
        }
        return;
    }
    if (!TurboHeld || !CanBlowBy(H))
    {
        G.Pressured=true;
        return;
    }
    const bool Attached=DefensiveContact::Attached(*this,H,D);
    Spend(H,DefenseRules.BlowByCost);
    G.Burst=true;
    G.Reaction={};
    P.TargetMark=D;
    Odds=BreakChance(H,D,P.Repeat);
    P.Read.Resolved=Attached;
    DefensiveContact::BlowBy(*this,H,D,Attached);
}

float FMatch::FumbleMultiplier(int H) const
{
    const auto& P=A[H];
    return !P.CurtainChain && ((P.CrossAge || P.Lay) ? P.GuardState.Pressured : IsContained(H)) ?
        DefenseRules.FumbleScale : 1.f;
}

float FMatch::PokeMultiplier(int H) const
{
    const auto& P=A[H];
    return !P.CurtainChain && (P.CrossAge ? P.GuardState.Pressured : IsContained(H)) ?
        DefenseRules.PokeScale : 1.f;
}

FName FMatch::DefenseClip(int I) const
{
    const auto& P=A[I];
    const auto& R=DefenseRules;
    if (P.GuardState.RunTarget>=0 || !P.Free() || P.PoseTime || P.Palm || Phase!=EPlay::Carry) return NAME_None;
    auto Sided=[&](FName Prefix)
    {
        return Prefix.IsNone() ? NAME_None : FName(*(Prefix.ToString()+
            ((P.Face^P.Velocity)<0 ? TEXT("_L") : TEXT("_R"))));
    };
    if (P.GuardState.ChaseAge>=0 && TeamOf(I)!=Team)
    {
        const auto Prefix=P.GuardState.ChaseAge<GuardFootwork::TurnS ? R.Def_DropStep : R.Def_Retreat;
        return FName(*(Prefix.ToString()+(P.GuardState.ChaseSide<0 ? TEXT("_L") : TEXT("_R"))));
    }
    if (TeamOf(I)!=Team && P.GuardState.SealLeft>0 && P.Velocity.Size()<=R.SealCapMps)
        return (P.Face^AngleDirection(Owner))<0 ? R.Def_Seal_L : R.Def_Seal_R;
    if (IsLockedDown(I) || P.GuardState.Assisting)
    {
        if (P.GuardState.SwingLeft>0) return P.GuardState.LateralMps<0 ? R.Def_Swing_L : R.Def_Swing_R;
        if (IsLockedDown(I) && P.GuardState.Closing) return R.Def_Closeout;
        // A held hip show has two planted feet. Follow a retreat with the existing
        // forward stride and its stance IK, then show again once the feet settle.
        const double ForwardSpeed=P.Face|P.Velocity;
        if (ForwardSpeed>R.MotionMps && ForwardSpeed>FMath::Abs(P.GuardState.LateralMps))
            return NAME_None;
        if (FMath::Abs(P.GuardState.LateralMps)>R.MotionMps)
            return P.GuardState.LateralMps<0 ? R.Def_Shuffle_L : R.Def_Shuffle_R;
        if (ForwardSpeed<-R.MotionMps) return Sided(R.Def_DropStep);
        if (FMath::Abs(P.GuardState.Shade)>R.MotionMps)
            return P.GuardState.Shade<0 ? R.Def_AngleShow_L : R.Def_AngleShow_R;
        if (P.Velocity.Size()>R.MotionMps) return (P.Face^P.Velocity)<0 ? R.Def_Shuffle_L : R.Def_Shuffle_R;
        if (IsLockedDown(I) && V2::Distance(P.P,A[Owner].P)<=R.LockSpotM+R.CloseArrivalM)
            return (P.Face^AngleDirection(Owner))<0 ? R.Def_Seal_L : R.Def_Seal_R;
        return R.Def_Stance_Idle;
    }
    if (I!=Owner) return P.GuardState.Exhausted && TeamOf(I)!=Team ? Sided(R.Def_Retreat) : NAME_None;
    return P.GuardState.Reaction.Clip;
}

#if WITH_EDITOR
void FMatch::LockdownProof(int I,FCommands& C) const
{
    // QAShots reloads the court with a different command line for each take.
    const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("LockdownProof"));
    if (!Enabled || !Harness || Id!=1 || Phase!=EPlay::Carry || Live>8) return;
    const auto& H=A[Owner];
    const V2 In=(Rim(Team)-H.P).GetSafeNormal();
    const bool RunDrill=FParse::Param(FCommandLine::Get(),TEXT("TurnRunProof"));
    if (RunDrill)
    {
        const V2 Side(-In.Y,In.X);
        if (I==Owner)
        {
            C={};
            C.Move=Live<2.55f ? In : Live<3.2f ? V2::ZeroVector :
                Live<4.55f ? Side : Live<5.65f ? V2::ZeroVector : In;
            C.Turbo=Live>=3.2f && Live<4.55f;
            if (Live>=3.2f && Live<3.24f) C.Flick=Side;
        }
        else if (I==H.Mark)
        {
            C={};
            C.Turbo=true;
            C.Stance=V2::Distance(A[I].P,H.P)<=DefenseRules.EngageM;
            // Shade the wrong hip on the crossover, then recover with RT held.
            C.Move=C.Stance ? Side*(Live<2.65f ? 1. : Live<3.85f ? -1. : 0.) :
                (H.P-A[I].P).GetSafeNormal();
        }
        return;
    }
    if (I==Owner)
    {
        C={};
        C.Move=Live<5 ? In : -In;
    }
    else if (I==H.Mark)
    {
        C={};
        C.Turbo=Live<6;
        C.Stance=V2::Distance(A[I].P,H.P)<=DefenseRules.EngageM;
        const double Shade=Live<3 ? .45 : Live<4 ? 0. : -.45;
        C.Move=C.Stance ? V2(-In.Y,In.X)*Shade : (H.P-A[I].P).GetSafeNormal();
    }
}
#endif

namespace HandlerMotion
{
struct FKey
{
    float X,Y, GX,GY,GZ, FX,FY,FZ;
    V2 Root() const { return {X,Y}; }
    FVector Ball(bool Forward) const { return Forward ? FVector(FX,FY,FZ) : FVector(GX,GY,GZ); }
};
struct FTrack
{
    FName Clip;
    const FKey* Keys;
    int Count,Transfer;
};
#include "HandlerTracks.inl"

const FTrack* Find(FName Name)
{
    for (const auto& Track:Tracks) if (Track.Clip==Name) return &Track;
    return nullptr;
}

struct FSample
{
    V2 Root;
    FVector Offset;
    FSample(const FTrack& Track,float Age,bool Forward)
    {
        const float Frame=FMath::Clamp(Age*SampleHz,0.f,float(Track.Count-1));
        const int K=FMath::FloorToInt(Frame);
        const auto& A=Track.Keys[K];
        const auto& B=Track.Keys[FMath::Min(K+1,Track.Count-1)];
        Root=FMath::Lerp(A.Root(),B.Root(),Frame-K);
        Offset=FMath::Lerp(A.Ball(Forward),B.Ball(Forward),Frame-K)-FVector(Root,0);
    }
};

V2 World(V2 Axis,V2 Local)
{
    return Axis*Local.Y+V2(-Axis.Y,Axis.X)*Local.X;
}

bool ClearLane(const FMatch& M,int H,V2 Axis,FName Clip)
{
    const auto* Track=Find(Clip);
    if (!Track) return false;
    const V2 At=M.A[H].P;
    for (int K=1;K<Track->Count;++K)
    {
        const V2 Next=At+World(Axis,Track->Keys[K].Root());
        if (M.Bound(Next)!=Next) return false;
        for (int D:M.RivalOrder(H))
            if (!M.A[D].Air && V2::Distance(Next,M.A[D].P)<M.T.Gap) return false;
    }
    return true;
}
}

void FMatch::ProtectContact(int H,int D,V2 Axis)
{
    auto& P=A[H];
    auto& G=P.GuardState;
    const auto& R=DefenseRules;
    const V2 Offset=A[D].P-P.P;
    if (CarryTurn.Active() || !P.Free() || P.Committed || P.DeadDribble || !GuardReady(A[D]) ||
        G.LastContact==D || Offset.Size()>R.ProtectM+UE_KINDA_SMALL_NUMBER) return;
    const double Side=Axis^Offset;
    if (!FMath::IsNearlyZero(Side) && P.Left!=(Side>0)) return;
    const FName Clip=P.Left ? R.BallProtect_L : R.BallProtect_R;
    if (!G.Reaction.Clip.IsNone() && G.Reaction.Clip!=R.Cutoff_Decel &&
        G.Reaction.Clip!=R.Cutoff_Decel_L) return;
    G.LastContact=D;
    G.Reaction={Clip,Axis,0,D};
    P.Velocity={};
}

bool FMatch::HandlerReaction(int H,V2 Stick,V2 Previous,float Dt)
{
    using namespace HandlerMotion;
    auto& P=A[H];
    auto& G=P.GuardState;
    auto& Move=G.Reaction;
    const auto& R=DefenseRules;
    if (Dt<=0 || Phase!=EPlay::Carry || Owner!=H || !P.Free() || P.DeadDribble || P.Committed || P.Stun)
    {
        Move={};
        return false;
    }

    const V2 In=(Rim(Team)-P.P).GetSafeNormal();
    const V2 Intent=Stick.Size()>=R.MinStick ? Stick.GetSafeNormal() : V2::ZeroVector;
    // A small steering adjustment may point sideways at full normalized dot.
    // Require the requested axis to actually cross the stick threshold.
    const bool Back=(Stick|In)<=-R.ExitStick;
    const bool Side=FMath::Abs(Stick^In)>=R.ExitStick;
    // Steering corrections during a take are not fresh pressure reads. A neutral
    // tick cannot re-arm the exit while the same bodies still block the lane.
    if (G.ExitHeld && Move.Clip.IsNone())
    {
        // Exiting the 1.8 m bubble is part of the authored drive itself.
        // Wait until the next approach, outside the stopping distance, to rearm.
        const bool Clear=V2::Distance(A[NearestOpponent(H)].P,P.P)>R.StopRangeM;
        if (Clear && !Back && !Side) G.ExitHeld=false;
    }
    if (G.LastContact>=0 && V2::Distance(A[G.LastContact].P,P.P)>R.EnterM) G.LastContact=-1;
    if (G.LastStop>=0 && V2::Distance(A[G.LastStop].P,P.P)>R.StopRangeM) G.LastStop=-1;
    const bool Braking=Move.Clip==R.Cutoff_Decel || Move.Clip==R.Cutoff_Decel_L;
    const bool Shielding=Move.Clip==R.BallProtect_L || Move.Clip==R.BallProtect_R;
    // A fresh split re-arms on its own reception. The longer authored
    // exit still observes the original lane and separation rules.
    if (CarryTurn.Active())
    {
        G.ExitHeld=true;
        return false;
    }
    if (Move.Clip.IsNone() || ((Braking || Shielding) && (Back || Side) && !G.ExitHeld))
    {
        const V2 Axis=Back || Side || Intent.IsNearlyZero() ? In : Intent;
        int Threat=-1;
        double Nearest=R.StopRangeM;
        for (int D:RivalOrder(H))
        {
            const auto& Q=A[D];
            const V2 Gap=Q.P-P.P;
            if (!GuardReady(Q) || (Gap|Axis)<=0 || !Facing(Q,P.P) ||
                (!IsLockedDown(D) && Q.Stance<T.PlantTime && Q.Plant<T.PlantTime) || FMath::Abs(Axis^Gap)>R.RedirectLaneM) continue;
            const double Separation=Gap.Size();
            if (Separation<=Nearest) { Threat=D; Nearest=Separation; }
        }
        if (Threat>=0)
        {
            FName Choice;
            const V2 Gap=A[Threat].P-P.P;
            if (Back && !G.ExitHeld && Nearest<=R.RetreatM)
                Choice=P.Left ? R.RetreatDribble_L : R.RetreatDribble;
            else if (Side && !G.ExitHeld && Nearest<=R.RedirectM)
                Choice=(In^Intent)<0 ? (P.Left ? R.Redirect_L : R.Redirect_L_Drive) :
                                      (P.Left ? R.Redirect_R : R.Redirect_R_Probe);
            if (!Choice.IsNone() && ClearLane(*this,H,Axis,Choice))
            {
                G.ExitHeld=true;
                Move={Choice,Axis,0,Threat};
            }
            else if (Move.Clip.IsNone() && G.LastStop!=Threat && !Side && !Back &&
                     (Intent|In)>0 && (Previous|Axis)>=R.StopSpeedMps &&
                     FMath::Abs(Axis^Gap)<=R.StopLaneM && Nearest>R.ProtectM &&
                     // An imminent impact wins over starting a new brake. Clip
                     // evaluation can advance many frames in a single sample.
                     (Gap-Previous*FMath::Min(Dt,1.f/SampleHz)).Size()>T.Gap)
            {
                const FName Clip=P.Left ? R.Cutoff_Decel_L : R.Cutoff_Decel;
                if (const auto* Track=Find(Clip))
                {
                    // Late read: enter no later than the incoming hand's last frame.
                    const double Room=(Gap|Axis)-FMath::Sqrt(FMath::Max(0.,FMath::Square(double(T.Gap))-FMath::Square(Axis^Gap)));
                    int K=0;
                    while (K+1<Track->Transfer && Track->Keys[Track->Count-1].Y-Track->Keys[K].Y>Room) ++K;
                    // A late brake on the same mark does not create a fresh exit.
                    // Preserve the read until a genuinely separated approach.
                    G.LastStop=Threat;
                    Move={Clip,Axis,K/SampleHz,Threat};
                }
            }
        }
    }
    if (Move.Clip.IsNone()) return false;
    if (Harness && Move.Age<Dt) UE_LOG(LogTemp,Display,TEXT("HANDLER REACT actor=%d mark=%d clip=%s live=%.3f"),
        H,Move.Threat,*Move.Clip.ToString(),Live);
    const auto* Track=Find(Move.Clip);
    if (!Track) { Move={}; return false; }
    const float End=(Track->Count-1)/SampleHz;
    const float Next=FMath::Min(End,Move.Age+Dt);
    const FSample Before(*Track,Move.Age,P.ForwardRig),NextPose(*Track,Next,P.ForwardRig);
    // A defender may have sealed a redirect after the lane was chosen.
    // Release the take before its hand transfer and let the normal motor
    // handle braking. The same delayed read governs an ordinary stride.
    if (Move.Clip!=R.Cutoff_Decel && Move.Clip!=R.Cutoff_Decel_L &&
        Move.Clip!=R.RetreatDribble && Move.Clip!=R.RetreatDribble_L &&
        HoopsAI::DriveNeedsBrake(*this,H,World(Move.Axis,NextPose.Root-Before.Root)/Dt))
    {
        if (Harness && Audit.Tracking)
            COURT_REPORT(TEXT("AI EXIT_BRAKE id=%d live=%.3f actor=%d clip=%s age=%.3f"),Id,Live,H,*Move.Clip.ToString(),Move.Age);
        Move={};
        return false;
    }
    const V2 Start=P.P;
    // Hold the outgoing post orientation on the handoff sample. Subsequent
    // samples get exactly one ordinary Turn before Act. Keep the root axis.
    if (P.Post.PivotOut && (P.Face|Move.Axis)>1.-1.e-12) P.Post.PivotOut=false;
    if (!P.Post.PivotOut) P.Face=Move.Axis;
    if (Track->Transfer>=0 && Move.Age<Track->Transfer/SampleHz && Next>=Track->Transfer/SampleHz)
        P.Left=!P.Left;
    Move.Age=Next;
    Sweep(H,World(Move.Axis,NextPose.Root-Before.Root),Dt);
    if (Move.Clip!=Track->Clip) return true; // Contact interrupted the take.
    P.Velocity=(P.P-Start)/Dt;
    if (Next>=End) Move={};
    return true;
}

bool FMatch::ReactionBall(int H,float Dt,const FCommands* Direct)
{
    auto& P=A[H];
    const auto& Move=P.GuardState.Reaction;
    if (Move.Clip.IsNone() || !P.Free()) return false;
    const auto* Track=HandlerMotion::Find(Move.Clip);
    if (!Track) return false;
    const bool ProtectLeft=Move.Clip==DefenseRules.BallProtect_L;
    const bool Shield=ProtectLeft || Move.Clip==DefenseRules.BallProtect_R;
    const bool LiveBounce=Dribbling && !HandleBeat.Linked && (!HandleBeat.Valid() || HandleBeat.Study==10);
    // A late cutoff can start at the transfer itself. Carry the bounce
    // into the contact instead of teleporting to that clip's low and
    // restarting high when the protecting shoulder turns one tick later.
    const bool Brake=TeamSize==3 && (Move.Clip==DefenseRules.Cutoff_Decel || Move.Clip==DefenseRules.Cutoff_Decel_L);
    if ((Shield || Brake) && (LiveBounce || ShieldBounce.Carrier==H) && !P.DeadDribble && !P.Committed &&
        !P.Post.Active && !P.Stun && !P.PoseTime && P.Link.Clip.IsNone() && !ThreatState.Holding())
    {
        // The brace owns body motion now. The interrupted ball may still
        // be heading for the court, on the floor, rising or in the hand.
        const float Beat=DribbleBeat.Phase;
        if (ShieldBounce.Carrier!=H)
        {
            ShieldBounce.Carrier=H;
            ShieldBounce.UntilGrip=Beat>.64f ? 1.36f-Beat : FMath::Max(0.f,.36f-Beat);
        }
        // Count in beats, through the normal .36-.64 contact interval.
        // Only the receiving hand can bring the next push to the new pace.
        const float Grip=FMath::SmoothStep(0.f,.28f,-ShieldBounce.UntilGrip);
        const float Pace=FMath::Lerp(ShieldBounce.Speed,float(P.Velocity.Size()),Grip);
        // Preserve the incoming live clock until the hand can redirect
        // the ball. Slowing into body contact is still an active dribble.
        const float Hz=TeamSize==3 && DribbleBeat.Hz>0
            ? FMath::Lerp(DribbleBeat.Hz,CarryBounce::DriveRate(Pace,0,0),Grip)
            : CarryBounce::TravelRate(Pace);
        ShieldBounce.UntilGrip-=Dt*Hz;
        // Contact can brace the body without overriding a player's cut.
        // Finish an airborne transfer before steering the next release.
        // The protecting shoulder can recoil sideways while the player
        // keeps driving straight. Only an actual cut should change hands.
        bool Desired=Brake ? P.Left : ProtectLeft;
        if (TeamSize==3 && !Brake && HumanControlled(H))
        {
            const V2 Stick=(Basics || LocalTeams) ? Script[H].Move : Direct ? Direct->Move : V2::ZeroVector;
            Desired=CarryBounce::TravelLeft(P.Left,Team ? -Stick.Y : Stick.Y,Stick.X);
        }
        if (Beat>=.5f && Beat<=.64f) DribbleBeat.To=Desired;
        // HandlerReaction owns the cutoff hand and its exact change tick.
        // Keep the previous receiving palm as the start of a new stroke
        // even if the reaction has already changed the protected side.
        bool Palm=TeamSize==3 ? DribbleBeat.To : P.Left;
        DribbleBeat.AdvanceAtRate(Dt,Hz,Desired,Palm);
        if (!Brake && DribbleBeat.Phase<Beat) P.Left=Palm;
        const double Hand=116-23*DribbleBeat.Push();
        const FVector Local=DribbleBeat.Center({36,36,Hand},{-36,36,Hand});
        Ball=P.P+HandlerMotion::World(P.Face,V2(Local.X,Local.Y))*.01;
        Z=Local.Z*.01;
        return true;
    }
    ShieldBounce.Carrier=-1;
    const auto Offset=HandlerMotion::FSample(*Track,Move.Age,P.ForwardRig).Offset;
    // A latched reaction may coexist with an active backdown. Its local
    // hand offset turns with the protected hip, independently of root travel.
    const bool PostGrip=TeamSize==3 && (P.Post.Backing() || P.Post.PivotOut);
    Ball=P.P+HandlerMotion::World(PostGrip ? P.Face : Move.Axis,V2(Offset.X,Offset.Y));
    Z=Offset.Z;
    return true;
}

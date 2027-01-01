#include "Match.h"
#include "AIAdvantage.h"
#include "PassBoundary.h"
#include "CourtReport.h"

void FMatch::ReportFramePass(int I,const TCHAR* Result,int Defender) const
{
    if ((!Harness && !PassBoundary::Recording(*this)) || AlleyProbe!=EAlleyProbe::Off || !IsPlayer(I)) return;
    const bool OopArc=Phase==EPlay::Dunk && Alley.Valid();
    const TCHAR* Kind=OopArc ? TEXT("alley") : LobFlight ? TEXT("lob") :
        BounceFlight ? TEXT("bounce") : TEXT("chest");
    COURT_REPORT(TEXT("FRAME PASS id=%d live=%.3f from=%d forward=%d kind=%s event=%s to=%d defender=%d speed=%.3f flight=%.4f screen=%d jump=%d closeMask=%d pressure=%.3f errorM=%.3f"),
        Id,Live,I,int(A[I].ForwardRig),Kind,Result,PassReceiver,Defender,PassRate,OopArc ? Alley.ToCatch() : Duration,int(ScreenFlight),int(JumpFlight),
        OopArc ? 0 : ReleaseLane.CloseMask,OopArc ? 0.f : ReleaseLane.ErrorChance,OopArc ? 0. : ReleaseLane.Error.Size());
}

float FMatch::DeliverySpeed(int I,V2 Target,bool Lob,bool Bonus) const
{
    const auto& P=A[I];
    const auto& Kit=Data[I];
    const bool Skip=!Lob && Kit.ReplacesMove=="Chest:Skip" && V2::Distance(P.P,Target)>Kit.MoveDistanceM;
    const bool Spiral=Lob && Kit.ReplacesMove=="Lob:Spiral" && P.P.X*Rim(TeamOf(I)).X<0;
    float Rate=Skip || Spiral ? Kit.MoveSpeedMps : Lob ? T.LobSpeed :
        Kit.ReplacesMove=="Chest:Bounce" ? T.BounceSpeed : T.PassSpeed;
    if (Kit.SkillKit()=="Skill_Cut_Thread" && P.Buff) Rate*=1.35f;
    if (P.SigMove==SigMoves::EMove::Pass) Rate*=SigMoves::Edges().PassRate;
    Rate*=Kit.Ratings().PassSpeed();
    return Rate*(Bonus ? FScreenPassWindow::SpeedScale : 1.f);
}

float FMatch::PickReach(int I,int Defender,bool Swipe,bool Bonus) const
{
    if (SeatRules[I].UninterceptablePass) return 0;
    const float Reach=T.Intercept + T.InterceptScale*StealRating(Defender) +
        Data[I].Ratings().PickExposureM() + (Swipe ? .4f : 0.f) -
        ((Phase==EPlay::Pass ? ScreenFlight : Bonus) ? FScreenPassWindow::ReachM : 0.f);
    const float ActiveReach=(Swipe || A[Defender].Reach>0) ? Reach*(1.f+SeatRules[Defender].StealPower) : Reach;
    return HumanControlled(Defender) ? ActiveReach : ActiveReach*SeatRules[I].PassReachScale;
}

double FMatch::PlacementError(int I,double Miss,bool Lob) const
{
    return Lob ? Miss*Data[I].Ratings().LobError() : Miss;
}

bool FMatch::IsBouncePass(int I,V2 Target) const
{
    const auto& Kit=Data[I];
    return Kit.ReplacesMove=="Chest:Bounce" ||
        (Kit.ReplacesMove=="Chest:Skip" && V2::Distance(A[I].P,Target)>Kit.MoveDistanceM);
}

bool FMatch::CutOutlet(int J) const
{
    if (!CanReceive(J)) return false;
    const V2 Lane=Rim(Team)-A[J].P;
    const double Closing=A[J].Velocity|Lane.GetSafeNormal();
    return Lane.Size()<=AlleyRules.MaxStartM+FMath::Max(0.,Closing)*AlleyRules.ReactionS;
}

int FMatch::CommandReceiver(int I,const FCommands& Input) const
{
    if (CanJumpPass(I)) return PassChoice(I,Input.Move,Input.PassTarget);
    const bool OopRequest=Input.Pass && Input.Lob && !Input.PlainLob && (Input.OopHeld || Input.Turbo);
    if (Input.OopHeld && OopRequest && HumanControlled(I))
    {
        const int Aimed=PassChoice(I,Input.Move,Input.PassTarget);
        if (Input.Move.Size()>=T.InputMin && CutOutlet(Aimed) &&
            (Input.Move|(A[Aimed].P-A[I].P))>0) return Aimed;
        int Best=INDEX_NONE;
        double BestValue=-TNumericLimits<double>::Max();
        for (int J:Teammates(I))
        {
            if (!CutOutlet(J)) continue;
            const V2 Lane=Rim(Team)-A[J].P;
            const double Value=(A[J].Free() ? 100. : 0.)+(MayDunk(J) && A[J].Fuel>=AlleyRules.TurboCost ? 20. : 0.)+
                (A[J].Route==ERoute::Roll ? 5. : 0.)+(A[J].Velocity|Lane.GetSafeNormal())-Lane.Size();
            if (Value>BestValue) { BestValue=Value; Best=J; }
        }
        if (Best>=0) return Best;
    }
    return OopRequest ? AlleyOopTarget(I,Input.Move) : PassChoice(I,Input.Move,Input.PassTarget);
}

void FMatch::OrientForPass(int I,const FCommands& Input,float Dt)
{
    auto& P=A[I];
    auto& TurnState=P.Throw;
    const auto& R=PassFacing;
    if (TurnState.Left<=0) PassReceiver=CommandReceiver(I,Input);
    if (!IsTeammate(I,PassReceiver)) { TurnState={}; return; }
    if (TurnState.Left<=0) HoopsAI::AcceptPass(*this,I,Input);
    auto& Receiver=A[PassReceiver];
    const V2 AimAt=PassBoundary::Target(*this,Receiver.P);
    const V2 To=(AimAt-P.P).GetSafeNormal();
    const double Angle=FMath::RadiansToDegrees(FMath::Atan2(P.Face^To,P.Face|To));
    const float Transfer=PassBoundary::TransferS(*this,I,Dt);
    if (TurnState.Left<=0)
    {
        TurnState={};
        // Lock the stick choice once. A human request leads the receiver
        // into the gather before testing the actual release geometry.
        TurnState.Cut=HumanControlled(I) && Input.Pass && Input.OopHeld &&
            Input.Lob && !Input.PlainLob && InFrontcourt(P.P) && CutOutlet(PassReceiver);
        TurnState.Lob=Input.Lob && (TurnState.Cut || Input.PlainLob || Receiver.Down || OopDecision(I,PassReceiver,nullptr,Input.Move)!=EOopDecision::Pass);
        // With the dribble picked up, Y still requests a high pass even
        // when the selected teammate cannot finish an alley-oop.
        TurnState.PlainLob=Input.PlainLob || (Input.Lob && P.DeadDribble && HumanControlled(I) && !TurnState.Lob);
        TurnState.Lob|=TurnState.PlainLob;
        TurnState.Aim=Input.Move;
        TurnState.Wrap=FMath::Abs(Angle)>R.WrapDeg;
        TurnState.Left=FMath::Abs(Angle)<=R.ToleranceDeg ? 0 : TurnState.Wrap ? R.WrapS : R.BlendS;
        TurnState.Overhead=!Input.Lob && !Receiver.Down && OverheadLane(I,Lead(Receiver));
        if (TurnState.Overhead) TurnState.Left=FMath::Max(TurnState.Left,FPassRelease::StandingWindup);
        if (!TurnState.Lob && !TurnState.Cut) TurnState.Left=FMath::Max(TurnState.Left,Transfer);
        if (TurnState.Cut)
        {
            const float Gather=MayDunk(PassReceiver) && Receiver.Fuel>=AlleyRules.TurboCost ?
                T.DunkRadius : AlleyRules.MinStartM;
            const float Run=FMath::Max(0.f,float(V2::Distance(Receiver.P,Rim(Team)))-Gather);
            TurnState.Left=FMath::Max3(TurnState.Left,AlleyRules.ReactionS,Run/AlleyRules.BurstMps);
        }
        TurnState.Span=TurnState.Left;
        P.Pose=TurnState.Overhead || (TurnState.Lob && !Receiver.Down) ? "Pass_Lob" : IsBouncePass(I,Lead(Receiver)) ? "Pass_Bounce" : "Pass_Chest";
        P.PoseTime=T.Recovery+TurnState.Left;
        if (Harness) COURT_REPORT(TEXT("PASS TURN actor=%d live=%.3f yaw=%.2f lob=%d wrap=%d"),
            I,Live,Angle,int(TurnState.Lob),int(TurnState.Wrap));
    }

    if (TurnState.Cut && Receiver.Free() && !Receiver.Stun && !Receiver.Landing)
    {
        const V2 Lane=Rim(Team)-Receiver.P;
        const double Run=FMath::Clamp(Lane.Size()-AlleyRules.MinStartM,0.,double(Dt*AlleyRules.BurstMps));
        const V2 Before=Receiver.P;
        Receiver.Face=Lane.GetSafeNormal();
        Sweep(PassReceiver,Receiver.Face*Run,Dt);
        Receiver.Velocity=(Receiver.P-Before)/FMath::Max(Dt,UE_SMALL_NUMBER);
        Receiver.Sprinting=Run>0;
    }

    // Re-aim each slice using the remaining arc, even across the yaw seam.
    const float Left=TurnState.Left;
    TurnState.Left=FMath::Max(0.f,Left-Dt);
    const double Fraction=Left>Dt ? Dt/Left : 1.;
    P.Face=P.Face.GetRotated(Angle*Fraction);
    const double Error=FMath::RadiansToDegrees(FMath::Atan2(P.Face^To,P.Face|To));
    TurnState.Look=FMath::Clamp(Error,-double(R.ChestDeg),double(R.ChestDeg));
    if (TurnState.Wrap && TurnState.Span>0)
        TurnState.Hips=FMath::Sign(Angle)*R.HipLagDeg*(1.f-TurnState.Left/TurnState.Span);
    if (TurnState.Left>UE_KINDA_SMALL_NUMBER && (TurnState.Cut || TurnState.Overhead ||
        (!TurnState.Lob && Transfer>0) || FMath::Abs(Error)>R.ToleranceDeg)) return;

    TurnState.Left=0;
    if (Harness) COURT_REPORT(TEXT("PASS RELEASE actor=%d live=%.3f error=%.2f"),I,Live,Error);
    if (TurnState.Cut)
    {
        TurnState.Cut=false;
        ReleaseCutLob(I,PassReceiver);
        return;
    }
    BeginPass(I,TurnState.Lob,TurnState.Aim,PassReceiver,TurnState.PlainLob,false,TurnState.Overhead);
}

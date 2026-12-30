#include "PostUp.h"
#include "HeightGroups.h"
#include "Match.h"
#include "PostShot.h"
#include "Misc/ConfigCacheIni.h"

// Each height tier is worth three Power, so strength still wins a
// seven-point mismatch even across the full small-to-large range.
float FMatch::PostEdge(int I,int Defender) const
{
    const auto& ARow=Data[I];
    const auto& DRow=Data[Defender];
    const int AHeight=ARow.CourtInches(), DHeight=DRow.CourtInches();
    const int Tiers=AHeight>0 && DHeight>0 ? CourtHeight::Tier(AHeight)-CourtHeight::Tier(DHeight) : 0;
    return ARow.Power-DRow.Power+3.f*Tiers;
}

float FMatch::PostYield(int I,int Defender) const
{
    return FMath::Clamp(.22f+.028f*PostEdge(I,Defender),0.f,1.f);
}

void FMatch::TryPostShove(int I,int Defender,V2 Dir)
{
    auto& Post=A[I].Post;
    auto& Q=A[Defender];
    // One draw on the loaded part of a beat, never on every sweep or probe.
    if (Post.ShoveRolled || Post.Impact()<.5f || BowlRules.PushS<=0) return;
    Post.ShoveRolled=true;
    auto& Events=SeatEvents[I];
    FRandomStream Roll(HashCombineFast(HashCombineFast(Audit.Seed,I),++Events.ShoveRolls));
    if (Roll.FRand()>=SeatRules[I].PostShoveChance) return;

    // Reserve a metre along the shove, clipped to the baseline or first body.
    double Room=1.;
    for (int J:Players())
    {
        if (J==I || J==Defender) continue;
        const V2 To=A[J].P-Q.P;
        const double Along=To|Dir, Side=To^Dir;
        if (Along>0 && FMath::Abs(Side)<T.Body)
            Room=FMath::Min(Room,Along-sqrt(T.Body*T.Body-Side*Side));
    }
    if (Room<=0) return;
    const V2 Travel=Bound(Q.P+Dir*Room)-Q.P;
    if (Travel.Size()<.1) return;
    Q.Cancel();
    Q.Velocity={};
    Q.Brace=Q.Sprinting=false;
    Q.Lock=Q.Stun=Q.Bowl.StumbleSpan=BowlRules.PushS;
    Q.Bowl.BowledBy=I;
    Q.Bowl.PostPush=true;
    Q.Bowl.PushLeft=BowlRules.PushS;
    Q.Bowl.Travel=Travel;
    ++Events.PostShove;
}

void FPostRules::Load()
{
    GConfig->GetFloat(TEXT("PostUp"),TEXT("RangeM"),RangeM,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("MarkM"),MarkM,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("StopM"),StopM,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("BaseMps"),BaseMps,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("PerPowerMps"),PerPowerMps,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("MinMps"),MinMps,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("MaxMps"),MaxMps,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("BackDot"),BackDot,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("StickMin"),StickMin,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("SpinSide"),SpinSide,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("DriveDeg"),DriveDeg,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("DropM"),DropM,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("DropS"),DropS,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("HookM"),HookM,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("HookS"),HookS,GGameIni);
    GConfig->GetFloat(TEXT("PostUp"),TEXT("FollowS"),FollowS,GGameIni);

}

bool FMatch::PostUp(int I,const FCommands& C,float Dt)
{
    auto& P=A[I];
    auto& S=P.Post;
    const auto& R=PostRules;
    const V2 PostRim=Rim(Team);
    const V2 In=(PostRim-P.P).GetSafeNormal();
    const double Range=V2::Distance(PostRim,P.P);
    if (S.Drop || S.Hook)
    {
        S.Age+=Dt;
        const auto& Flight=SeatRules[I].HookFlight;
        const float Release=Flight.Rise>0 ? Flight.Release : R.HookS;
        const float Follow=Flight.Rise>0 ? Flight.Recover : R.FollowS;
        // Starting Lay before hand exit would route hooks through the running layup.
        if (S.Hook && C.Release && P.LayButton<0 && HumanControlled(I) && !Ultimate)
            P.LayButton=FMath::Min(S.Age,Release);
        Turn(P,PostRim,Dt);
        if (S.Drop)
        {
            const float Span=FMath::Max(Dt,R.DropS);
            Sweep(I,P.Stride*(R.DropM*FMath::Min(Dt,Span-S.Age+Dt)/Span),Dt);
            if (S.Age+UE_KINDA_SMALL_NUMBER>=Span) S={};
        }
        else if (S.Age+UE_KINDA_SMALL_NUMBER>=Release)
        {
            // Holding past hand exit misses the timing window.
            if (P.LayButton<0 && HumanControlled(I) && !Ultimate) P.LayButton=Release+Follow;
            P.Lay=UE_SMALL_NUMBER;
            const auto Style=S.Style;
            Shoot();
            S.Style=Style; // Cancel cleared the gather. Retain only the follow-through choice.
            P.Pose="Hook_Left";
            P.PoseTime=Follow;
            if (Flight.Rise>0) P.Lock=FMath::Max(P.Lock,Follow);
        }
        return true;
    }
    // Replacement shots use the same range checks from post and face-up.
    if (C.Shoot && SeatRules[I].ShotMode && !Ultimate && !C.Pass && !C.Ultimate)
    {
        HandleShot(I,C,Dt);
        return true;
    }
    if ((!S.Active && (Range>R.RangeM || P.DeadDribble)) || C.Ultimate || C.Pass)
    {
        S={};
        return false;
    }
    if (C.Shoot)
    {
        const auto Exit=PostShot::Resolve(*this,I,Range,In);
        S={};
        // A neutral X under the hoop would commit a layup before a tap
        // can be released. Sell the existing fake from the post instead.
        if (C.ContextFamily==SigMoves::EFamily::PumpFake)
        {
            PumpFake(I,false);
            return true;
        }
        P.PressD=Range;
        P.Lean=-In;
        P.MoveClip=NAME_None;
        P.Planted=false;
        Attempt=0;
        if (Exit.Hook)
        {
            S.Active=S.Hook=true;
            P.LayButton=C.Release && !C.ShootHeld && HumanControlled(I) && !Ultimate ? 0.f : -1.f;
            if (C.ContextFamily==SigMoves::EFamily::ShoulderBump)
                S.Style=FPostState::EStyle::Bump;
            else if (C.ContextFamily==SigMoves::EFamily::PowerDribble || C.ContextFamily==SigMoves::EFamily::PowerLay)
                S.Style=FPostState::EStyle::Power;
            P.Finish=EFinish::Lay;
            P.Committed=true;
        }
        else
        {
            P.Finish=EFinish::Fade;
            // Reserve the pivot once so the target stays fixed as the player turns.
            P.PostTurnS=Exit.TurnS;
            P.Hold=UE_SMALL_NUMBER;
        }
        return true;
    }
    if (!C.Post || Range>R.RangeM || In.IsNearlyZero())
    {
        // A reaction can start in Act or on its last sweep. Remember a
        // genuine backdown release until the next facing decision.
        const bool Exit=S.Backing() && !C.Post && !C.Jump &&
            !C.Pick && !C.Spin && C.Flick.Size()<T.InputMin;
        S={};
        S.PivotOut=Exit;
        return false;
    }
    S.PivotOut=false;
    S.Active=true;
    S.Contact=-1;
    S.Age+=Dt;
    if (S.Impact()==0) S.ShoveRolled=false;
    // Require a fresh stick push, not the drive that brought us to the block.
    if (C.Move.Size()<R.StickMin) S.Armed=true;
    Turn(P,P.P-In,Dt);
    if ((P.Face|-In)<R.BackDot) return true;
    if (S.Armed && C.Move.Size()>=R.StickMin)
    {
        const double Side=In^C.Move.GetSafeNormal();
        const int8 Sign=Side==0 ? (P.Left ? -1 : 1) : (Side>0 ? 1 : -1);
        const V2 Drive=In.GetRotated(Sign*R.DriveDeg);
        S={};
        if (T.Spin.Enabled && FMath::Abs(Side)>=R.SpinSide)
        {
            // Spin roots are relative to facing. Orient the exit down the lane.
            P.Face=In;
            const int8 TurnSign=(SpinDirection(I,1)|Drive)>(SpinDirection(I,-1)|Drive) ? 1 : -1;
            StartCross(I,Drive,false,false,TurnSign);
            // Of the two legal exits the shallower approach to the end line
            // goes middle. Compare the actual signed drive on either basket.
            if (P.CrossAge)
                S.Style=FMath::Abs(Drive.X)>FMath::Abs(In.GetRotated(-Sign*R.DriveDeg).X) ?
                    FPostState::EStyle::Baseline : FPostState::EStyle::Middle;
        }
        else
        {
            S.Active=S.Drop=true;
            S.Style=Sign<0 ? FPostState::EStyle::DropL : FPostState::EStyle::DropR;
            P.Stride=Drive;
        }
        return true;
    }
    int Mark=ContainingDefender(I);
    if (Mark<0)
    {
        double Best=R.MarkM;
        for (int J : TeamPlayers(1-Team))
        {
            const V2 Gap=A[J].P-P.P;
            if ((In|Gap)>0 && Gap.Size()<Best && !A[J].Down && !A[J].Air)
            { Mark=J; Best=Gap.Size(); }
        }
    }
    const float Advantage=Mark<0 ? 0.f : PostEdge(I,Mark);
    const float Rate=FMath::Clamp(R.BaseMps+R.PerPowerMps*(Advantage+(P.SigMove==SigMoves::EMove::Post ? SigMoves::Edges().PostPower : 0.f)),R.MinMps,R.MaxMps);
    // Load, drive the hips through contact, then recover before the next bounce.
    if (Mark>=0 && V2::Distance(A[Mark].P,P.P)<=T.Gap+.18 &&
        ((A[Mark].P-P.P).GetSafeNormal()|In)>.65) S.Contact=Mark;
    const double Step=Rate*(.16+2.52*S.Impact());
    const double AdvanceM=FMath::Clamp(Range-R.StopM,0.,Dt*Step);
    P.Velocity=In*Step;
    Sweep(I,In*AdvanceM,Dt);
    return true;
}

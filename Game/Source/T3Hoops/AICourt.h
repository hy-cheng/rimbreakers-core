#pragma once

#include "Match.h"

namespace HoopsAI
{
// The attacking team's pickup and outlet have right of way. When the
// scorer runs back through the paint, lead the other player's stride and
// bend the return around the near shoulder before the paths intersect.
inline V2 ReturnLane(const FMatch& M,int I,V2 To)
{
    const auto& P=M.A[I];
    const V2 Dir=To.GetSafeNormal(), Across(-Dir.Y,Dir.X);
    const double Push=M.Acceleration(I,P.Sprinting,P.Velocity.Size());
    const double Buffer=M.T.Gap+.75*M.T.Body;
    const double Horizon=FMath::Sqrt(2*Buffer/Push)+M.T.ReadTime;
    const double Speed=FMath::Min(M.Speed(I,true),FMath::Max(0.,P.Velocity|Dir)+.5*Push*Horizon);
    double First=Horizon, Side=0;
    for (int J=0;J<M.PlayerCount();++J)
    {
        const auto& Q=M.A[J];
        // A knocked-down player is still lying in the scorer's return lane.
        if (J==I || M.OffCourt(J) || (Q.Down && M.Phase!=EPlay::Inbound)) continue;
        const V2 Offset=Q.P-P.P;
        const double Ahead=Offset|Dir, Closing=Speed-(Q.Velocity|Dir);
        if (Closing<=0 || Ahead<=0 || Ahead>To.Size() || Ahead>First*Closing) continue;
        const double Time=Ahead/Closing;
        const double Miss=(Offset+Q.Velocity*Time)|Across;
        if (FMath::Abs(Miss)>=Buffer) continue;
        // Use the player's current lateral motion to break a head-on tie.
        // Aim wide enough to pay for the turn and the lateral acceleration.
        const double Sign=FMath::Abs(Miss)<M.T.Decision.ArrivalM ?
            ((P.Velocity|Across)<0 ? -1. : 1.) : (Miss>0 ? -1. : 1.);
        Side=Sign*FMath::Min(1.8,2*(Buffer-FMath::Abs(Miss))/FMath::Max(.25,Time*Speed));
        First=Time;
    }
    return Side==0 ? To : (Dir+Across*Side).GetSafeNormal()*To.Size();
}

// A change of possession often releases the inbounder just as a runner
// crosses the baseline. Stay on the open shoulder until their paths clear.
// This steers only the AI stick. The normal turn and motor still set speed.
inline V2 ReentryLane(FMatch& M,int I,V2 Move)
{
    auto& R=M.Runout[I];
    const auto& P=M.A[I];
    const V2 In=R.Inward, Across(-In.Y,In.X);
    const double Room=M.T.Separate+2*M.T.Gap;
    if (In.IsNearlyZero()) return Move;
    // A full-speed exit can still overtake the outlet runner several
    // strides in. Finish passing a shoulder we already picked.
    const double SpeedIn=FMath::Max(0.,P.Velocity|In);
    const double Extra=R.Shoulder.IsNearlyZero() ? 0. :
        FMath::Min(Room,SpeedIn*(M.T.ReadTime+SpeedIn*.25/M.Braking(I)));
    const V2 Behind=P.P-In*(Room+Extra);
    if (!M.OffCourt(I) && (M.HumanControlled(I) || I==M.Owner || P.Air || P.Down || P.Stun ||
        (P.Velocity|In)<0 || M.Bound(Behind)==Behind))
    {
        R.Inward=R.Shoulder={};
        return Move;
    }
    if (Move.IsNearlyZero() || (Move|In)<=0) return Move;
    const double Push=M.Acceleration(I,P.Sprinting,P.Velocity.Size());
    const double Horizon=FMath::Sqrt(2*M.T.Gap/Push)+M.T.ReadTime;
    const double Speed=FMath::Min(M.Speed(I,true),(P.Velocity|In)+Push*Horizon*.5);
    const double Width=M.T.Gap;
    double First=Horizon;
    int Near=-1;
    for (int J=0;J<M.PlayerCount();++J)
    {
        const auto& Q=M.A[J];
        if (J==I || Q.Down || M.OffCourt(J)) continue;
        const V2 Gap=Q.P-P.P;
        const double Along=Gap|In, Closing=Speed-(Q.Velocity|In);
        if (Along<=0 || Closing<=0 || Along>First*Closing) continue;
        const double T=Along/Closing;
        const double Miss=(Gap+Q.Velocity*T)|Across;
        if (FMath::Abs(Miss)>Width && FMath::Abs(Miss-T*(P.Velocity|Across))>Width) continue;
        Near=J;
        First=T;
    }
    if (Near<0)
    {
        if (M.Bound(P.P-In*Room)==P.P-In*Room) R.Inward=R.Shoulder={};
        return Move;
    }
    const auto& Q=M.A[Near];
    if (R.Shoulder.IsNearlyZero())
    {
        const double Miss=(Q.P+Q.Velocity*First-P.P)|Across;
        const double Lean=P.Velocity|Across;
        const double Side=FMath::Abs(Miss)>.1 ? -Miss : Lean!=0 ? Lean : (Move|Across);
        R.Shoulder=Across*(Side<0 ? -1 : 1);
    }
    // The runner beside the inbounder can also be cutting across us.
    // Make enough room for both on this shoulder before starting the turn.
    double Slope=0;
    for (int J=0;J<M.PlayerCount();++J)
    {
        const auto& Other=M.A[J];
        if (J==I || Other.Down || M.OffCourt(J)) continue;
        const V2 Gap=Other.P-P.P;
        const double Ahead=Gap|In, Closing=Speed-(Other.Velocity|In);
        if (Ahead<=0 || Closing<=0 || Ahead>Horizon*Closing) continue;
        const double Time=Ahead/Closing;
        const double Space=Width+(Gap|R.Shoulder);
        const double Drift=(Other.Velocity-P.Velocity)|R.Shoulder;
        if (J!=Near && (Space+Drift*Time<=0 || Space+Drift*Time>Width*2)) continue;
        const double Need=(Other.Velocity|R.Shoulder)+FMath::Max(0.,Drift+2*Space/FMath::Max(Time,double(M.T.ReadTime)));
        Slope=FMath::Max(Slope,FMath::Min(Need/FMath::Max(Speed,1.),2.));
    }
    if ((Move|R.Shoulder)>=Slope*(Move|In)) return Move;
    return (In+R.Shoulder*Slope).GetSafeNormal()*Move.Size();
}

// Use the AI arrival tolerance as the inset on any court. Keep the same
// rectangle for destinations and for motion added after steering.
inline V2 CourtTarget(const FMatch& M, V2 Goal)
{
    const V2 Limit(M.T.Length * .5 - M.T.Decision.ArrivalM, M.T.Width * .5 - M.T.Decision.ArrivalM);
    return {FMath::Clamp(Goal.X, -Limit.X, Limit.X), FMath::Clamp(Goal.Y, -Limit.Y, Limit.Y)};
}

inline V2 CourtVelocity(const FMatch& M, int I, V2 Velocity, float Dt)
{
    if (Dt <= 0) return Velocity;
    const V2 At = M.A[I].P;
    const double Brake = M.Braking(I);
    // Reserve this tick and the stopping distance. A turn can leave an
    // outward component even when the new destination points back in.
    const V2 Stop = At + Velocity * Dt + Velocity.GetSafeNormal()*M.StopDistance(I,Velocity.Size());
    const V2 Safe = CourtTarget(M, Stop);
    if (Safe == Stop) return Velocity;
    auto Limit = [Dt, Brake](double Speed, double Room)
    {
        if (Speed == 0) return 0.;
        const double Sign = FMath::Sign(Speed);
        if (Sign * Room <= 0) return 0.;
        const double Step = Brake * Dt;
        return Sign * FMath::Min(FMath::Abs(Speed), FMath::Sqrt(Step * Step + 2 * Brake * Sign * Room) - Step);
    };
    if ((Stop.X - Safe.X) * Velocity.X > 0) Velocity.X = Limit(Velocity.X, Safe.X - At.X);
    if ((Stop.Y - Safe.Y) * Velocity.Y > 0) Velocity.Y = Limit(Velocity.Y, Safe.Y - At.Y);
    return Velocity;
}
}

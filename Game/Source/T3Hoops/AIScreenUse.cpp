#include "AIScreenUse.h"
#include "Scouting.h"
#include "SetBook.h"
#include "CourtReport.h"
#include "AIAdvantage.h"
#include "AITravel.h"

namespace HoopsAI::ScreenUse
{
static int Partner(const FMatch& G,int S)
{
    const auto& Call=G.Audit.Set;
    if (Call.Trip==G.Id && Call.Phase>=0)
    {
        if (Call.Index==Book::SplitIndex && Call.DoubleCut) return G.Owner;
        const auto& Beat=Book::Sets[Call.Index].Beats[Call.Phase];
        for (int K=0; K<3; ++K)
            if (Call.Slots[K]==S && Beat.Jobs[K].Move==Book::Pick)
                return Call.Slots[Beat.Jobs[K].Partner];
    }
    if (!G.HumanControlled(S)) return G.Owner;
    // A braced human has no route command. Match the pick to the
    // defender whose chase path the human occupies, including a cutter.
    int Best=-1;
    double Score=NearM;
    for (int U:G.Teammates(S))
    {
        const int D=G.A[U].Mark;
        if (G.TeamOf(D)!=1-G.Team || !G.A[U].Free()) continue;
        const V2 To=G.A[S].P-G.A[U].P;
        if (To.Size()>G.T.Partner.SpaceM || (To|Unit(G.Rim(G.Team)-G.A[U].P))<-G.T.Gap) continue;
        const double Dist=Gap(G.A[S].P,G.A[D].P);
        if (Dist<=Score) { Score=Dist; Best=U; }
    }
    return Best;
}

// Route writes a through velocity along this pick's axis. Decide clears
// Arrival on every read, so a different urgent drive cannot inherit it.
static bool Riding(const FMatch& G,const FIntent& N,const FScreenUse& F)
{
    return F.Active(G.Id) && F.User==G.Owner && F.Ball==G.Owner && !F.Reported &&
        !F.Rejected && F.Passed<0 && N.Urgent && N.Run &&
        (Unit(N.Arrival)|F.Axis)>.99999;
}

int HipChaser(const FMatch& G,const FIntent& N)
{
    if (!N.Urgent || !N.Run || N.Arrival.IsNearlyZero() || G.Phase!=EPlay::Carry ||
        !G.IsPlayer(G.Owner) || !G.A[G.Owner].Free()) return -1;
    for (int S:G.Teammates(G.Owner))
    {
        const auto& F=G.Audit.Picks[S];
        if (Riding(G,N,F) && !F.Switched && G.A[G.Owner].Mark==F.Guard &&
            Planted(G,S)) return F.Guard;
    }
    return -1;
}

// Evaluate the last observed defense, including a switching helper. The
// handler heading for a shoulder does not mean a defender will meet it.
bool HasChaser(const FMatch& M,int Setter)
{
    const V2 Plant=M.A[Setter].P;
    const auto& H=M.A[M.Owner];
    const auto& B=M.T.Partner;
    const double Window=B.HipTimeS+M.T.Decision.PerceptionS;
    const V2 Lane=Plant-H.P;
    for (int D:M.RivalOrder(M.Owner))
    {
        const auto& Q=M.A[D];
        if (Q.Down || Q.Stun || Q.Broken || Q.Air) continue;
        const V2 To=Plant-Q.P;
        const double Distance=To.Size();
        if (Distance<=M.T.Gap) return true;
        const double Closing=To|Q.Velocity;
        // A guard shading the ball will move across the screen only once
        // the handler turns. Look for a real matchup in the approach lane.
        if ((Q.Mark==M.Owner || H.Mark==D) && Distance<=NearM &&
            Lane.Size()<=B.SpaceM && Gap(Q.P,H.P)<=M.DefenseRules.EngageM &&
            (To|Lane)>=-M.T.Gap*Lane.Size() &&
            (Closing>=-Distance*M.T.PlantSpeed ||
                (Q.Velocity.Size()<=M.DefenseRules.ShuffleCapMps &&
                 FMath::Abs(Q.Velocity^Lane)>FMath::Abs(Q.Velocity|Lane))) &&
            LineGap(Q.P,H.P,Plant)<=M.BowlRules.ScreenClearM) return true;
        if (Closing < -M.T.PlantSpeed*Distance) continue;
        if (Distance<=M.BowlRules.ScreenClearM ||
            (Closing>0 && LineGap(Plant,Q.P,Q.P+Q.Velocity*Window)<=M.BowlRules.ScreenClearM))
            return true;
    }
    return false;
}

// Once a real pick has planted, follow the original defender through a
// brief hedge. Do not make a new screen eligible from this grace period.
bool StillContested(const FMatch& G,const FMatch& View,int S)
{
    if (HasChaser(View,S)) return true;
    const auto& F=G.Audit.Picks[S];
    if (!F.Active(G.Id))
    {
        // RouteTime starts when a guarded shoulder is chosen. Allow time
        // to brake before Track can register stationary feet.
        const auto& P=G.A[S];
        const auto& B=G.T.Partner;
        const double Age=B.SetFeetS+B.ScreenHoldS-P.RouteTime;
        if (P.Route!=ERoute::Set || Age<0 || Age>=B.HipTimeS ||
            Gap(P.P,View.A[G.Owner].P)>B.SpaceM) return false;
        for (int D:View.RivalOrder(G.Owner))
        {
            const auto& Q=View.A[D];
            if (!Q.Down && !Q.Stun && !Q.Broken && !Q.Air &&
                Gap(Q.P,P.P)<=NearM+HipGapM) return true;
        }
        return false;
    }
    if (F.Ball!=G.Owner || F.User!=G.Owner || F.Rejected ||
        F.Reported || G.Live-F.At>=MaxHoldS) return false;
    const auto& Q=View.A[F.Guard];
    const auto& H=View.A[G.Owner];
    if (Q.Down || Q.Stun || Q.Broken || Q.Air) return false;
    const V2 To=G.A[S].P-Q.P;
    const V2 Lane=G.A[S].P-H.P;
    if (Lane.Size()>View.T.Partner.SpaceM || (Lane|F.Axis)<=0) return false;
    const double Age=G.Live-F.At;
    if (Age<View.T.Partner.ScreenHoldS && To.Size()<=NearM+HipGapM) return true;
    return Riding(G,G.Plans[G.Owner],F) && (Lane|H.Velocity)>0 &&
        Gap(H.P,Q.P)<=View.DefenseRules.EngageM && To.Size()<=NearM+HipGapM;
}

static bool Vacated(const FMatch& G,const FMatch& View,int S,const FScreenUse& F)
{
    const auto& Call=G.Audit.Set;
    return F.User==G.Owner && !F.Human && !F.Switched && F.Result<0 &&
        F.Passed<0 && !G.Plans[S].CalledPick && !G.Plans[S].PickSide &&
        !(Call.Trip==G.Id && Call.Phase>=0 && Call.Index>=0 && Call.Exit==FSetCall::None) &&
        !StillContested(G,View,S);
}

static bool Approaching(const FMatch& G,int S,const FScreenUse& F)
{
    if (F.User!=G.Owner)
    {
        // A cutter can still be accelerating as the standard hold expires.
        // Keep the plant only for a live run that can reach this shoulder
        // inside the same approach cap as a dribble, never for a stopped cut.
        const auto& Call=G.Audit.Set;
        const double Left=ApproachCapS-(G.Live-F.At);
        if (Left<=0 || F.Human || F.Rejected || Call.Trip!=G.Id || Call.Manual ||
            Call.Phase<0 || G.HumanControlled(F.User)) return false;
        const auto& C=G.A[F.User];
        const V2 Hip=G.A[S].P+F.Side*(G.T.Body*.5+HipGapM)-C.P;
        const double Closing=Unit(Hip)|C.Velocity;
        if (!C.Free() || C.Stun || C.Broken || Closing<=G.T.PlantSpeed || (Hip|F.Axis)<=0) return false;
        return AdvanceM(G,F.User,Closing,G.Speed(F.User,C.Sprinting),Left,C.Sprinting)>=Hip.Size();
    }
    const auto& H=G.A[G.Owner];
    if (G.Live-F.At>=ApproachCapS || !H.Free() || H.Committed || F.Rejected ||
        (!G.HumanControlled(G.Owner) && !Riding(G,G.Plans[G.Owner],F))) return false;
    const V2 To=G.A[S].P-H.P;
    const V2 ToHip=To+F.Side*(G.T.Body*.5+HipGapM);
    return To.Size()<=G.T.Partner.SpaceM && (To|F.Axis)>0 &&
        ((Unit(ToHip)|H.Velocity)>.1 ||
         (To.Size()<=G.T.Body*.5+MaxGapM && (F.Axis|H.Velocity)>.1));
}

bool Hold(const FMatch& G,const FMatch& View,int S)
{
    const auto& F=G.Audit.Picks[S];
    if (!F.Active(G.Id) || F.Ball!=G.Owner || F.Reported ||
        F.Human || F.Rejected) return false;
    // Track disarms every unplanted approach before UpdateSet runs. A
    // timed-out script can clear the route later in that very same read.
    if (F.Passed<0) return !Vacated(G,View,S,F) && Approaching(G,S,F);
    if (F.User!=G.Owner || !Planted(G,S) || G.Live-F.Passed>=ChaseS) return false;
    // Let the handler clear the hip before reacting to either navigation.
    // This holds the setter only. The handler can pull up or pass immediately.
    if (F.Result==int(EScreenResult::Under) || F.Result==int(EScreenResult::Over)) return true;
    if (F.Result>=0 || F.Switched || !G.A[G.Owner].Free() || G.A[G.Owner].Committed) return false;
    // Use the original matchup and its delayed motion. A defender who
    // has already cleared the shoulder or peeled away needs no extra hold.
    const auto& Q=View.A[F.Guard];
    const V2 To=G.A[S].P-Q.P;
    if (!Q.Free() || Q.Stun || Q.Broken || (To|F.Axis)<0) return false;
    const float Left=ChaseS-(G.Live-F.Passed);
    if (LineGap({},To,To-Q.Velocity*Left)>NearM) return false;
    // A mark within one step can start chasing during the perception
    // delay. Give the next read time to see that stride.
    return (To|Q.Velocity)>0 || (Q.Mark==G.Owner && To.Size()<=G.BowlRules.ScreenClearM &&
        G.Live-F.Passed<View.T.Decision.PerceptionS);
}

bool Chasing(const FMatch& G,int S,int D)
{
    const auto& F=G.Audit.Picks[S];
    return F.Active(G.Id) && F.Guard==D && F.Ball==G.Owner && !F.Reported &&
        Planted(G,S);
}

// Both events are edge-triggered. Refresh the original participants
// only, never the other wing or the new matchup after a switch.
void OpenPassWindow(FMatch& G,int Setter,int Guard)
{
    if (G.Phase!=EPlay::Carry || !G.IsTeammate(G.Owner,Setter) ||
        G.TeamOf(Guard)!=1-G.Team) return;
    G.RefreshScreenPass(Setter,true);
    const auto& F=G.Audit.Picks[Setter];
    if (F.Active(G.Id) && F.Guard==Guard && F.Ball==G.Owner &&
        G.IsTeammate(G.Owner,F.User) && F.User!=Setter)
        G.RefreshScreenPass(F.User);
}

bool Releasing(const FMatch& G,int Setter)
{
    if (!G.IsTeammate(G.Owner,Setter)) return false;
    const auto& P=G.A[Setter];
    if (G.HumanControlled(Setter)) return P.Velocity.Size()>G.T.PlantSpeed;
    if (P.Route==ERoute::Roll || P.Route==ERoute::Pop) return true;
    // Set plays describe the same exits as a cut into the lane or a
    // relocation to a spot. Ordinary space jobs do not qualify.
    const auto& Call=G.Audit.Set;
    if (Call.Trip!=G.Id || Call.Index<0 || Call.Phase<1 ||
        (P.Route!=ERoute::Backdoor && P.Route!=ERoute::Space)) return false;
    if (Call.Index==Book::SplitIndex && Call.DoubleCut) return false;
    const auto& Prior=Book::Sets[Call.Index].Beats[Call.Phase-1];
    for (int J=0; J<3; ++J)
        if (Call.Slots[J]==Setter && Prior.Jobs[J].Move==Book::Pick) return true;
    return false;
}

static void Report(FMatch& G,int S,FScreenUse& F)
{
    if (F.Reported) return;
    F.Reported=true;
    if (G.Harness)
        COURT_REPORT(TEXT("AI PICK_RESULT id=%d live=%.3f s=%d u=%d d=%d used=%d gap=%.3f result=%d switched=%d reject=%d gain=%.3f"),
            F.Trip,G.Live,S,F.User,F.Guard,int(F.Passed>=0),F.Passed>=0 ? F.Clearance : -1.f,F.Result,
            int(F.Switched),int(F.Rejected),Gap(G.A[F.User].P,G.A[F.Guard].P)-F.Before);
}

void Track(FMatch& G)
{
    for (int S:G.Players())
    {
        auto& F=G.Audit.Picks[S];
        const auto& P=G.A[S];
        const bool Human=G.HumanControlled(S);
        const bool Live=G.Phase==EPlay::Carry && G.IsTeammate(G.Owner,S);
        // Scripted cutters start curling as their AI post settles. Preserve
        // that timing without granting early contact or a ballhandler route.
        const bool Cutter=!Human && Live && P.Route==ERoute::Set &&
            (F.User>=0 ? F.User!=G.Owner : Partner(G,S)!=G.Owner);
        const bool Set=Planted(G,S) || Cutter;
        if (F.User>=0)
        {
            const auto& B=G.A[F.Guard].Bowl;
            if (B.ScreenId==F.Trip && B.ScreenBy==S && B.ScreenLeft>0) F.Result=int(B.ScreenResult);
            const auto& H=G.Audit.Help;
            F.Switched|=H.Id==F.Trip && H.Screen==S && H.Switched;
            const bool Turning=F.ReleaseAt>=0 && !F.Rejected && G.Live-F.ReleaseAt<.55f;
            if (!F.Active(G.Id) || F.Ball!=G.Owner || !Live || F.Human!=Human ||
                (!Set && !Turning && F.Passed<0))
            {
                Report(G,S,F);
                F={};
                continue;
            }
            if (F.Reported)
            {
                // A laid-out guard can still be down after the post pops.
                // Keep the cutter's claim until that screen stops being read.
                if (!Set && !(B.ScreenId==F.Trip && B.ScreenBy==S && B.ScreenLeft>0)) F={};
                continue;
            }
            const V2 Offset=G.A[F.User].P-(F.ReleaseAt>=0 ? F.Plant : P.P);
            const float Hip=FMath::Max(0.,Offset.Size()-G.T.Body*.5);
            if (F.Passed<0 && !F.Rejected && (Offset|F.Axis)>=0 && Hip<=MaxGapM)
            {
                F.Passed=G.Live;
                F.Clearance=Hip;
                OpenPassWindow(G,S,F.Guard);
                if (G.Harness)
                    COURT_REPORT(TEXT("AI PICK_USE id=%d live=%.3f s=%d u=%d d=%d gap=%.3f center=%.3f"),
                        F.Trip,G.Live,S,F.User,F.Guard,Hip,Offset.Size());
            }
            if (F.Passed>=0 ? G.Live-F.Passed>=BurstS :
                G.Live-F.At>=MaxHoldS && !Approaching(G,S,F))
                Report(G,S,F);
            continue;
        }
        if (!Set || (Cutter && (!P.Free() || P.Velocity.Size()>G.T.PlantSpeed)))
        { F.Still=-1; continue; }
        if (F.Still<0) F.Still=G.Live;
        if (Human && G.Live-F.Still<PlantS) continue;
        const int U=Partner(G,S);
        // Track the human's actual hip crossing too. Steering is AI-only.
        if (!G.IsTeammate(S,U)) continue;
        const int D=G.TeamOf(G.A[U].Mark)==1-G.Team ? G.A[U].Mark : G.NearestOpponent(U);
        const auto& Runner=G.A[U];
        F.Trip=G.Id; F.Ball=G.Owner; F.At=G.Live; F.User=U; F.Guard=D; F.Human=Human;
        F.Before=Gap(Runner.P,G.A[D].P);
        const V2 In=Unit(G.Rim(G.Team)-Runner.P);
        F.Axis=Unit(P.P-Runner.P);
        if (F.Axis.IsNearlyZero()) F.Axis=In;
        F.Side=Across(F.Axis);
        if (((G.A[D].P-P.P)|F.Side)>0) F.Side=-F.Side;
        if (G.Harness)
            COURT_REPORT(TEXT("AI PICK_SET id=%d live=%.3f s=%d u=%d d=%d human=%d on=%d range=%.3f"),
                F.Trip,G.Live,S,U,D,int(Human),int(U==G.Owner),Gap(P.P,G.A[D].P));
    }
}

// A guard can drop behind the pick without making contact. Check the
// rim side of both bodies on the approach and again at the actual use.
bool Sagging(const FMatch& M,const FScreenUse& Pick,V2 Plant)
{
    const V2 In=Unit(M.Rim(M.Team)-Plant);
    const V2 Mark=M.A[Pick.Guard].P;
    return Pick.Result<0 && ((Mark-Plant)|In)>M.T.Gap &&
        ((Mark-M.A[Pick.User].P)|In)>M.T.Gap;
}

// Meet the outside shoulder before turning upcourt. A direct line to
// the far side of the gate can cut through the guard or the setter.
static V2 Approach(const FPlanRead& R,const FScreenUse& F,V2 Target)
{
    const auto& M=R.M;
    const V2 Start=R.P.P;
    const V2 Aim=Target-Start;
    double Nearest=UE_BIG_NUMBER;
    for (int D:M.RivalOrder(R.I))
    {
        const auto& Q=M.A[D];
        const V2 Hip=Q.P-Start;
        const double Range=Hip.Size();
        if (Q.Air || Q.Stun || Q.Broken || Q.Down || Q.Bowl.StumbleSpan ||
            Range>=Nearest || (Hip|Aim)<=0) continue;
        const bool Chase=D==F.Guard && !F.Switched && R.P.Mark==D;
        // Leave a little extra space to round a square, planted guard.
        const double Width=M.T.Gap+(Chase ? (Q.Plant>0 ? M.T.Drive.PlantBufferM : 0.) :
            M.T.Drive.HipRoomM);
        if (LineGap(Hip,{},Aim)>=Width) continue;
        const V2 Normal=Unit(Hip);
        V2 Tangent=Across(Normal);
        if ((Tangent|F.Side)<0) Tangent=-Tangent;
        const double Sin=Width/FMath::Max(Width,Range);
        const V2 Around=Tangent*Sin+Normal*FMath::Sqrt(1.-Sin*Sin);
        if ((Around|Aim)<=0) continue;
        Target=Start+Around*Aim.Size();
        Nearest=Range;
    }
    return Target;
}

bool Route(FMatch& G,const FPlanRead& R)
{
    const auto& M=R.M;
    const int I=R.I;
    if (M.Phase!=EPlay::Carry || M.TeamOf(I)!=M.Team || !R.P.Free() ||
        Deadline(M)<=M.T.Shot.DesperationBelowS) return false;
    auto& Body=G.A[I];
    const auto& Script=G.Audit.Set;
    const bool Expired=Body.Route==ERoute::Space && Script.Trip==G.Id && Script.Planted>=0 &&
        (Script.Exit==FSetCall::ShortClock || Script.Exit==FSetCall::Denied);
    if (Body.Route==ERoute::Set || (Expired && G.Audit.Picks[I].Active(G.Id)))
    {
        // Keep the feet down across a script transition, then let the
        // next beat or ordinary PlayScreen own the roll.
        if (!Hold(G,M,I)) return false;
        Body.Route=ERoute::Set;
        G.Plans[I].Target=Body.P;
        Body.RouteTime=FMath::Max(Body.RouteTime,M.T.Partner.ScreenHoldS);
        return true;
    }
    for (int S:M.Teammates(I))
    {
        auto& F=G.Audit.Picks[S];
        if (!F.Active(G.Id) || F.User!=I || F.Reported || F.Ball!=G.Owner) continue;
        if (Vacated(G,M,S,F)) continue;
        const auto& Call=G.Audit.Set;
        // Once the shooter clears the pick, the catch beat chooses the
        // shooting spot. Do not override it with the default rim cut.
        if (F.Passed>=0 && !Call.Manual && I!=M.Owner && Call.Trip==G.Id && Call.Phase>=0 &&
            R.D.ArcShot()>=M.T.Defense.ShooterRange &&
            Book::Sets[Call.Index].Beats[Call.Phase].Trigger==Book::Catch)
            return false;
        if (F.Passed>=0 && Call.Trip==G.Id && Call.Phase>=0 && Call.AwayTarget>=0 &&
            Call.Break!=FSetCall::Curl && Book::Sets[Call.Index].Beats[Call.Phase].Trigger==Book::Catch)
            return false;
        const bool Ball=I==M.Owner;
        if (Ball && (M.Breakaway(I) || R.Delivery().Mandatory)) return false;
        const V2 Plant=F.ReleaseAt>=0 ? F.Plant : G.A[S].P;
        const auto& Q=M.A[F.Guard];
        auto& N=G.Plans[I];
        const V2 In=Unit(R.Hoop-Plant);
        const V2 To=Plant-R.P.P;
        const double Along=To|F.Axis;
        const double Radius=M.T.Body*.5+HipGapM;
        const V2 Gate=Plant+F.Side*Radius;
        if (F.Passed<0 && !F.Rejected && F.Result<0 && Along>Radius && (Q.P-Plant|F.Side)>Radius &&
            (Q.P-R.P.P|F.Axis)>0 && Gap(Q.P,Gate)<M.T.Gap) F.Rejected=true;
        // A helper who seals the approach can stop us short of the gate.
        // Give the show time to recover, then reject a blocked turn.
        if (Ball && F.Passed<0 && !F.Rejected && G.Live-F.At>=M.T.Partner.SetFeetS &&
            Along>Radius && R.P.Velocity.Size()<M.T.PlantSpeed)
            for (int D:M.RivalOrder(I))
            {
                const auto& Help=M.A[D];
                if (D!=F.Guard && Help.Free() && !Help.Stun && !Help.Broken &&
                    Help.Velocity.Size()<=M.DefenseRules.SetSpeedMps &&
                    (Help.P-R.P.P|F.Axis)>0 && LineGap(Help.P,R.P.P,Gate)<M.T.Gap)
                    F.Rejected=true;
            }
        if (Ball && !F.Rejected && F.Passed>=0 && F.Result==int(EScreenResult::Under) &&
            !F.Switched && R.BestShot().Utility>0) return false;
        N.Run=N.Urgent=true;
        if (!Ball) G.A[I].Route=ERoute::Backdoor;
        if (F.Rejected)
            N.Target=M.Bound(R.P.P+In*ExitM-F.Side*ExitM);
        else if (F.Passed<0)
        {
            // Lead through the outside hip. Do not brake at the screen.
            V2 Through=Gate+F.Axis*FMath::Max(Ball ? -Radius : .15,Radius-Along);
            // A fast handler needs an aim point beyond the shoulder. A
            // target on the near side makes steering brake before the gate.
            if (Ball && G.PlayThroughScreens)
                Through=Gate+F.Axis*Radius;
            // A dribble handoff starts beside the setter. Carry the next
            // stride beyond her hip instead of braking on the approach.
            if (Ball && Call.Trip==G.Id && Call.Index==Book::WeaveIndex &&
                (Call.Phase==2 || Call.Phase==4) && G.Live-F.At>=MaxHoldS && Along<NearM &&
                (R.P.Velocity|F.Axis)<M.T.DriveSpeed && M.InFrontcourt(Gate+F.Axis*Radius))
                Through=Gate+F.Axis*FMath::Max(Radius,Radius-Along);
            if (Ball) Through=Approach(R,F,Through);
            // Start turning around the outside shoulder before the hips
            // cross. Taper the lead to zero at the plant so the cutter
            // still has to clear the same physical screen.
            if (!Ball && !F.Switched && Q.Mark!=S && Call.Trip==G.Id && Call.Phase>=0 &&
                Call.Index>=0 && Book::Sets[Call.Index].FlareSpot.Depth>0 &&
                Call.Slots[Book::Post]==I && Sagging(M,F,Plant))
            {
                const double LeadM=FMath::Clamp(Along,0.,M.T.Body*.5);
                Through+=F.Side*LeadM;
            }
            N.Target=M.Bound(Through);
            N.Arrival=F.Axis*M.Speed(I,true);
        }
        else if (F.Result==int(EScreenResult::Under) && !F.Switched)
        {
            N.Target=M.Bound(R.Hoop-In*(M.ThreeLine()+ShowM)+F.Side*ExitM);
        }
        else
        {
            // Curl behind a trailing guard or turn downhill on the switch.
            if (Ball && Gap(R.P.P,R.Hoop)<=M.DunkLimits.RimAttackM) return false;
            // Off the ball, show the passer a target on their side of
            // the rim instead of running behind the post's help defender.
            const V2 ExitSide=!Ball && ((M.A[M.Owner].P-Plant)|F.Side)<0 ? -F.Side : F.Side;
            N.Target=M.Bound(R.Hoop-In*M.T.Gap+ExitSide*(Ball ? ShowM : M.T.Gap));
        }
        return true;
    }
    return false;
}
}

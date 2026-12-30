#include "Match.h"
#include "FirstStep.h"
#include "AIAdvantage.h"
#include "RimProtection.h"
#include "HeroStyle.h"
#include "DunkFlight.h"
#include "PressureSlow.h"
#include "FrameMods.h"
#include "ShotOpenness.h"
#include "AIShotTiming.h"

namespace
{
    // Force falls as speed builds. The unconstrained reference is 8.28 m/s
    // on the ball in BasketballFirst. Speed() still sets actual player caps.
    struct FGroundPush
    {
        double Drive, FreeSpeed;
        double Bonus=0, Age=0;
        static constexpr double Tail=.15;

        FGroundPush(const FMatch& M,int I,bool Turbo,bool Forecast=true)
        {
            const auto& P=M.A[I];
            const double Pace=FMath::Clamp((M.Data[I].Pace-80.)/25.,-1.,1.);
            const double Burst=M.Data[I].Style.Burst;
            const double Build=P.ForwardRig ? -.045 : .015;
            const double Load=FMath::Clamp(1.+Build+.044*Pace+.10*(Burst-1.),.88,1.10);
            const double Effort=P.TurboExhausted() ? .63 : Turbo && P.CanSprint() ? 1. : .84;
            Drive=M.T.SharedReference.MovementAccelMps2*M.RunScale(I)*Load*Effort*M.SeatRules[I].AccelScale;
            // Quicker pickups without raising the speed cap. Reserve the
            // strongest push for the paid launch below.
            Drive*=Turbo ? 1.66 : 1.80;
            FreeSpeed=11.5*M.RunScale(I);
            if (M.FirstStepEnabled && Turbo && P.CanSprint() && !P.TurboExhausted())
            {
                Age=Forecast ? M.ForecastLaunchAge(I) : M.Live-P.LaunchAt;
                if (Age>=0 && Age<FirstStep::End)
                    Bonus=FMath::Clamp(.83+.35*(Burst-1.)+.05*Pace-(P.ForwardRig?.05:0.),.60,1.05);
            }
        }

        double Force(double V,double Elapsed=0) const
        {
            return Drive*FMath::Max(Tail,1.-FMath::Max(0.,V)/FreeSpeed)*(1.+Bonus*FirstStep::Shape(Age+Elapsed));
        }

        // Exact velocity increment for this part of the step. Beyond the
        // ordinary running range, keep some push for special moves.
        double Gain(double V,double Dt) const
        {
            if (Bonus>0) Dt+=Bonus*(FirstStep::Area(Age+Dt)-FirstStep::Area(Age));
            const double Cross=FreeSpeed*(1.-Tail);
            if (V>=Cross) return Tail*Drive*Dt;
            const double Delta=(FreeSpeed-V)*(1.-FMath::Exp(-Drive*Dt/FreeSpeed));
            if (V+Delta<=Cross) return Delta;
            return Cross-V+Tail*Drive*(Dt-BaseTime(V,Cross));
        }

        double BaseTime(double From,double To) const
        {
            if (To<=From) return 0.;
            const double End=FMath::Min(To,FreeSpeed*(1.-Tail));
            const double Ramp=End>From ? FreeSpeed/Drive*FMath::Loge((FreeSpeed-From)/(FreeSpeed-End)) : 0.;
            return Ramp+(To-FMath::Max(From,End))/(Tail*Drive);
        }

        double Time(double From,double To) const
        {
            const double Base=BaseTime(From,To);
            if (!Bonus) return Base;
            // Invert the same integrated drive that advances the motor.
            const double Flat=FMath::Max(0.,FirstStep::Full-Age);
            const double Left=Base-Flat*(1.+Bonus);
            if (Left<=0) return Base/(1.+Bonus);
            const double Taper=FirstStep::End-Age-Flat;
            const double Rate=1.+Bonus*FirstStep::Shape(Age+Flat);
            const double Paid=Taper*(1.+Rate)*.5;
            if (Left>=Paid) return Flat+Taper+(Left-Paid);
            return Flat+2.*Left/(Rate+FMath::Sqrt(Rate*Rate-2.*Bonus*Left/FirstStep::Full));
        }

        double BaseDistance(double From,double To) const
        {
            if (To<=From) return 0.;
            const double End=FMath::Max(From,FMath::Min(To,FreeSpeed*(1.-Tail)));
            const double Ramp=FreeSpeed*(BaseTime(From,End)-(End-From)/Drive);
            return FMath::Max(0.,Ramp)+(To-End)*(To+End)/(2.*Tail*Drive);
        }

        double Distance(double From,double To) const
        {
            if (!Bonus || To<=From) return BaseDistance(From,To);
            const double T=Time(From,To);
            const double Flat=FMath::Max(0.,FirstStep::Full-Age);
            if (T<=Flat) return BaseDistance(From,To)/(1.+Bonus);
            const double End=FMath::Min(T,FirstStep::End-Age);
            const double A=From+Gain(From,Flat), B=From+Gain(From,End);
            // Only the short taper requires numerical integration.
            const double Mid=From+Gain(From,(Flat+End)*.5);
            return BaseDistance(From,A)/(1.+Bonus)+(End-Flat)*(A+4.*Mid+B)/6.+BaseDistance(B,To);
        }
    };

    constexpr double SettleS=.050;
    // Linear braking until the final plant, then a quadratic fall to rest.
    // Integrate over the remaining time so a short input settles exactly
    // instead of creeping forever or stopping at the small-delta threshold.
    double CoastSpeed(double Speed,double Decel,double Dt)
    {
        const double Ease=Decel*SettleS;
        const double Full=FMath::Max(0.,Speed-Ease);
        if (Full>=Decel*Dt) return Speed-Decel*Dt;
        const double Left=Dt-Full/Decel;
        const double Root=FMath::Sqrt(FMath::Min(Speed,Ease))-.5*Decel*Left/FMath::Sqrt(Ease);
        return FMath::Square(FMath::Max(0.,Root));
    }
    double RemainingTime(double V,double Decel)
    {
        return V>=Decel*SettleS ? V/Decel+SettleS : 2.*FMath::Sqrt(V*SettleS/Decel);
    }

    double RemainingDistance(double V,double Decel)
    {
        return V>=Decel*SettleS ? V*V/(2.*Decel)+Decel*SettleS*SettleS/6. :
            V*RemainingTime(V,Decel)/3.;
    }
}

bool FMatch::FirstStepReady(int I,double SpeedSquared,bool WasRunning) const
{
    const auto& P=A[I];
    if (!WasRunning && FirstStep::Ready(Live-P.LaunchAt,SpeedSquared)) return true;
    // A transfer can end above the standing-start threshold, or inside
    // the previous sprint's cooldown. Give that last plant one drive.
    // A won read must play its bonus stride before free steering resumes.
    constexpr float PushWindow=.12f;
    return Phase==EPlay::Carry && I==Owner && P.Free() && !P.Post.Active && !P.DeadDribble &&
        P.LaunchAt<P.CrossExitAt &&
        HoopsAI::RecentCrossExit(*this,I,PushWindow+(P.Read.Won ? T.BonusStepS : 0.f));
}

float FMatch::ForecastLaunchAge(int I) const
{
    if (!FirstStepEnabled) return -1;
    const auto& P=A[I];
    // A gather integrates the same run from pickup to each sample. Advancing
    // the launch age again (or re-checking eligibility at the new speed)
    // leaves unpaid distance for the final, sometimes fractional, step.
    if (P.Lay && P.LeadTurbo) return P.LeadLaunchAge;
    return FirstStepReady(I,P.Velocity.SizeSquared(),P.Sprinting) ? 0.f : Live-P.LaunchAt;
}

double FMatch::Acceleration(int I,bool Turbo,double SpeedMps) const
{
    return FGroundPush(*this,I,Turbo).Force(SpeedMps);
}

double FMatch::PushTime(int I,double From,double To,bool Turbo) const
{
    return FGroundPush(*this,I,Turbo).Time(FMath::Max(0.,From),To);
}

double FMatch::PushDistance(int I,double From,double To,bool Turbo) const
{
    return FGroundPush(*this,I,Turbo).Distance(FMath::Max(0.,From),To);
}

double FMatch::PushSpeed(int I,double Entry,double Cap,double Seconds,bool Turbo) const
{
    const FGroundPush Push(*this,I,Turbo);
    // Keep the ordinary lane estimate for tactical reads. During a paid
    // gather we need the physical distance at every tick, including the
    // launch taper and the split step just before takeoff.
    if (Turbo && A[I].Lay && A[I].LeadTurbo)
        return FMath::Min(Cap,Entry+Push.Gain(Entry,Seconds));
    if (Seconds>=Push.Time(Entry,Cap)) return Cap;
    double V=FMath::Min(Cap,Entry+Push.Force(Entry)*Seconds);
    for (int K=0;K<3;++K)
        V=FMath::Clamp(V+(Seconds-Push.Time(Entry,V))*Push.Force(V),Entry,Cap);
    return V;
}

double FMatch::PushTravelTime(int I,double Entry,double Cap,double Distance,bool Turbo,bool Gather) const
{
    const FGroundPush Push(*this,I,Turbo);
    const double ToCap=Push.Distance(Entry,Cap);
    if (Distance>=ToCap) return Push.Time(Entry,Cap)+(Distance-ToCap)/Cap;
    double V=FMath::Min(Cap,FMath::Sqrt(Entry*Entry+2.*Push.Force(Entry)*Distance));
    // Solve with the acceleration at the speed in question. A driver
    // arriving after First Step has decayed no longer has launch force.
    for (int K=0;K<3;++K)
    {
        const double At=Gather && Push.Bonus ? Push.Time(Entry,V) : 0.;
        V=FMath::Clamp(V+(Distance-Push.Distance(Entry,V))*Push.Force(V,At)/FMath::Max(.001,V),Entry,Cap);
    }
    return Push.Time(Entry,V);
}

double FMatch::Braking(int I) const
{
    // Keep the calibrated change in load per inch, including at both
    // ends of the roster. Limit the resulting motor, never the height.
    const int Inches=Data[I].CourtInches();
    const double Size=Inches>0 ? (Inches-69.)/15. : .45;
    const double Stop=Data[I].Style.Stop;
    const double Pace=FMath::Clamp((Data[I].Pace-80.)/25.,-1.,1.);
    const double Load=.185*Size+(A[I].ForwardRig ? .04 : 0.);
    // Aim for a half-second stop from a full sprint on the 3v3 court.
    const double Brake=BrakeMps2*RunScale(I)*2.8;
    return Brake*FMath::Max(.5,1.045-Load+.025*Pace+.065*(Stop-1.));
}

static double DirectionChangeLimit(const FMatch& M,int I)
{
    return M.SlowMps2*M.RunScale(I)*1.55;
}

double FMatch::PlantBrake(int I,double AgainstMps) const
{
    const double Plant=1.+.50*FMath::SmoothStep(.35,1.6,AgainstMps);
    return Braking(I)*Plant;
}

double FMatch::ReverseTime(int I,double AwayMps) const
{
    // A full opposing stride crosses zero without the neutral coast's eased tail.
    if (AwayMps<=0.) return 0.;
    return AwayMps/FMath::Min(DirectionChangeLimit(*this,I),PlantBrake(I,Speed(I)));
}

double FMatch::StopTime(int I,double SpeedMps,double EndMps) const
{
    const double Brake=Braking(I), End=FMath::Max(0.,EndMps);
    return SpeedMps>End ? RemainingTime(SpeedMps,Brake)-RemainingTime(End,Brake) : 0.;
}

double FMatch::StopDistance(int I,double SpeedMps,double EndMps) const
{
    const double Brake=Braking(I), End=FMath::Max(0.,EndMps);
    return SpeedMps>End ? RemainingDistance(SpeedMps,Brake)-RemainingDistance(End,Brake) : 0.;
}

V2 FMatch::Motor(int I,V2 Previous,V2 Desired,float Dt) const
{
    return Motor(I,Previous,Desired,Dt,Desired.SizeSquared()>FMath::Square(Speed(I)+1.e-5));
}

V2 FMatch::Motor(int I,V2 Previous,V2 Desired,float Dt,bool Turbo) const
{
    if (Dt<=0) return Previous;
    const double SpeedMps=Previous.Size();
    if (Desired.IsNearlyZero())
        return SpeedMps>0 ? Previous*(CoastSpeed(SpeedMps,Braking(I),Dt)/SpeedMps) : V2::ZeroVector;

    const double Pressure=PressureSlow(*this,I);
    Desired*=Pressure;
    const V2 Change=Desired-Previous;
    const double Gap=Change.Size();
    if (Gap<=1.e-8) return Desired;
    const FGroundPush Push(*this,I,Turbo,false);
    const double Into=-(Previous|Change)/Gap;
    double MaxChange;
    if (Into>0)
    {
        // A reversal has to pay for forward momentum before accelerating
        // away. Allow the lateral part of a cut to turn more quickly.
        // Only deliberate opposing input gets a firmer plant. Keep coasting
        // and ordinary perpendicular cuts on their existing brake curves.
        const double Against=-(Previous|Desired)/SpeedMps;
        const double Limit=FMath::Min(DirectionChangeLimit(*this,I),PlantBrake(I,Against)*SpeedMps/Into);
        MaxChange=Limit*Dt;
        if (Into<MaxChange)
            MaxChange=Into+Pressure*Push.Gain(0.,Dt-Into/Limit);
    }
    else
        MaxChange=Pressure*Push.Gain(-Into/Pressure,Dt);

    // Full strides follow the same curve used by the planning helpers.
    // Dampen small steering corrections and changes of stick pressure.
    const auto& S=T.SharedReference;
    const auto& Style=Data[I].Style;
    const double Rate=1.-FMath::Exp(-S.MovementDampingPerS*Dt*(Into>0 ? Style.Stop : Style.Burst));
    const double Damped=MaxChange*FMath::Tanh(Gap*Rate/FMath::Max(MaxChange,1.e-8));
    const double Demand=Desired.Size()/FMath::Max(.01,Speed(I,Turbo)*Pressure);
    const double Full=Into>0 ? 0. : FMath::SmoothStep(.8,1.,Demand);
    const double Step=Gap<=S.MovementSmallDeltaMps*RunScale(I)*Rate ? MaxChange :
        FMath::Lerp(Damped,MaxChange,Full);
    return Gap<=Step ? Desired : Previous+Change*(Step/Gap);
}

void FMatch::Turn(FHooper &P, V2 Aim, float Dt,int Slot) const
{
    if ((P.Hold && P.Finish==EFinish::StepBack) || P.P == Aim || P.Reach || P.Air || P.Lock || P.CrossAge)
        return;
    double Yaw = FMath::RadiansToDegrees(FMath::Atan2(P.Face.Y, P.Face.X));
    double To = FMath::RadiansToDegrees(FMath::Atan2(Aim.Y - P.P.Y, Aim.X - P.P.X));
    if (Slot==INDEX_NONE)
        for (int I=0;I<PlayerCount();++I)
            if (&A[I]==&P) { Slot=I; break; }
    const double Rate=TurnRate(Slot)*Dt;
    P.Face = V2(1, 0).GetRotated(Yaw + FMath::Clamp(FMath::UnwindDegrees(To - Yaw), -Rate, Rate));
}

// The tap threshold stays absolute. Only timed shots move their automatic
// release with the authored target. Dunks and layups retain MaxHold.
static bool TimedJump(EFinish Finish)
{
    return Finish==EFinish::Jumper || Finish==EFinish::Fade || Finish==EFinish::StepBack;
}

float FMatch::ShotTarget(int I, float RangeM) const
{
    const auto& P=A[I];
    if (P.Finish==EFinish::StepBack && !Ultimate && HumanControlled(I))
        if (const auto* Step=T.StepBacks.Find(P.MoveClip)) return Step->ShotReleaseS;
    if (P.Lay || P.Finish==EFinish::StepBack || Ultimate)
        return T.Perfect;
    if ((SeatRules[I].ShootingWindowScale || HumanGreens(I)) && P.Finish==EFinish::Jumper)
    {
        const float Range=RangeM>=0 ? RangeM : float(V2::Distance(P.P,Rim(TeamOf(I))));
        if (BeyondThree(Range,P.P.Y))
        {
            const float Difficulty=FMath::Clamp((75.f-ZoneRating(I,Range,P.P.Y,false))/40.f,0.f,1.f);
            if (Difficulty>0) return T.Perfect+P.PostTurnS-.12f*Difficulty;
        }
    }
    // Match the two-handed Push tier in skillForm.ts. Stretch the gather
    // and meter together without widening the timing tolerance.
    if (P.Finish==EFinish::Jumper && Data[I].Range<50)
        return T.Perfect+.25f;
    const float Target=T.Perfect+P.PostTurnS;
    const auto Release=Data[I].Style.Release;
    if (Release==FHeroStyle::Quick) return Target-.10f;
    if (Release==FHeroStyle::Midrange)
    {
        const float Range=RangeM>=0 ? RangeM : float(V2::Distance(P.P,Rim(TeamOf(I))));
        if (Range>T.Close && !BeyondThree(Range,P.P.Y)) return Target-4.f/60.f;
    }
    return Target;
}

float FMatch::ShotLimit(int I) const
{
    return TimedJump(A[I].Finish) ? ShotTarget(I)+ShotHalfSpan : T.MaxHold;
}

bool FMatch::InContestRange(int I,int J,V2 At,float Radius,EFinish Finish) const
{
    const double Above=FMath::Max(0.,ReleaseOffset(I,Finish).Z-AirHeight(A[J]));
    return V2::DistSquared(At,A[J].P)+Above*Above<=Radius*Radius && Facing(A[J],At);
}

bool FMatch::MidrangeFade(int I,V2 From) const
{
    if (Ultimate || Data[I].Style.Release!=FHeroStyle::Midrange) return false;
    const float Range=V2::Distance(From,Rim(TeamOf(I)));
    return Range>T.Close && !BeyondThree(Range,From.Y);
}

FShotGrade FMatch::Grade(int I, V2 From, EFinish Finish, float Hold, float Press,
                         bool Contest, const ShotOpenness::FRead* Open, bool ProjectedCatch) const
{
    FShotGrade G;
    auto &S = T.SharedReference;
    auto &D = Data[I];
    const V2 Hoop = Rim(TeamOf(I));
    V2 To = Hoop - From;
    float Range = To.Size();
    bool Lay = Finish == EFinish::Lay || Finish == EFinish::Putback;
    bool Fade = Finish == EFinish::Fade;
    bool Dunk = Finish == EFinish::Auto || Finish == EFinish::Power;
    // Behind the rim the straight lines continue to the baseline. Do not
    // wrap the arc back inwards at the two ends of the corner stripes.
    const bool BehindRim = CornerThreeM > 0 && Hoop.X * To.X < 0;
    const float ZoneRange = BehindRim ? FMath::Min(Range, ThreeLine()) : Range;
    G.Points = Value(ZoneRange, Lay || Dunk, To.Y);
    if (Dunk)
    {
        G.Pct = T.MaxMake;
        return G;
    }
    using EBand = FShotGrade::EBand;
    // Graded openness (BASKETBALL_FIRST.md, 18 Dec). One read and one set of windows for every shot.
    const ShotOpenness::FRead Read = Open ? *Open : ShotOpenness::Assumed(*this, I, From, Contest);
    float Timing = 0;
    if (!Lay)
    {
        const auto W = ShotOpenness::Windows(*this, I, Read, Range, From.Y);
        const float Offset = Hold - W.TargetS;
        Timing = ShotOpenness::TimingPct(W, Offset);
        G.Band = Timing > 0 ? EBand::Perfect : Timing == 0 ? EBand::Good : Offset < 0 ? EBand::Early : EBand::Late;
    }
    G.Rating = (Lay || Range <= T.Close ? D.Finish : D.Range) + (A[I].Hot ? T.RailBoost : 0);
    if (!Ultimate)
    {
        const int Zone=ZoneRating(I,ZoneRange,From.Y,Lay);
        const bool Close=Lay || Range<=T.Close;
        const bool Catch=Finish==EFinish::Jumper && (ProjectedCatch || HoopsAI::CatchGather(*this,I));
        const float Adjustment=D.Ratings().ShotAdjustment(Close,Catch,
            FMath::Clamp(Read.Team,0.f,1.f),Clock<=3.f);
        G.Rating=FMath::Clamp(Zone+(A[I].Hot ? T.RailBoost : 0)+Adjustment,0.f,100.f);
    }
    if(Passives && I==Owner && IsTeammate(I,Passer) && Data[Passer].SkillKit()=="Skill_Skyline_Feed" && A[I].Caught<=1.5) G.Rating+=8;
    if(Passives && D.SkillKit()=="Skill_Glass_Comet" && Live-BoardAt<=2 && !Lay) G.Rating+=10;
    if(Passives && D.SkillKit()=="Skill_Skywire" && Clock<=4 && (Lay || Range<=T.Close)) G.Rating+=12;
    if((D.SkillKit()=="Skill_Fault_Line" || D.SkillKit()=="Skill_Lantern_Drop") && A[I].Buff && (Lay ||
        Range<=T.Close)) G.Rating+=10;
    // The scoring stripe determines points and shot zone. Moving it out
    // must not give every shooter another 75 cm of penalty-free range.
    const float DeepStart = FMath::Min(T.Arc, ThreeLine());
    G.Deep = Ultimate ? T.Deep * FMath::Max(0.f,Range-T.Arc) :
        T.Deep * D.Ratings().DeepScale() * FMath::Max(0.f,Range-DeepStart-((Lay || Dunk) ? 0.f : SeatRules[I].DeepExtraM));
    float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Abs(To.GetSafeNormal().X)));
    G.Bank = (!Lay && !Fade && D.ReplacesMove == "Jumper:Bank" && Range >= S.ShotBankDistanceM[0] &&
                       Range <= S.ShotBankDistanceM[1] && Angle >= S.ShotBankAngleDeg[0] &&
                       Angle <= S.ShotBankAngleDeg[1]);
    const float LayBase=S.ShotLayBasePct;
    const float LayScale=S.ShotLayScale;
    const float FadePenalty = !Ultimate && A[I].OrdinaryFade() ? T.FadePenalty : T.FadeSpecialPenalty;
    const float FadeCost = Fade ? FadePenalty * (MidrangeFade(I,From) ? .5f : 1.f) : 0.f;
    float Chance = Lay ? LayBase + LayScale * G.Rating -
                             S.ShotLayPerM * FMath::Max(0.f, Press - S.ShotLayDistanceM)
                       : T.BaseMake + T.RatingScale * G.Rating +
                             Timing -
                             G.Deep - FadeCost + (G.Bank ? S.ShotBankPct : 0);
    // Eclipse, Long Shadow and containment are folded into the graded team contest.
    float Penalty=Read.Penalty();
    // Scale the actual defensive pressure, never the distance or release timing.
    if (Lay)
        Penalty*=FMath::Clamp(S.ShotLayContestMax-S.ShotLayContestSlope*(ZoneRating(I,Range,From.Y,Lay)-S.ShotLayContestPivot),
            S.ShotLayContestMin,S.ShotLayContestMax);
    // A strong contest at the rim should separate finishers even after timing.
    if (Lay && !Ultimate && Read.Team>.5f)
    {
        const float Strength=FMath::Clamp((Read.Team-.5f)*2.f,0.f,1.f);
        const float Skill=FMath::Clamp((ZoneRating(I,Range,From.Y,Lay)-50.f)/40.f,0.f,1.f);
        Penalty+=Strength*(15.f-9.f*Skill);
    }
    if (Penalty > 0 && ShotOpenness::Assist(*this,I)==ShotOpenness::EAssist::Human) Penalty*=.75f;
    if (Lay && !Ultimate)
    {
        const auto& Rules=SeatRules[I];
        if (Rules.ShotMode==2) Chance+=Rules.ShotPower;
        if (Rules.ShotMode==1 || Rules.ShotMode==3)
            Penalty=FMath::Max(0.f,Penalty-Rules.ShotPower);
    }
    if (!Ultimate && !Dunk && (Lay || Range<=T.Close)) Chance+=SeatRules[I].CloseBonus;
    if (!Ultimate && SeatRules[I].ShotMode==5 && A[I].DirectionLocked && Finish==EFinish::Jumper)
        Chance+=SeatRules[I].ShotPower;
    if (Fade && !Ultimate) Chance+=SeatRules[I].FadeBonus;
    if (Read.WideOpen) Chance+=ShotOpenness::WideOpenPct;
    G.Pct = FMath::Clamp(Chance - Penalty, T.MinMake, Lay ? S.ShotLayMaxPct : T.MaxMake);
    // Apply after timing and rating bonuses so even a perfect release needs
    // separation. Grade is shared by the planner, live dial and actual shot.
    if (G.Points == T.Outside && Read.Band == ShotOpenness::EBand::Contested)
    {
        // The HUD calls a full-strength contest (Team >= 1) smothered.
        const float Pressure = FMath::Clamp((Read.Team - .5f) * 2.f, 0.f, 1.f);
        const float Scale = FMath::Lerp(.50f, .22f, Pressure);
        G.Pct = FMath::Max(T.MinMake, G.Pct * Scale);
    }
    else if (!Lay && !Dunk && Range>T.Close && !Ultimate && Read.Team>.5f)
    {
        // A hand in the shooting pocket should force difficult two-point
        // jumpers even when the defender misses the ball.
        const float Pressure=FMath::Clamp((Read.Team-.5f)*2.f,0.f,1.f);
        G.Pct=FMath::Max(T.MinMake,G.Pct*(1.f-.50f*Pressure));
    }
    if (A[I].TurboExhausted()) G.Pct=FMath::Max(T.MinMake,G.Pct-5.f);
    G.Pct=FMath::Min(G.Pct,ShotOpenness::MakeLimit(*this,G.Points,Read));
    return G;
}

FVector FMatch::Arc(V2 From, V2 To, float U, bool Dunk, bool Lay, bool GlassBank) const
{
    U = FMath::Clamp(U, 0.f, 1.f);
    if (Dunk && Phase==EPlay::Dunk && !Ultimate && DunkTrack())
    {
        const double At=U*DunkTrack()->Contact;
        const FVector Socket=DunkTrack()->Ball(DunkStart,DunkDir,A[Owner].ForwardRig,At,From)+FVector(DunkEntryOffset(At),0);
        auto Point=Alley.Valid() ? Alley.Flight(At,AlleyRules,Socket) : Socket;
        if (Alley.RimFeed()) return Point;
        if (At>DunkTrack()->Takeoff+1.e-6 && (!Alley.Valid() || At>=Alley.Apex))
        {
            const auto Flight=DunkFlight::Path(*this);
            const auto* K=DunkTrack();
            const FVector Plant=K->Ball(DunkStart,DunkDir,A[Owner].ForwardRig,K->Takeoff,From)+FVector(DunkEntryOffset(K->Takeoff),0);
            if (!Alley.Valid())
            {
                auto BallPath=Flight;
                BallPath.Start=Plant.Z;
                Point=BallPath.Point(V2(Plant),To,At);
            }
            else Point.Z=Flight.Height(At);
        }
        return Point;
    }
    const float TravelU=Dunk && Phase==EPlay::Dunk && (!Ultimate || SwingUltimate()) ? DunkProgress(U) : U;
    V2 Point = FMath::Lerp(From, To, TravelU);
    if (Dunk)
    {
        const auto Flight=Phase==EPlay::Dunk ? DunkFlight::Path(*this) :
            DunkFlight::FPath{0,1,T.Hand,T.RimHeight,V2::Distance(From,To)};
        return FVector(Point,Flight.Height(U*Flight.Contact));
    }
    float High = FMath::Lerp(T.Hand, T.RimHeight, U) +
                 (T.ShotLift + (GlassBank ? T.BankLift : 0)) * FMath::Sin(PI * U);
    if (Lay)
        High = U < .52f ? FMath::Lerp(T.Hand, T.RimHeight + .45f, FMath::Sin(U / .52f * PI * .5f))
                        : T.RimHeight + .45f * (1 - FMath::Square((U - .52f) / .48f));
    if (GlassBank)
    {
        V2 GlassPoint = To + V2(Team ? -1 : 1, 0) * .45;
        Point =
            U < .75f ? FMath::Lerp(From, GlassPoint, U / .75f) : FMath::Lerp(GlassPoint, To, (U - .75f) * 4);
    }
    return FVector(Point, High);
}

float FMatch::ArcApex(float ReleaseZ, float Lift) const
{
    // Arc plus a release socket: Z(U) = ReleaseZ + Rise*U + Hump*sin(pi*U).
    const double Rise = T.RimHeight - ReleaseZ, Hump = T.ShotLift + Lift;
    double Top = FMath::Max<double>(ReleaseZ, T.RimHeight);
    if (Hump > 0 && FMath::Abs(Rise) <= PI * Hump)
    {
        const double U = FMath::Acos(-Rise / (PI * Hump)) / PI;
        Top = FMath::Max(Top, ReleaseZ + Rise * U + Hump * FMath::Sin(PI * U));
    }
    return float(Top);
}

float FMatch::ShapeLift(int I, float ReleaseZ, EShotShape Shape) const
{
    if (Shape == EShotShape::Plain)
        return 0;
    const float Target = JumperApex(I) + (AboveJumperM);
    if (ArcApex(ReleaseZ, 0) >= Target)
        return 0;
    // Keep the upper bound so the peak never lands below the target.
    float Low = 0, High = 8;
    for (int Half = 0; Half < 32; ++Half)
    {
        const float Mid = (Low + High) * .5f;
        (ArcApex(ReleaseZ, Mid) >= Target ? High : Low) = Mid;
    }
    return High;
}

FVector FMatch::ShotArc(int I, V2 From, V2 To, float U, bool Lay, bool GlassBank, EShotShape Shape, FVector Socket) const
{
    U = FMath::Clamp(U, 0.f, 1.f);
    if (Shape == EShotShape::Plain || Shape == EShotShape::Fade)
    {
        FVector Point = Arc(From, To, U, false, Lay, GlassBank) + Socket * (1 - U);
        // Both block prediction and live flight use this path. Preserve the
        // release socket and rim height while lifting the middle by 30 cm.
        if (Shape == EShotShape::Fade && !Lay && MidrangeFade(I,From))
            Point.Z += .30f * FMath::Sin(PI * U);
        return Point;
    }
    FVector Point = Arc(From, To, U, false, false, GlassBank) + Socket * (1 - U);
    Point.Z += ShapeLift(I, T.Hand + Socket.Z, Shape) * FMath::Sin(PI * U);
    return Point;
}

float FMatch::OrbitalLift(float At) const
{
    const auto& D = Data[Caller];
    const float Release = Duration - D.UltimateFlightS + D.UltimateApexReleaseS;
    const float Span = At < Release ? D.UltimateApexReleaseS : Duration - Release;
    const float U = FMath::Clamp((At-Release)/FMath::Max(.01f,Span),-1.f,1.f);
    return OrbitalJumpM * (1.f-U*U);
}

FVector FMatch::OrbitalBall(float At) const
{
    // The leap keeps its authored lift. From the release at its top, the ball flies the shot arc.
    const auto &D = Data[Caller];
    const float Drift = Duration - D.UltimateFlightS, Top = 2.2f + OrbitalJumpM;
    const V2 Spot = OrbitalSpot();
    if (At < Drift)
        return FVector(FMath::Lerp(Origin, Spot, At / Drift), 2.2f);
    const float Fly = FMath::Clamp((At - Drift - D.UltimateApexReleaseS) /
        FMath::Max(.01f, D.UltimateFlightS - D.UltimateApexReleaseS), 0.f, 1.f);
    if (Fly <= 0)
        return FVector(Spot, 2.2f + OrbitalLift(At));
    return ShotArc(Caller, Spot, Goal, Fly, false, false, EShotShape::AtLeastJumper, FVector(0, 0, Top - T.Hand));
}

float FMatch::OrdinaryOpen(const FHooper& P) const
{
    return FMath::Max(0.f,T.BlockStart-OrdinaryPad()-FrameMods(P.ForwardRig).BlockEarlyS);
}

float FMatch::OrdinaryReach(int J) const
{
    const float Reach=T.Reach+OrdinaryExtraReach()+T.BlockScale*Data[J].Block+T.BlockPowerScale*Data[J].Power+FrameMods(A[J].ForwardRig).BlockReachM;
    return Reach*(1.f+SeatRules[J].BlockPower);
}

float FMatch::ContestShortfall(int Defender,float Raw) const
{
    return FMath::Max(0.f,Raw-FrameMods(A[Defender].ForwardRig).ContestVerticalM);
}

float FMatch::HandGap(int J, const FHooper &Q, FVector Before, FVector AfterBall, bool Fade, float &Gap) const
{
    if (!CanSeeShooter(Q)) { Gap=UE_BIG_NUMBER; return Gap; }
    float Reach = OrdinaryBlock(Q) ? OrdinaryReach(J) :
        T.Reach + T.BlockScale * Data[J].Block + T.BlockPowerScale * Data[J].Power;
    if(Q.RearClaw) Reach+=Data[J].MoveReachM;
    if (Q.TurboExhausted()) Reach*=.8f;
    // The forecast and live palm sweep both have to reach the drifting
    // release. A well timed jump can still get there. Keep special counters.
    if (Fade)
        Reach *= OrdinaryBlock(Q) && A[Owner].OrdinaryFade() ? T.FadeReach : T.FadeSpecialReach;
    Reach*=FMath::Max(0.f,1-Legs.ReachLoss*BlockLoad(Q));
    FVector Hand(Q.P + Q.Face * T.HandOffset, T.Hand + AirHeight(Q));
    Hand.Z+=FMath::Clamp(FMath::Max(Before.Z,AfterBall.Z)-Hand.Z,0.,double(RimProtection::Extension(*this,J,Q)));
    Gap = FMath::PointDistToSegment(Hand, Before, AfterBall);
    return Gap - Reach;
}

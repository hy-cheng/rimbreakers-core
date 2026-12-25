#include "LightsOut.h"
#include "DunkFlight.h"
#include "Match.h"

namespace LightsOut
{
struct FSample { FVector Root,Ball; };
struct FClip
{
    const TCHAR* Name;
    const FSample* Rig[2];
    int Last;
    FSample Sample(bool Forward,double Time) const
    {
        const double SampleFrame=FMath::Clamp(Time*30.,0.,double(Last));
        const int K=int(SampleFrame);
        const auto& A=Rig[Forward][K];
        const auto& B=Rig[Forward][FMath::Min(K+1,Last)];
        return {FMath::Lerp(A.Root,B.Root,SampleFrame-K),FMath::Lerp(A.Ball,B.Ball,SampleFrame-K)};
    }
};
struct FVariant
{
    FClip Bridge;
    const TCHAR* Dunk;
    double Start,End,Right,Forward;
    double Near=0,Far=0,MinScale=0,MaxScale=0;
};
#include "LightsOutTracks.inl"
#include "DoubleTakeTracks.inl"
static_assert(UE_ARRAY_COUNT(Variants)==UE_ARRAY_COUNT(DaniVariants));

static bool HasVariant(int Index)
{
    return Index>=PowerDunks::Count && Index<PowerDunks::Count+int(UE_ARRAY_COUNT(Variants)) &&
        PowerDunks::Timing(Index);
}

static const FVariant& Variant(int Index,bool Dani)
{
    return (Dani ? DaniVariants : Variants)[Index-PowerDunks::Count];
}

// Tala's air switch (Animator 19) owns the last 14 frames before rim contact.
// Gameplay keeps the dunk track's flight and ball; the clip is root locked.
static const FName AirSwitchClip(TEXT("UL_Tala_AirSwitch"));
constexpr double AirSwitchS=14/30.;

// Clip-local time inside the switch window, or a negative value outside it.
static double AirSwitchAge(int Index,double Age,bool Dani)
{
    if (Dani) return -1;
    const auto& V=Variant(Index,Dani);
    const double Release=V.End+PowerDunks::Timing(Index)->Contact;
    const double Start=FMath::Max(V.End,Release-AirSwitchS);
    // Gameplay seeks the release on float M.Duration, which can round just under the
    // double contact time. Close the window a tenth of a millisecond early so release
    // always hands back to the dunk track.
    return Age>=Start && Age<Release-1.e-4 ? Age-(Release-AirSwitchS) : -1;
}

// Clamp the actual gather to the selected dunk's range. Only the residual
// belongs to the adjustable drive (Tala) or bridge (Dani).
static double Correction(const FVariant& V,const PowerDunks::FTiming& Track,double Distance)
{
    const double Remaining=FMath::Sqrt(Distance*Distance-V.Right*V.Right)-V.Forward;
    return Remaining-FMath::Clamp(Remaining,Track.NearM,Track.FarM);
}

}

double DunkFlight::UltimateGather(const FMatch& M)
{
    using namespace LightsOut;
    const int Index=M.LastDunk[M.Owner];
    const auto& K=*PowerDunks::Timing(Index);
    const auto& V=Variant(Index,M.Data[M.Caller].UltimatePrimary=="UpAndUnder");
    const double Range=V2::Distance(M.A[M.Owner].FinishOrigin,M.Rim(M.Team));
    const double Remaining=FMath::Sqrt(FMath::Max(0.,Range*Range-V.Right*V.Right))-V.Forward;
    return FMath::Clamp(Remaining,K.NearM,K.FarM);
}

namespace LightsOut
{
bool Eligible(int Index,double Distance,bool Dani)
{
    if (!HasVariant(Index)) return false;
    const auto* T=PowerDunks::Timing(Index);
    const auto& V=Variant(Index,Dani);
    if (FCString::Strcmp(T->Clip,V.Dunk) || Distance<V.Right || T->Weight<=0) return false;
    if (Dani)
    {
        if (Distance>=V.Near && Distance<=V.Far) return true;
        // A strides forward, B can plant back, C must keep its backward gather.
        const double Travel=V.Forward-UL_Dani_DoubleTake.Sample(false,V.Start).Root.Y;
        const double Ratio=1.+Correction(V,*T,Distance)/Travel;
        return Ratio>=V.MinScale && Ratio<=V.MaxScale;
    }
    const double Drive=V.Forward-UL_Tala_Shammgod.Sample(false,DriveStart).Root.Y;
    const double Scale=1.+Correction(V,*T,Distance)/Drive;
    return Scale>=.35 && Scale<=1.55;
}

bool ShammgodFits(double Distance)
{
    for (int N=0;N<int(UE_ARRAY_COUNT(Variants));++N)
        if (Eligible(PowerDunks::Count+N,Distance)) return true;
    return false;
}

bool DoubleTakeFits(double Distance)
{
    for (int N=0;N<int(UE_ARRAY_COUNT(DaniVariants));++N)
        if (Eligible(PowerDunks::Count+N,Distance,true)) return true;
    return false;
}

float Contact(int Index,bool Dani)
{
    return Variant(Index,Dani).End+PowerDunks::Timing(Index)->Contact;
}

void Follow(FMatch& M,float Before,float Age)
{
    if (Age<FollowStart) return;
    auto& H=M.A[M.Owner];
    const float End=M.Data[M.Owner].UltimateRelayS;
    if (Before>=End) return;
    if (!M.Opponents(M.Owner).Contains(H.TargetMark)) return;
    if (Before<FollowStart)
    {
        auto& Q=M.A[H.TargetMark];
        Q.Cancel();
        Q.Air=Q.Arm=Q.Stun=Q.Whiff=0;
        Q.NormalJump=Q.Roof=Q.RearClaw=false;
        Q.Face=Q.FinishAxis=-H.FinishAxis;
        Q.FinishOrigin=Q.P;
        Q.FinishClip=FollowClip;
        Q.Velocity={};
    }
    if (!ensureMsgf(M.Opponents(M.Owner).Contains(H.TargetMark),
        TEXT("Lights Out lost follow target actor=%d"),M.Owner)) return;
    auto& Q=M.A[H.TargetMark];
    Q.FinishAge=FMath::Min(Age,End)-FollowStart;
    const double SampleFrame=FMath::Clamp(Q.FinishAge*30.,0.,double(UE_ARRAY_COUNT(FollowRoot)-1));
    const int K=int(SampleFrame);
    const FVector At=FMath::Lerp(FollowRoot[K],FollowRoot[FMath::Min(K+1,int(UE_ARRAY_COUNT(FollowRoot))-1)],SampleFrame-K);
    const V2 Delta=Q.FinishOrigin+V2(Q.Face.Y,-Q.Face.X)*At.X+Q.Face*At.Y-Q.P;
    Q.FinishLift=At.Z;
    M.MoveBy(H.TargetMark,Delta,Delta.Size());
    if (Age>=End) Q.FinishClip=NAME_None;
}

void Launch(FMatch& M)
{
    auto& P=M.A[M.Owner];
    const bool Dani=M.Data[M.Owner].UltimatePrimary=="UpAndUnder";
    const double Distance=V2::Distance(M.Origin,M.Goal);
    // 20 Dec (director, 3v3): a person's press fires anywhere inside the arc. Where no Lights Out finish fits,
    // or Ankle Tax has no defender to break, it plays the plain Ultimate dunk instead.
    const bool Press=M.PressAnywhere(M.Owner);
    if (Press && !Dani && !M.Opponents(M.Owner).Contains(P.TargetMark))
    {
        P.FinishClip=NAME_None;
        P.FinishAge=P.FinishLift=0;
        P.TargetMark=INDEX_NONE;
        M.Duration=M.T.DunkTime;
        P.FinishLand=M.Duration+M.T.LandingBlend;
        return;
    }
    double Weights[UE_ARRAY_COUNT(Variants)]{};
    for (int N=0;N<int(UE_ARRAY_COUNT(Variants));++N)
    {
        const int Index=N+PowerDunks::Count;
        if (Eligible(Index,Distance,Dani)) Weights[N]=PowerDunks::Timing(Index)->Weight;
    }
    int& Last=M.LastDunk[M.Owner];
    const int Pick=M.FinishHistory.Pick(Weights,UE_ARRAY_COUNT(Weights),M.DunkRolls,
        [](int N){return PowerDunks::ClipName(PowerDunks::Count+N);});
    if (Pick<0 && (Press || !ensureMsgf(false,TEXT("No Lights Out finish at %.3fm seed=%d"),Distance,M.Audit.Seed)))
    {
        // Double Take launches at the press: keep the tell's clock; ReleaseUltimate times the plain dunk.
        if (Dani && Press)
        {
            P.FinishClip=NAME_None;
            P.FinishAge=P.FinishLift=0;
            P.TargetMark=INDEX_NONE;
            return;
        }
        // The charge has already been spent. Finish on the generic Ultimate
        // dunk arc without indexing an absent bridge or forcing a reaction.
        UE_LOG(LogTemp,Warning,TEXT("Using standard Ultimate dunk actor=%d live=%.3f"),M.Owner,M.Live);
        P.FinishClip=NAME_None;
        P.FinishAge=P.FinishLift=0;
        P.TargetMark=INDEX_NONE;
        M.Duration=M.T.DunkTime;
        P.FinishLand=M.Duration+M.T.LandingBlend;
        return;
    }
    Last=PowerDunks::Count+Pick;
    M.FinishHistory.Record(PowerDunks::ClipName(Last));
    const auto& V=Variant(Last,Dani);
    const auto& Track=*PowerDunks::Timing(Last);
    if (!Dani) M.Duration=Contact(Last,false);
    P.FinishLand=V.End+Track.Land;
    P.FinishOrigin=M.Origin;
    P.FinishAxis=(M.Goal-M.Origin).GetSafeNormal().GetRotated(
        FMath::RadiansToDegrees(FMath::Asin(V.Right/Distance)));
    P.FinishAge=0;
    P.FinishClip=Dani ? UL_Dani_DoubleTake.Name : UL_Tala_Shammgod.Name;
    Seek(M,M.Owner,0);
}

bool DribbleRoot(FName Clip,bool Forward,double Time,FVector2D& RightForwardM)
{
    // Gameplay 9 reuses the dribble portion of Tala's Ultimate as a Signature Move.
    // Read only: Lights Out playback above is unchanged.
    if (Clip!=FName(UL_Tala_Shammgod.Name)) return false;
    const FVector Root=UL_Tala_Shammgod.Sample(Forward,Time).Root-UL_Tala_Shammgod.Sample(Forward,0).Root;
    RightForwardM=FVector2D(Root.X,Root.Y);
    return true;
}

float LocalTime(int Index,float Age,bool Dani)
{
    if (!ensureMsgf(HasVariant(Index),TEXT("Missing Lights Out playback index=%d"),Index)) return Age;
    const auto& V=Variant(Index,Dani);
    if (const double Switch=AirSwitchAge(Index,Age,Dani); Switch>=0) return float(Switch);
    return Age>=V.End ? Age-V.End : Age>=V.Start ? Age-V.Start : Age;
}

void Seek(FMatch& M,int I,float Time)
{
    auto& P=M.A[I];
    if (P.FinishClip.IsNone()) return;
    if (!ensureMsgf(HasVariant(M.LastDunk[I]),TEXT("Lost Lights Out track actor=%d index=%d"),I,M.LastDunk[I]))
    {
        P.FinishClip=NAME_None;
        P.FinishLift=0;
        P.FinishLand=M.Duration+M.T.LandingBlend;
        return;
    }
    const bool Dani=M.Data[I].UltimatePrimary=="UpAndUnder";
    const auto& Intro=Dani ? UL_Dani_DoubleTake : UL_Tala_Shammgod;
    const auto& V=Variant(M.LastDunk[I],Dani);
    const auto& Track=*PowerDunks::Timing(M.LastDunk[I]);
    const V2 Dir=P.FinishAxis, Right(Dir.Y,-Dir.X), Rim=M.Rim(M.TeamOf(I));
    const double CorrectionM=Correction(V,Track,V2::Distance(P.FinishOrigin,Rim));
    const auto World=[&](FVector Local)
    {
        return FVector(P.FinishOrigin+Dir*Local.Y+Right*Local.X,Local.Z);
    };
    FVector Feet, Ball;
    if (Time<V.End)
    {
        const bool Bridge=Time>=V.Start;
        const auto& Clip=Bridge ? V.Bridge : Intro;
        P.FinishClip=Clip.Name;
        const auto Sample=Clip.Sample(P.ForwardRig,Bridge ? Time-V.Start : Time);
        FVector Base=Bridge ? Intro.Sample(P.ForwardRig,V.Start).Root : FVector::ZeroVector;
        const double Forward=(Base+Sample.Root).Y;
        if (Dani && Bridge)
        {
            // Scale the bridge's own eased displacement, including the negative
            // C gather. The opening and the shared dunk keep their original keys.
            Base.Y+=CorrectionM*FMath::Clamp(Sample.Root.Y/(V.Forward-Base.Y),0.,1.);
        }
        else if (!Dani && Time>DriveStart)
        {
            const double Start=Intro.Sample(P.ForwardRig,DriveStart).Root.Y;
            Base.Y+=CorrectionM*FMath::SmoothStep(Start,V.Forward,Forward);
        }
        Feet=World(Base+Sample.Root);
        Ball=World(Base+Sample.Ball);
    }
    else
    {
        P.FinishClip=AirSwitchAge(M.LastDunk[I],Time,Dani)>=0 ? AirSwitchClip : FName(Track.Clip);
        const double At=Time-V.End;
        const V2 From=Rim-Dir*Track.RimM;
        const V2 Gather=P.FinishOrigin+Right*V.Right+Dir*(V.Forward+CorrectionM);
        Feet=Track.World(From,Dir,P.ForwardRig,At)+FVector((Gather-From)*Track.OriginWeight(At),0);
        Ball=Track.Ball(From,Dir,P.ForwardRig,At,Gather);
    }
    if (Dani && M.TeamSize==3 && M.Phase==EPlay::Dunk && I==M.Owner)
    {
        // The fake must be judged at the captured feet. After the bite,
        // carry more of the chosen dunk's travel on the grounded drive.
        // Remove the extra displacement on the track's own contact blend.
        const auto& U=M.Data[I].UltimateTiming;
        const double Plant=V.End+Track.Takeoff;
        if (Time>U.FakePeak && Time<V.End+Track.Contact)
        {
            const V2 From=Rim-Dir*Track.RimM;
            const V2 Gather=P.FinishOrigin+Right*V.Right+Dir*(V.Forward+CorrectionM);
            const V2 Launch=V2(Track.World(From,Dir,P.ForwardRig,Track.Takeoff))+Gather-From;
            const double Extra=FMath::Max(0.,V2::Distance(Launch,Rim)-2.15);
            const double Drive=FMath::SmoothStep(double(U.HalfSpinStart),Plant,double(Time));
            // Even a short bridge needs a lateral escape. Slip past the
            // jumping defender's hip before accelerating into the lane.
            const double Settle=1.-FMath::SmoothStep(double(U.StepThrough),Plant,double(Time));
            const double Wrap=FMath::SmoothStep(U.FakePeak,U.PivotPlant,Time)*Settle;
            const double Burst=FMath::SmoothStep(U.HalfSpinStart,U.StepThrough,Time)*Settle;
            const double Advance=Extra*Drive*Track.OriginWeight(Time-V.End)+
                FMath::Max(0.,.48-.24*Extra)*Burst;
            const V2 Lane=(Rim-P.FinishOrigin).GetSafeNormal();
            V2 Shift=(Rim-Launch).GetSafeNormal()*Advance+V2(Lane.Y,-Lane.X)*(.78*Wrap);
            if (Time>U.HalfSpinStart && Time<Plant)
            {
                // The second jumper can cut straight across the wrap. Use
                // positions captured at the fake, never moving targets.
                const V2 Fake=V2(World(Intro.Sample(P.ForwardRig,U.FakePeak).Root));
                const V2 Side(Lane.Y,-Lane.X);
                bool OnBall=false,Help=false;
                for (int J : M.Opponents(I))
                {
                    const auto& Q=M.A[J];
                    const V2 Gap=Q.FinishOrigin-Fake;
                    // The paired clip clears just before the final plant.
                    // Retain only landings aimed at this same fake.
                    if (Q.FinishClip!=U.Reaction &&
                        !(Q.FinishClip.IsNone() && Time+UE_KINDA_SMALL_NUMBER>=U.FakePeak+U.ReactionLand &&
                          Q.FinishLand==U.ReactionLand && Q.FinishAge+UE_KINDA_SMALL_NUMBER>=Q.FinishLand &&
                          (Gap+Q.FinishAxis*Gap.Size()).Size()<.001)) continue;
                    const double Along=Gap|Lane,Across=Gap|Side;
                    OnBall|=Gap.Size()<.70;
                    Help|=Along>0 && Along<1.3 && Across>.75 && Across<2.25;
                }
                if (OnBall && Help)
                {
                    // Borrow travel from the approach without changing
                    // takeoff, ball contact, or the chosen dunk track.
                    const V2 AtPlant=Launch+(Rim-Launch).GetSafeNormal()*Extra;
                    const double Room=FMath::Max(0.,(AtPlant-V2(Feet)-Shift)|Lane);
                    const double Push=FMath::SmoothStep(double(U.HalfSpinStart),U.HalfSpinStart+.27,double(Time));
                    Shift+=(Lane-Side*.13)*(FMath::Min(.79,.8*Room)*Push);
                }
            }
            // The lateral step must not turn a legal dunk into an arc
            // violation. Trim only the extra movement at a tight corner.
            if (Time<Plant && M.InsideDunkArc(V2(Feet)) && !M.InsideDunkArc(V2(Feet)+Shift))
            {
                double In=0,Out=1;
                for (int N=0;N<12;++N)
                {
                    const double Mid=(In+Out)*.5;
                    (M.InsideDunkArc(V2(Feet)+Shift*Mid) ? In : Out)=Mid;
                }
                Shift=Shift*In;
            }
            Feet+=FVector(Shift,0);
            Ball+=FVector(Shift,0);
        }
    }
    P.FinishAge=Time;
    P.FinishLift=Feet.Z;
    P.Face=Dir;
    const V2 Delta=V2(Feet)-P.P;
    M.MoveBy(I,Delta,Delta.Size());
    if (M.Phase==EPlay::Dunk || (Dani && M.Phase==EPlay::Tell)) { M.Ball=V2(Ball); M.Z=Ball.Z; }
}
}

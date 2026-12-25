#include "PowerDunks.h"
#include "Match.h"
#include "PosterPair.h"
#include "LightsOut.h"
#include "AITravel.h"

namespace PowerDunks
{
#include "DunkTracks.inl"

void FLimits::Load(float Radius)
{
    ExpandedM=Radius;
    const TCHAR* Section=TEXT("DunkLimits");
    GConfig->GetBool(Section,TEXT("Enabled"),Enabled,GGameIni);
    GConfig->GetFloat(Section,TEXT("PowerM"),PowerM,GGameIni);
    GConfig->GetFloat(Section,TEXT("FreeBigM"),FreeBigM,GGameIni);
    GConfig->GetFloat(Section,TEXT("FreeSmallM"),FreeSmallM,GGameIni);
    GConfig->GetFloat(Section,TEXT("RimAttackM"),RimAttackM,GGameIni);
    GConfig->GetFloat(Section,TEXT("MidDriveM"),MidDriveM,GGameIni);
    GConfig->GetFloat(Section,TEXT("EuroTravelM"),EuroTravelM,GGameIni);
    GConfig->GetFloat(Section,TEXT("FrontGuardM"),FrontGuardM,GGameIni);
    GConfig->GetInt(Section,TEXT("LongRating"),LongRating,GGameIni);
    GConfig->GetArray(Section,TEXT("LongClip"),LongClips,GGameIni);
    GConfig->GetArray(Section,TEXT("GroundClip"),GroundClips,GGameIni);
}

const FTiming* Timing(int Index)
{
    return Index>=Count && Index<Count+int(UE_ARRAY_COUNT(Tracks)) ? &Tracks[Index-Count] : nullptr;
}

int TrackFor(FName Clip,double Distance)
{
    for (int K=0; K<int(UE_ARRAY_COUNT(Tracks)); ++K)
        if (Clip==FName(Tracks[K].Clip) && Tracks[K].Weight>0 &&
            Distance>=Tracks[K].NearM-1.e-6 && Distance<=Tracks[K].FarM+1.e-6) return Count+K;
    return -1;
}

float PowerRadius(float Base)
{
    for (const auto& Track : Tracks)
        if (Track.Weight>0) Base=FMath::Max(Base,float(Track.FarM));
    return Base;
}

FName ClipName(int Index)
{
    if (const auto* Track=Timing(Index)) return FName(Track->Clip);
    return Index>=0 && Index<Count ? FName(Takes[Index].Clip) : NAME_None;
}

int Pick(double Angle,double Speed,double Distance,const FFinishHistory& History,FRandomStream& Stream,
         bool LegacyPair,bool Protected,const TFunction<bool(const FTiming&)>& Eligible)
{
    double Weights[Count+UE_ARRAY_COUNT(Tracks)]{};
    const int Size=LegacyPair ? int(UE_ARRAY_COUNT(PosterPair::Takes)) : int(UE_ARRAY_COUNT(Weights));
    for (int I=0; I<Size; ++I)
    {
        const auto* Track=Timing(I);
        const auto* Pair=LegacyPair ? &PosterPair::Takes[I] : nullptr;
        if (Pair && Protected && I!=3) continue;
        const double Near=Pair?Pair->NearM:Track?Track->NearM:Takes[I].NearM;
        const double Far=Pair?Pair->FarM:Track?Track->FarM:Takes[I].FarM;
        double Weight=Pair?Pair->Weight:Track?Track->Weight:Takes[I].Weight;
        if (Distance<Near-1.e-6 || Distance>Far+1.e-6 || Weight<=0) continue;
        if (Eligible && (!Track || !Eligible(*Track))) continue;
        // Use authored approach preferences without excluding a valid start distance.
        if (Pair) Weight/=1+FMath::Square((Angle-Pair->Angle)/25.);
        else if (!Track && (FMath::Abs(Angle-Takes[I].Angle)>Takes[I].Tolerance ||
            Speed<Takes[I].Slow || Speed>Takes[I].Fast)) Weight*=.5;
        Weights[I]=Weight;
    }
    return History.Pick(Weights,Size,Stream,[LegacyPair](int K)
    {
        return LegacyPair ? PosterPair::Clip(K,true,false) : ClipName(K);
    },LegacyPair);
}

FVector FTiming::World(FVector2D Start,FVector2D Dir,bool Forward,double Time,bool Block) const
{
    const auto Point=Root(Forward,Time,Block);
    const auto Face=Block ? Dir.GetRotated(Yaw) : Dir;
    const FVector2D Right(Face.Y,-Face.X);
    const auto Base=Block ? Start+Dir*PairOrigin.Y+FVector2D(Dir.Y,-Dir.X)*PairOrigin.X : Start;
    return FVector(Base+Face*Point.Y+Right*Point.X,Point.Z+(Block?PairOrigin.Z:0));
}

FVector FTiming::Ball(FVector2D Start,FVector2D Dir,bool Forward,double Time,FVector2D Origin) const
{
    const double Frame=FMath::Clamp(Time*30.,0.,double(LastFrame));
    const int K=int(Frame);
    const auto* Socket=Rig[Forward].Socket;
    const FVector Point=FMath::Lerp(Socket[K],Socket[FMath::Min(K+1,LastFrame)],Frame-K);
    const auto Gather=(Origin-Start)*OriginWeight(Time);
    return FVector(Start+Gather+Dir*Point.Y+FVector2D(Dir.Y,-Dir.X)*Point.X,Point.Z);
}
}

void FMatch::SetDunkEntry()
{
    DunkEntrySpeed=0;
    if (!DunkTrack() || FName(DunkTrack()->Clip)!="Dunk_C") return;
    const float SpeedIn=float(A[Owner].Velocity|DunkDir);
    if (SpeedIn>=T.DriveSpeed) DunkEntrySpeed=SpeedIn;
}

// The C track starts from rest. A direct running entry carries the
// incoming speed to lift, then sheds only the extra distance by the
// authored pairing marker. Root and held socket share this translation.
V2 FMatch::DunkEntryOffset(double At) const
{
    const auto* Track=DunkTrack();
    if (!Track || DunkEntrySpeed<=0 || At>=Track->Impact) return {};
    const double Ground=FMath::Min(At,Track->Takeoff);
    const double Forward=Track->Root(A[Owner].ForwardRig,Ground).Y;
    return DunkDir*((DunkEntrySpeed*Ground-Forward)*Track->OriginWeight(At));
}

void FMatch::SetDunkLimits(bool Enabled)
{
    DunkLimits.Enabled=Enabled;
    T.DunkRadius=Enabled ? FMath::Min(DunkLimits.PowerM,DunkLimits.ExpandedM) : DunkLimits.ExpandedM;
    if (!Enabled) AlleyRules.MaxLobMps=17;
}

bool FMatch::Driving(int I,const FCommands& C) const
{
    const V2 Dir=(Rim(Team)-A[I].P).GetSafeNormal();
    return C.Move.Size()>=.45 && (C.Move.GetSafeNormal()|Dir)>=.6 && (A[I].Velocity|Dir)>=T.DriveSpeed;
}

bool FMatch::LongDunkLane(int I) const
{
    if (FMath::Max(Data[I].Finish,Data[I].Power)<DunkLimits.LongRating) return false;
    if (Open(I)) return true;
    // A trailing defender can be inside Open's endpoint buffer. Both
    // opponents must be behind the gather and outside the swept lane.
    const V2 From=A[I].P, To=Rim(Team);
    for (int J:RivalOrder(I))
        if (((A[J].P-From)|(To-From))>=0 ||
            FMath::PointDistToSegment(FVector(A[J].P,0),FVector(From,0),FVector(To,0))<=T.Lane)
            return false;
    return true;
}

// An LT+X Signature dunk's own track beyond PowerM (Dunk_H, Dunk_I) over an open lane, or -1.
int FMatch::SigLongDunk(int I) const
{
    if (!InsideDunkPlant(A[I].P)) return INDEX_NONE;
    const auto L=SigSlots(I);
    if (L.X!=SigMoves::EMove::Dunk || !Open(I)) return -1;
    return PowerDunks::TrackFor(SigMoves::ClipFor(L.XId,NAME_None),V2::Distance(A[I].P,Rim(TeamOf(I))));
}

int FMatch::PickLongDunk(int I,FRandomStream& Stream) const
{
    if (!InsideDunkPlant(A[I].P)) return INDEX_NONE;
    return PowerDunks::Pick(0,A[I].Velocity.Size(),V2::Distance(A[I].P,Rim(Team)),FinishHistory,Stream,
        false,false,[&](const PowerDunks::FTiming& K){return DunkLimits.LongClips.Contains(K.Clip);});
}

// Turbo drive rule (design/live/CONTROLS.md, 18 Dec). One definition for humans and the AI.
// A breakaway has no defender between the handler and the rim: no standing rival is within
// the open gap of the ball, and none is both up the drive line and about as close to the rim
// as the ball (within the open gap of the handler's own distance), so none can contest the
// finish. A guard level with the ball or beside it, a defender already back toward the rim,
// and a chaser close enough to contest all leave the normal half-court and transition reads
// in charge. A far-side chaser who projects ahead on the drive line but is well farther from
// the rim does not (critic r12 8372910e seed 73 trip 17).
bool FMatch::Breakaway(int I) const
{
    const V2 From=A[I].P, To=Rim(Team);
    const double Reach=V2::Distance(From,To)+T.OpenGap;
    for (int J:RivalOrder(I))
    {
        const V2 Off=A[J].P-From;
        if (A[J].Down) continue;
        if (Off.Size()<=T.OpenGap || ((Off|(To-From))>=0 && V2::Distance(A[J].P,To)<Reach))
            return false;
    }
    return true;
}

// Inside the paint, turbo held while moving or steering toward the rim is a rim attack.
// A breakaway is one without turbo unless the stick turns away, and so is a player's press
// already buffered as a rim attack. X then gives a dunk or a layup, never a pull-up.
bool FMatch::DownhillEuro(int I) const
{
    // Reserve two advancing steps plus the final .6 m to the rim.
    const auto& H=A[I];
    const int Side=TeamOf(I);
    const V2 To=Rim(Side)-H.P;
    const double Range=To.Size();
    if (Range<2.2 || To.X*(Side ? -1. : 1.)<.5*Range) return false;
    const double Closing=(H.Velocity|To)/Range;
    return Closing>=FMath::Max(T.DriveSpeed,2.75f) && Closing>=.75*H.Velocity.Size()
        && H.Velocity.X*(Side ? -1. : 1.)>=1.5;
}

EMidDrive FMatch::MidRangeDrive(int I,const FCommands& C) const
{
    if (!DunkLimits.Enabled || !C.Turbo || A[I].Fuel<=0 || C.Special || C.Post || !Driving(I,C))
        return EMidDrive::None;
    const V2 From=A[I].P, To=Rim(TeamOf(I))-From;
    if (To.Size()<=DunkLimits.RimAttackM || To.Size()>DunkLimits.MidDriveM) return EMidDrive::None;
    for (int J:Opponents(I))
    {
        const V2 Gap=A[J].P-From;
        if (!A[J].Down && Gap.Size()<=DunkLimits.FrontGuardM && (Gap|To.GetSafeNormal())>=.6*Gap.Size())
            return EMidDrive::Contact;
    }
    if (MayDunk(I) && A[I].Fuel>=T.DunkCost && (Data[I].Finish>=80 || Data[I].Power>=75) && Open(I))
        return EMidDrive::Running;
    return DownhillEuro(I) ? EMidDrive::Euro : EMidDrive::Contact;
}

float FMatch::LeadDistance(EMidDrive Route,float Range) const
{
    if (Route==EMidDrive::None) return 0;
    const float FinishM=Route==EMidDrive::Euro ? DunkLimits.EuroTravelM : T.LayTravel;
    return FMath::Max(0.f,Range-.6f-FinishM);
}

float FMatch::LeadSeconds(int I,EMidDrive Route,float Range,bool* Paid) const
{
    if (Paid) *Paid=false;
    const float Lead=LeadDistance(Route,Range);
    if (Lead>0 && !HumanControlled(I) && !Basics)
    {
        bool Burn=false;
        const float Seconds=HoopsAI::ApproachTime(*this,I,Route,Lead,Burn);
        if (Paid) *Paid=Burn;
        return Seconds;
    }
    return Lead/FMath::Max(T.DriveSpeed,float(Speed(I,true)));
}

bool FMatch::AttackingRim(int I,const FCommands& C) const
{
    const V2 To=Rim(Team)-A[I].P;
    if (To.Size()>DunkLimits.RimAttackM) return MidRangeDrive(I,C)!=EMidDrive::None;
    const V2 Dir=To.GetSafeNormal();
    const bool Toward=(C.Move.Size()>=.45 && (C.Move.GetSafeNormal()|Dir)>=.6) ||
                      (C.Move.Size()<.45 && (A[I].Velocity|Dir)>=T.DriveSpeed);
    const bool Away=C.Move.Size()>=.45 && (C.Move.GetSafeNormal()|Dir)<0;
    // A player's X buffered as a rim attack (RimPress, set in Act) stays one through the drive
    // and the release, even if a chaser draws level or turbo is let go, until the stick turns
    // away (critic r12 8372 surge: a chaser drew level during the buffered drive and the
    // release picked a jumper).
    const bool Latched=Owner==I && A[I].RimPress!=0;
    return (C.Turbo && Toward) || (!Away && (Latched || Breakaway(I)));
}

// Whether a rim attack finishes now or keeps driving to its finish. A dunk the picker
// already grants goes now. A layup goes where its gather ends at the rim, unless an open
// dunk is still ahead. A handler who is not closing on the rim (under drive speed and not
// pushing the stick at an open rim) finishes where they are.
bool FMatch::FinishNow(int I,const FCommands& C) const
{
    if (MidRangeDrive(I,C)!=EMidDrive::None || !AttackingRim(I,C)) return true;
    const EFinish Kind=Choose(I,C);
    if (Kind!=EFinish::Lay) return true;
    const V2 To=Rim(Team)-A[I].P, Dir=To.GetSafeNormal();
    const double D=To.Size();
    // A stick still driving at an open rim is closing on it while the run builds to drive speed
    // (critic r13 d819ced1 wing: RT+X at 4.61 m and 1.47 m/s laid it up from there). Contested
    // or not pushing at the rim, a handler under drive speed finishes where they are.
    const bool Pushing=C.Move.Size()>=.45 && (C.Move.GetSafeNormal()|Dir)>=.6 && Open(I);
    if (!Pushing && (A[I].Velocity|Dir)<T.DriveSpeed) return true;
    const bool Big=Data[I].Finish>=80 || Data[I].Power>=75;
    const double FreeM=Big ? DunkLimits.FreeBigM : DunkLimits.FreeSmallM;
    if (TeamSize==3 && !Basics && !HumanControlled(I) && !MayDunk(I))
        return D<=HoopsAI::LayReach(*this,I,A[I].Velocity,LayTiming.ShortS)+.6;
    return D<=T.LayTravel+.6 && !(Open(I) && D>FreeM);
}

// A strong finisher can rise off two feet. A deliberate retreat still
// requests a step-back, and the long-launch rules remain separate.
bool FMatch::PaintDunk(int I,const FCommands& C) const
{
    if (TeamSize!=3 || !MayDunk(I) || !InsideDunkPlant(A[I].P)) return false;
    const V2 To=Rim(Team)-A[I].P;
    // MayDunk includes wide-open forwards. Let a forward stick request
    // the take during acceleration. Fuel still determines power vs auto.
    const bool Paid=C.Turbo && Data[I].Finish>=65 && A[I].Fuel>=T.DunkCost;
    if (!Paid && FMath::Max(Data[I].Finish,Data[I].Power)<80 &&
        !(C.Turbo && C.Move.Size()>=.45 && (C.Move.GetSafeNormal()|To.GetSafeNormal())>=.6 && Open(I))) return false;
    return To.Size()<=T.DunkRadius &&
        (C.Move.Size()<T.StepStickMinimum || (C.Move.GetSafeNormal()|To.GetSafeNormal())>T.StepAwayDot);
}

bool FMatch::CanPowerDunk(int I,const FCommands& C) const
{
    const auto& P=A[I];
    if (!MayDunk(I) || !InsideDunkPlant(P.P) || !C.Turbo || P.Fuel<T.DunkCost) return false;
    const V2 To=Rim(Team)-P.P;
    if (!DunkLimits.Enabled)
        return To.Size()<=T.DunkRadius && C.Move.Size()>=.2 && (C.Move|To)>0;
    if (PaintDunk(I,C)) return true;
    if (!Driving(I,C)) return false;
    if (To.Size()<=T.DunkRadius) return true;
    if (C.SigHeld && SigLongDunk(I)>=0 && P.Fuel>=T.DunkCost+SigSlots(I).Cost) return true;
    if (To.Size()>DunkLimits.ExpandedM || !LongDunkLane(I)) return false;
    auto PreviewRolls=DunkRolls;
    return PickLongDunk(I,PreviewRolls)>=0;
}

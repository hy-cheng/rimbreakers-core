#include "ContextPicker.h"
#include "Scouting.h"
#include "FrameMods.h"
#include "CourtReport.h"

namespace SigMoves
{
namespace
{
struct FRow
{
    ESpot Spot=ESpot::Perimeter;
    EFamily Family=EFamily::Dribble;
    ETake Take=ETake::Auto;
    float Weight=1;
    float HandleSlope=0, PowerSlope=0, FinishSlope=0;  // Per rating point above 60.
    float MinSpeed=0, MaxSpeed=100;                    // m/s.
    float CloseScale=1, OpenScale=1;                   // Mark within CloseM, or not.
    float MismatchScale=1;
};
struct FTuning
{
    float MaxShare=.35f;
    int ShareSample=6;          // Committed decisions before MaxShare applies.
    bool NoRepeat=true;
    float RimM=3, PostMinM=2, PostMaxM=4.5f, CloseM=1.8f, HipDot=.35f, BackDot=-.3f;
    int MismatchPower=10, MismatchInches=3;
    float SigBonus=.5f;         // A post family with a Post Signature Move equipped.
    TArray<FRow> Rows;
};

ESpot ParseSpot(const FString& S)
{
    if (S==TEXT("Rim")) return ESpot::Rim;
    if (S==TEXT("Post")) return ESpot::Post;
    if (S==TEXT("Drive")) return ESpot::Drive;
    if (S==TEXT("Transition")) return ESpot::Transition;
    return ESpot::Perimeter;
}
EFamily ParseFamily(const FString& S)
{
    for (int F=1;F<int(EFamily::Count);++F)
        if (S==FamilyName(EFamily(F))) return EFamily(F);
    return EFamily::None;
}

const FTuning& Tuning()
{
    static const FTuning Table=[]
    {
        FTuning Out;
        auto Read=[](const TCHAR* Key,float& Value)
        {
            if (GConfig) GConfig->GetFloat(TEXT("ContextDribble"),Key,Value,GGameIni);
        };
        Read(TEXT("MaxShare"),Out.MaxShare);
        Read(TEXT("RimM"),Out.RimM);
        Read(TEXT("PostMinM"),Out.PostMinM);
        Read(TEXT("PostMaxM"),Out.PostMaxM);
        Read(TEXT("CloseM"),Out.CloseM);
        Read(TEXT("HipDot"),Out.HipDot);
        Read(TEXT("BackDot"),Out.BackDot);
        Read(TEXT("SigBonus"),Out.SigBonus);
        if (GConfig)
        {
            GConfig->GetInt(TEXT("ContextDribble"),TEXT("ShareSample"),Out.ShareSample,GGameIni);
            GConfig->GetBool(TEXT("ContextDribble"),TEXT("NoRepeat"),Out.NoRepeat,GGameIni);
            GConfig->GetInt(TEXT("ContextDribble"),TEXT("MismatchPower"),Out.MismatchPower,GGameIni);
            GConfig->GetInt(TEXT("ContextDribble"),TEXT("MismatchInches"),Out.MismatchInches,GGameIni);
        }
        for (const FString& Line : Detail::Lines(TEXT("ContextDribble"),TEXT("Option")))
        {
            const auto R=Detail::Row(Line);
            FRow Row;
            Row.Spot=ParseSpot(R.FindRef(TEXT("Spot")));
            Row.Family=ParseFamily(R.FindRef(TEXT("Family")));
            if (Row.Family==EFamily::None) continue;
            if (Row.Family==EFamily::Dribble)
            {
                Row.Take=ParseTake(R.FindRef(TEXT("Take")));
                if (Row.Take==ETake::Auto) continue;
            }
            Row.Weight=Detail::Number(R,TEXT("Weight"),1);
            Row.HandleSlope=Detail::Number(R,TEXT("HandleSlope"),0);
            Row.PowerSlope=Detail::Number(R,TEXT("PowerSlope"),0);
            Row.FinishSlope=Detail::Number(R,TEXT("FinishSlope"),0);
            Row.MinSpeed=Detail::Number(R,TEXT("MinSpeed"),0);
            Row.MaxSpeed=Detail::Number(R,TEXT("MaxSpeed"),100);
            Row.CloseScale=Detail::Number(R,TEXT("CloseScale"),1);
            Row.OpenScale=Detail::Number(R,TEXT("OpenScale"),1);
            Row.MismatchScale=Detail::Number(R,TEXT("MismatchScale"),1);
            Out.Rows.Add(Row);
        }
        if (Out.Rows.IsEmpty())
        {
            // Shipped table, kept only so a missing ini still follows DRIBBLE_FEEL.md.
            using ES=ESpot;
            using EF=EFamily;
            auto Add=[&](ES S,EF F,ETake T,float W){ FRow Row; Row.Spot=S; Row.Family=F; Row.Take=T; Row.Weight=W; Out.Rows.Add(Row); };
            for (ETake T : {ETake::Quick,ETake::Hesitation,ETake::Between,ETake::Behind,ETake::Back,ETake::DoubleCross,ETake::Sig})
                Add(ES::Perimeter,EF::Dribble,T,1);
            Add(ES::Perimeter,EF::Jab,ETake::Auto,.6f);
            for (EF F : {EF::PostUp,EF::PowerDribble,EF::DropStep,EF::PumpFake,EF::UpAndUnder,EF::Hook,EF::PowerLay,EF::ShoulderBump,EF::Finish})
                Add(ES::Rim,F,ETake::Auto,1);
            Add(ES::Rim,EF::Dribble,ETake::Spin,.6f);
            for (EF F : {EF::PostUp,EF::PowerDribble,EF::DropStep,EF::PumpFake,EF::UpAndUnder,EF::Hook,EF::Fadeaway})
                Add(ES::Post,F,ETake::Auto,1);
            Add(ES::Post,EF::Dribble,ETake::Spin,.7f);
            Add(ES::Drive,EF::Dribble,ETake::Spin,1);
            Add(ES::Drive,EF::Dribble,ETake::Hesitation,1);
            Add(ES::Drive,EF::Euro,ETake::Auto,1);
            Add(ES::Drive,EF::Finish,ETake::Auto,1);
            Add(ES::Transition,EF::Dribble,ETake::Hesitation,1);
            Add(ES::Transition,EF::Dribble,ETake::Quick,.8f);
            Add(ES::Transition,EF::Finish,ETake::Auto,.8f);
        }
        return Out;
    }();
    return Table;
}

bool PostFamily(EFamily F)
{
    switch (F)
    {
    case EFamily::PostUp: case EFamily::PumpFake: case EFamily::UpAndUnder: case EFamily::DropStep:
    case EFamily::PowerDribble: case EFamily::Hook: case EFamily::PowerLay: case EFamily::ShoulderBump:
    case EFamily::Fadeaway: return true;
    default: return false;
    }
}

// Her LT + B handle move, if equipped, qualified and affordable now.
bool SigReady(const FMatch& M,int I)
{
    const auto Slots=M.SigSlots(I);
    const auto* Def=FindMove(Slots.BId);
    if (!Def || Def->Kind!=EMove::Handle || RatedHandle(M.Data[I].Handle,M.Data[I].AppliesHandlePenalty(M.A[I].ForwardRig))<Def->MinHandle ||
        M.A[I].Fuel<Slots.Cost) return false;
    return Def->Clip.IsNone() ? Def->Take!=ETake::Auto : M.SigDribble(I)!=nullptr;
}

bool HasPostSig(const FMatch& M,int I)
{
    const auto Slots=M.SigSlots(I);
    return Slots.X==EMove::Post || Slots.A==EMove::Post || Slots.B==EMove::Post || Slots.Y==EMove::Post;
}
}

FSpotRead ReadSpot(const FMatch& M,int I)
{
    const auto& R=Tuning();
    FSpotRead S;
    if (!M.IsPlayer(I)) return S;
    const auto& P=M.A[I];
    const V2 ToRim=M.Rim(M.TeamOf(I))-P.P;
    S.RimM=float(ToRim.Size());
    S.Speed=float(P.Velocity.Size());
    S.Stationary=Band(S.Speed)<=EBand::Walk;
    S.BackToBasket=(P.Face|ToRim.GetSafeNormal())<R.BackDot;
    S.Transition=HoopsAI::Transition(M);
    S.Mark=M.NearestOpponent(I);
    if (M.IsPlayer(S.Mark))
    {
        const auto& D=M.A[S.Mark];
        const V2 Rel=D.P-P.P;
        S.Gap=float(Rel.Size());
        S.Mismatch=(P.ForwardRig && !D.ForwardRig) || M.Data[I].Power-M.Data[S.Mark].Power>=R.MismatchPower ||
            M.Data[I].HeightInches-M.Data[S.Mark].HeightInches>=R.MismatchInches;
        S.DefenderAhead=(Rel|ToRim)>0 && S.Gap<S.RimM;
        const V2 Heading=P.Velocity.GetSafeNormal();
        S.OnHip=Band(S.Speed)>=EBand::Run && S.Gap<=R.CloseM && (Rel|Heading)<=R.HipDot*S.Gap;
    }
    S.Spot=SpotOf(S);
    return S;
}

ESpot SpotOf(const FSpotRead& S)
{
    const auto& R=Tuning();
    // A stationary post catch with her back to the basket or a mismatch, 2-4.5 m.
    if (S.RimM>=R.PostMinM && S.RimM<=R.PostMaxM && (S.Stationary || S.PostCatch) && (S.BackToBasket || S.Mismatch))
        return ESpot::Post;
    // Hard veto: never a perimeter dribble move inside RimM, whatever her speed or the transition.
    if (S.RimM<=R.RimM) return ESpot::Rim;
    if (S.Transition && S.DefenderAhead) return ESpot::Transition;
    if (S.OnHip) return ESpot::Drive;
    return ESpot::Perimeter;
}

TArray<FOption> Valid(const FMatch& M,int I,const FSpotRead& S)
{
    TArray<FOption> Out;
    if (!M.IsPlayer(I)) return Out;
    const auto& R=Tuning();
    const auto& Data=M.Data[I];
    const bool Close=S.Gap<=R.CloseM, PostSig=HasPostSig(M,I);
    for (const FRow& Row : R.Rows)
    {
        if (Row.Spot!=S.Spot || S.Speed<Row.MinSpeed || S.Speed>Row.MaxSpeed) continue;
        if (Row.Family==EFamily::Dribble)
        {
            if (Row.Take==ETake::Spin && !M.T.Spin.Enabled) continue;
            if (Row.Take==ETake::Between && Data.Handle<M.T.Drive.EliteHandle) continue;
            // Signature-only takes (InAndOut) are reached as Sig, her equipped LT + B move.
            if (Row.Take==ETake::Sig ? !SigReady(M,I) : SignatureOnly(Row.Take)) continue;
        }
        const float Ratings=FMath::Clamp(1.f+Row.HandleSlope*(Data.Handle-60)+Row.PowerSlope*(Data.Power-60)+
            Row.FinishSlope*(Data.Finish-60),.25f,3.f);
        float Weight=Row.Weight*Ratings*(Close ? Row.CloseScale : Row.OpenScale)*(S.Mismatch ? Row.MismatchScale : 1.f);
        if (PostSig && PostFamily(Row.Family)) Weight*=1+R.SigBonus;
        if (Weight<=0) continue;
        Out.Add({Row.Family,Row.Family==EFamily::Dribble ? Row.Take : ETake::Auto,Weight});
    }
    return Out;
}

TOptional<FOption> Choose(const FMatch& M,int I,const FSpotRead& S,FRandomStream& Rolls,
                          TFunctionRef<bool(const FOption&)> Feasible)
{
    if (!M.IsPlayer(I)) return {};
    const auto& R=Tuning();
    TArray<FOption> Options=Valid(M,I,S).FilterByPredicate([&](const FOption& O){ return Feasible(O); });
    if (Options.IsEmpty()) return {};
    const auto& L=M.A[I].MoveLedger;
    auto Narrow=[&Options](auto&& Keep)
    {
        TArray<FOption> Kept=Options.FilterByPredicate(Keep);
        if (!Kept.IsEmpty()) Options=MoveTemp(Kept);
    };
    // Variety: never the same option back to back when another fits, and none above MaxShare.
    if (R.NoRepeat) Narrow([&](const FOption& O){ return FMoveLedger::Key(O.Family,O.Take)!=L.Last; });
    if (L.Total>=R.ShareSample)
        Narrow([&](const FOption& O){ return L.Count[FMoveLedger::Key(O.Family,O.Take)]+1.f<=R.MaxShare*(L.Total+1.f); });
    float Sum=0;
    for (const auto& O : Options) Sum+=O.Weight;
    float Roll=Rolls.FRand()*Sum;
    for (const auto& O : Options)
        if ((Roll-=O.Weight)<0) return O;
    return Options.Last();
}

void Apply(const FOption& O,FCommands& C)
{
    C.ContextFamily=O.Family;
    C.Take=O.Family==EFamily::Dribble ? O.Take : ETake::Auto;
    if (O.Family!=EFamily::Dribble) return;
    C.Pick=true;
    if (O.Take==ETake::Sig) C.SigHeld=true;
}

void Commit(FMatch& M,int I,const FCommands& C)
{
    if (C.ContextFamily!=EFamily::None && M.IsPlayer(I)) Commit(M,I,C,ReadSpot(M,I));
}

void Commit(FMatch& M,int I,const FCommands& C,const FSpotRead& S)
{
    if (C.ContextFamily==EFamily::None || !M.IsPlayer(I)) return;
    auto& L=M.A[I].MoveLedger;
    const int Key=FMoveLedger::Key(C.ContextFamily,C.Take);
    if (L.Count[Key]<MAX_uint16) ++L.Count[Key];
    if (L.Total<MAX_uint16) ++L.Total;
    L.Last=int8(Key);
    if (!M.Harness && !M.Audit.CourtFilm) return;
    const TCHAR* Label=C.Take==ETake::Sig ? TEXT("Sig") : C.Take==ETake::Spin ? TEXT("Spin") : TakeName(C.Take);
    const TCHAR* Profile=C.ContextFamily==EFamily::Dribble ? Label : FamilyName(C.ContextFamily);
    COURT_REPORT(TEXT("AI MOVECTX live=%.3f id=%d actor=%d hero=%s spot=%s rimM=%.2f family=%s take=%s profile=%s_%s share=%.3f"),
        M.Live,M.Id,I,*M.Data[I].Id.ToString(),SpotName(S.Spot),S.RimM,FamilyName(C.ContextFamily),
        C.ContextFamily==EFamily::Dribble ? Label : TEXT("None"),
        Profile,M.A[I].Left ? TEXT("L") : TEXT("R"),float(L.Count[Key])/FMath::Max(1,int(L.Total)));
}
}

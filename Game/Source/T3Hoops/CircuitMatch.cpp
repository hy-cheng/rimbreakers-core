#include "CircuitMatch.h"
#include "CircuitData.h"

FCircuitMatch::FApplyKit FCircuitMatch::ApplyKit;

void FCircuitMatch::Rate(FAthleteRow& D,int Tier,int Offset,FName Stat)
{
    auto Boost=[&](FName Key,int& Number){
        bool Raise=Tier>0 && (Key==D.Tier1StatA || Key==D.Tier1StatB);
        Number=FMath::Clamp(Number+Offset+(Raise?FMath::RoundToInt(D.Tier1Gain):0)+(Stat==Key?5:0),0,100);
    };
    Boost("Pace",D.Pace); Boost("Finish",D.Finish); Boost("Range",D.Range);
    Boost("Handle",D.Handle); Boost("Steal",D.Steal); Boost("Block",D.Block); Boost("Power",D.Power);
    if(Tier>=3) D.SignatureValue=D.Tier3SignatureValue;
}

void FCircuitMatch::Start(FMatch& M,const FCircuitRun& Run,bool Cpu)
{
    using namespace Circuit;
    *this=FCircuitMatch{};
    const auto Node=Run.Current();
    FName Ids[]={FName(*Run.Roster[0]),FName(*Run.Roster[1]),FName(*Node.Rivals[0]),FName(*Node.Rivals[1])};
    M.Start(Cpu?-1:0,Run.Random(800+Run.Stop).GetInitialSeed(),Ids,90,Cpu);
    M.SetDunkLimits(false);
    Court=Run.Conditions?Node.Court:FString();
    if(Court=="rooftop") { M.T.DunkRadius+=.5f; M.T.DunkTime+=.1f; }
    if(Court=="retro_gym") M.T.Window+=.015f;
    if(Court=="underground") M.Clock=M.T.Possession=10;
    if(Court=="trench_line") M.T.SprintCost=24;
    for(auto& Boss:Node.Rules) Rules.Add(Row(Boss).Get("rule.id"));
    for(auto& Id:Node.Cards)
    {
        int Side=Row(Id).Get("phase")=="offense"?0:1;
        int Index=Kits[2+Side].Techniques[Side].IsNone()?2+Side:3-Side;
        Kits[Index].Techniques[Side]=FName(*Id);
    }
    // Native game has a single team-independent passive switch. The adapter
    // handles mixed tiers. Without it, never turn on a locked passive.
    M.Passives=true;
    for(int I=0;I<4;++I)
    {
        FString Id=Ids[I].ToString();
        auto& Kit=Kits[I];
        auto& D=M.Data[I];
        D=Row(Id).Live();
        int Tier=I<2?Run.Tier[Id]:Node.Tier;
        Rate(D,Tier,I<2?0:Node.Offset,Run.Practice==Id?FName(*Run.Stat):NAME_None);
        Kit.Modifiers=I<2?Run.Mods:Node.Relics;
        Kit.Empowered=Tier==3?I%2:INDEX_NONE;
        if(I<2)
        {
            for(int Side=0;Side<2;++Side)
            {
                FString Suffix=FString::FromInt(Side);
                FString Skill=Run.Slots.FindRef(Id+"Skill"+Suffix);
                if(!Skill.IsEmpty()) Kit.Skills[Side]=Row(Skill).Athlete.RowName;
                Kit.Techniques[Side]=FName(*Run.Slots.FindRef(Id+"Technique"+Suffix));
            }
            FString Trait=Run.Slots.FindRef(Id+"Trait");
            if(!Trait.IsEmpty()) Kit.Trait=Row(Trait).Athlete.RowName;
        }
        else
        {
            Kit.Skills[I%2]=Ids[I];
            if(Tier>=2) Kit.Trait=Ids[I];
        }
        if(!ApplyKit.IsBound() && Kit.Trait!=Ids[I]) M.Passives=false;
        if (Kit.Techniques[0]=="spin_cycle")
            M.A[I].SpinClearanceM=FCString::Atof(*Row("spin_cycle").Get("value"));
        if (Kit.Techniques[0]=="step_back")
        {
            auto& P=M.A[I];
            const auto& Card=Row("step_back");
            P.StepBackCard=true;
            P.CardDistanceM=FCString::Atof(*Card.Get("value"));
            P.CardWindowS=FCString::Atof(*Card.Get("bonusWindowS"));
            P.CardGapM=FCString::Atof(*Card.Get("bonusGapM"));
        }
        if(Kit.Techniques[1]=="wall_up")
        {
            D.MoveSpeedScale=.95f;
            D.MovePlantS=FMath::Max(.01f,M.T.PlantTime-.1f);
        }
        if(Kit.Techniques[1]=="hands_up")
            D.MoveRadiusM=FMath::Max(D.MoveRadiusM,M.T.HandRange)+.5f;
        BaseCost[I]=D.SignatureCost;
        if(Has(I,"overclock")) M.A[I].Meter=40;
        if(I<2 && Run.Hype) M.A[I].Meter+=20;
        if(I<2 && Run.Sponsor) M.A[I].Fuel=50;
        if(I>=2 && Rules.Contains("prime_time")) M.A[I].Meter=50;
    }
    for(int I=0;I<4;++I) ApplyKit.ExecuteIfBound(M,I,Kits[I]);
    if(Has(0,"possession_arrow")!=Has(2,"possession_arrow"))
    {
        M.Opening=Has(0,"possession_arrow")?0:1;
        if(M.Team!=M.Opening) { M.Id=0; M.Restart(M.Opening); }
    }
}

void FCircuitMatch::Step(FMatch& M,float Dt,FCommands Input)
{
    if(M.Phase==EPlay::Final || M.Paused) { M.Step(Dt,Input); return; }
    const int Team=M.Team, Owner=M.Owner, Passer=M.Passer, Score=M.Score[Team], Possession=M.Id;
    const auto Phase=M.Phase;
    const bool OT=M.OT, Super=M.Ultimate;
    const float WonAt=M.Transition;
    const bool Board=M.RimHit || M.BlockedAttempt;
    if(!First[Team]) First[Team]=M.Id;
    auto& T=M.T;
    float Stumble=T.Stumble, Rail=T.RailCount, Recovery=T.RegenDelay;
    if(Team==0 && Rules.Contains("dug_in")) T.Stumble=.55f;
    else if(Has(Owner,"kneepads")) T.Stumble=.30f;
    if(Has(Owner,"heat_check") || (Team && Rules.Contains("showtime"))) T.RailCount=2;
    const float Radius=T.DunkRadius, Cost=T.DunkCost, Hang=T.DunkTime, Contest=T.Contest, Window=T.Window;
    const float BlockEnd=T.BlockEnd, Make=T.BaseMake;
    const auto Attack=Kits[Owner].Techniques[0];
    const double RangeM=V2::Distance(M.A[Owner].P,M.Rim(Team));
    if(Attack=="meteor_jam" && Phase==EPlay::Carry)
    {
        T.DunkRadius+=1; T.DunkCost=30; T.DunkTime+=.2f;
    }
    if(Attack=="fadeaway" && Phase==EPlay::Carry)
    {
        for(int J:{Owner^2,Owner^3})
            if(V2::Distance(M.A[J].P,M.A[Owner].P)<=T.ContestRadius && M.Facing(M.A[J],M.A[Owner].P))
            {
                T.Contest=10; T.Window=FMath::Max(0.f,Window-.02f);
            }
    }
    if(Attack=="floater")
    {
        if(Phase==EPlay::Carry && RangeM>=2.5 && RangeM<=5) T.BaseMake-=5;
        if(Phase==EPlay::Shot && M.Distance>=2.5 && M.Distance<=5 && !M.Scoop)
            T.BlockEnd=T.BlockStart+.6f*(BlockEnd-T.BlockStart);
    }
    if(Phase==EPlay::Dunk && !Super && Has(Owner,"rimbreaker") && M.A[Owner].Hot) M.Points=3;
    struct FBefore {int Handle,Range,Finish,Pace,Power,Steal,Block,Meter,Used; float Fuel,Exposed; bool Hot;};
    FBefore Before[4];
    for(int I=0;I<4;++I)
    {
        auto& D=M.Data[I];
        auto& P=M.A[I];
        Before[I]={D.Handle,D.Range,D.Finish,D.Pace,D.Power,D.Steal,D.Block,P.Meter,P.Used,P.Fuel,P.Exposed,P.Hot};
        int All=Has(I,"clutch_gene") && (M.Time<=10 || OT)?10:0;
        int Shot=(Has(I,"sweatband") && M.Time<=30?5:0)+(HotUntil[I]>M.Live?5:0);
        D.Handle=FMath::Min(100,D.Handle+All+(Has(I,"grip_wrap") && P.Fuel>50?8:0));
        D.Pace=FMath::Min(100,D.Pace+All);
        D.Power=FMath::Min(100,D.Power+All);
        D.Steal=FMath::Min(100,D.Steal+All);
        D.Block=FMath::Min(100,D.Block+All);
        D.Range=FMath::Min(100,D.Range+All+Shot+(Court=="sakura_temple" && P.Stationary>=.5f?5:0));
        D.Finish=FMath::Min(100,D.Finish+All+Shot);
        bool Free=(I>=2 && Riptide) || (Has(I,"chalk_toss") && First[I/2]==M.Id);
        D.SignatureCost=Free?0:BaseCost[I];
        if(Has(I,"double_down") && LastUse[I]==M.Id && ExtraUse[I]!=M.Id)
        {
            P.Used=-1;
            D.SignatureCost=60;
        }
    }
    M.Step(Dt,Input);
    T.DunkRadius=Radius; T.DunkCost=Cost; T.DunkTime=Hang;
    T.Contest=Contest; T.Window=Window; T.BlockEnd=BlockEnd; T.BaseMake=Make;
    T.Stumble=Stumble;
    T.RailCount=Rail;
    // Resolve the extra reach only after ordinary rebound priority, including
    // reserved catches, has had first refusal.
    if(Phase==EPlay::Loose && M.Phase==EPlay::Loose && M.RimHit && M.Reserved<0 && !M.HoldFrame)
    {
        int Winner=INDEX_NONE;
        for(int I=0;I<4;++I)
        {
            const auto& P=M.A[I];
            if(!Has(I,"spring_soles") || P.Down || P.Lock>0 || P.Reach>0 || P.Rush || M.Z>M.Height(I)+T.Hand) continue;
            const double Gap=V2::Distance(P.P,M.Ball);
            if(Gap>T.Rebound && Gap<=T.Rebound+.25 && (Winner==INDEX_NONE ||
                M.Data[I].Power>M.Data[Winner].Power || (M.Data[I].Power==M.Data[Winner].Power &&
                Gap<V2::Distance(M.A[Winner].P,M.Ball)))) Winner=I;
        }
        if(Winner!=INDEX_NONE) M.Secure(Winner);
    }
    if(Court=="boardwalk" && Phase!=EPlay::Pass && M.Phase==EPlay::Pass && V2::Distance(M.Origin,M.Goal)>8)
    {
        M.PassRate*=.9f; M.Duration/=.9f;
    }
    for(int I=0;I<4;++I)
    {
        const auto& B=Before[I];
        auto& D=M.Data[I];
        auto& P=M.A[I];
        D.Handle=B.Handle; D.Range=B.Range; D.Finish=B.Finish;
        D.Pace=B.Pace; D.Power=B.Power; D.Steal=B.Steal; D.Block=B.Block;
        if(!B.Hot && P.Hot) SavedRail[I]=false;
        if(B.Hot && !P.Hot && M.Score[Team]>Score && Team!=I/2 && M.Phase!=EPlay::Final &&
           Has(I,"afterglow") && !SavedRail[I])
        {
            P.Hot=true;
            P.Sparks=0;
            SavedRail[I]=true;
        }
        if(P.Exposed>B.Exposed && I==M.Owner && Has(I^2,"double_team") &&
           V2::Distance(P.P,M.A[I^2].P)<=2.5 && V2::Distance(P.P,M.A[I^3].P)<=2.5) P.Exposed+=.08f;
        if(P.Fuel<B.Fuel && P.Rest>=Recovery-Dt && Has(I,"fresh_laces")) P.Rest=.55f;
        if(P.Used==Possession && (B.Used!=Possession || D.SignatureCost==60))
        {
            if(LastUse[I]==Possession) ExtraUse[I]=Possession;
            LastUse[I]=Possession;
            if(I>=2) Riptide=false;
        }
        if(I>=2 && Rules.Contains("moonlit") && P.Meter>B.Meter)
        {
            Extra[I]+=(P.Meter-B.Meter)*.25f;
            int Bonus=FMath::FloorToInt(Extra[I]);
            Extra[I]-=Bonus;
            P.Meter+=Bonus;
        }
        if(!OT && M.OT && Has(I,"second_wind")) {P.Fuel=T.MaxTurbo; P.Meter+=25;}
    }
    if(!OT && M.OT && Has(0,"possession_arrow")!=Has(2,"possession_arrow"))
    {
        int Side=Has(0,"possession_arrow")?0:1;
        if(M.Team!=Side) M.Restart(Side);
    }
    if(!Team && M.Team && M.Phase==EPlay::Carry && Rules.Contains("riptide") &&
        (Phase==EPlay::Carry || Phase==EPlay::Pass || Phase==EPlay::Tell || (Phase==EPlay::Loose && Board))) Riptide=true;
    if(Phase==EPlay::Carry && (M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk)) HotUntil[Owner]=0;
    if(M.Score[Team]>Score)
    {
        if(Phase==EPlay::Dunk)
        {
            if(Team && Rules.Contains("aftershock"))
                for(int I=0;I<2;++I) M.A[I].Fuel=FMath::Max(0.f,M.A[I].Fuel-20);
            if(Has(Owner,"crowd_pleaser")) M.A[Owner].Meter+=8;
        }
        if(Has(Owner,"hot_hand")) HotUntil[Owner]=M.Live+6;
        if(Has(Owner,"relay_tape") && Passer==(Owner^1)) M.A[Passer].Fuel=FMath::Min(T.MaxTurbo,M.A[Passer].Fuel+10);
        if(Has(Owner,"encore") && Super) M.A[Owner].Meter+=35;
        if(Has(Owner,"fast_break") && WonAt>=0 && M.Live-WonAt<=4) M.A[Owner].Meter+=10;
    }
}

#include "Match.h"
#include "CourtReport.h"

void FMatch::ConfigureQuickMatch()
{
    bool Enabled=true;
    GConfig->GetBool(TEXT("Match"),TEXT("EarnedSpecials"),Enabled,GGameIni);
    Economy.Enabled=Enabled && !Basics;
    if (!EarnedSpecials()) return;
    if (!T.Specials.PowerSegments || !T.Specials.Signature.Cost || !T.Specials.Ultimate.Cost)
    {
        UE_LOG(LogTemp,Warning,TEXT("Stale DT_Rules, rebake CHARGE.json. Using legacy rules until reimport."));
        Economy.Enabled=false;
        return;
    }
    for (auto& P:ActiveAthletes()) P.Meter=0;
}

int FMatch::ChargeCost(int I,bool Super) const
{
    // A skill spent while defending costs Signature.Cost / DefenseAvailability (19 Dec, x0.7).
    // Segments, pips and capacity stay in Signature.Cost units.
    if (EarnedSpecials())
        return Super || TeamOf(I)==Team ? ChargeRules().Track(Super).Cost : ChargeRules().DefenseSkillCost();
    return Super ? Data[I].UltimateCost : SignatureTurboCost(I);
}

int FMatch::PowerSegmentsFull(int Side) const
{
    const int Cost=ChargeRules().Signature.Cost;
    return Cost ? TeamPower(Side)/Cost : 0;
}

// The move itself checks its own range, possession and input before committing.
bool FMatch::CanSpendPower(int I) const
{
    return RBSkills && EarnedSpecials() && A[I].Used!=Id && TeamPower(TeamOf(I))>=FMath::Max(1,ChargeCost(I,false));
}

int FMatch::TeamUsesLeft(int I,bool Super) const
{
    return EarnedSpecials() && !Super ? PowerSegmentsFull(TeamOf(I)) : MAX_int32;
}

int FMatch::RemainingUses(int I,bool Super) const
{
    return TeamUsesLeft(I,Super);
}

int FMatch::Charge(int I,bool Super) const
{
    if (Super && DunkOnly(I)) return 0;
    return Super ? A[I].Meter : EarnedSpecials() ? TeamPower(TeamOf(I)) : FMath::FloorToInt(A[I].Fuel);
}

bool FMatch::CanAfford(int I,bool Super) const
{
    if (Super && DunkOnly(I)) return false;
    // RB skills retired: nothing affords one, in any format (Ready() is this check).
    if (!Super && !RBSkills) return false;
    if (!Super && EarnedSpecials()) return CanSpendPower(I);
    return (Super || A[I].Used!=Id) && Charge(I,Super)>=ChargeCost(I,Super);
}

void FMatch::SpendSpecial(int I,bool Super)
{
    if (Super && DunkOnly(I)) return;
    ++SpecialGrants[I];
    if (!Super && !RBSkills) return;
    if (!Super && EarnedSpecials() && !CanSpendPower(I)) return;
    if (!Super) A[I].Used=Id;
    if (!EarnedSpecials())
    {
        if (Super) A[I].Meter-=ChargeCost(I,true);
        else Spend(I,SignatureTurboCost(I));
        return;
    }
    ++Economy.Uses[I][Super];
    const int Cost=ChargeCost(I,false);
    if (Super) A[I].Meter=0;
    else
    {
        const int Side=TeamOf(I);
        Economy.Power[Side]-=Cost;
        PowerSpent.Broadcast(Side,PowerSegmentsFull(Side));
    }
    Economy.Any=true;
    if (Harness) COURT_REPORT(TEXT("PACE SPEND id=%d actor=%d source=%s left=%d live=%.3f cost=%d"),
        Id,I,Super?TEXT("ultimate"):TEXT("signature"),TeamUsesLeft(I,Super),Live,Super ? 0 : Cost);
}

// Reward live frontcourt touches and defending a play. This award is independent
// of Ultimate legality (distance, timing, partners, facing and recovery still apply).
void FMatch::ChargeTrioPlay()
{
    const auto& H=A[Owner];
    // A trailing team did not defend a clear rim gather. Remember the
    // approach through takeoff, even if the play-credit clock starts in
    // flight or a chaser closes while the runner is airborne.
    const bool Gather=Phase==EPlay::Carry && (H.RimPress>0 || ((H.Hold || H.Lay) && H.RimFinish()));
    if (!Gather && Phase!=EPlay::Dunk && !(Phase==EPlay::Shot && Scoop))
        Economy.RimRunner=-1;
    else if (Economy.RimRunner!=Owner)
    {
        Economy.RimRunner=Owner;
        Economy.ClearRun=Breakaway(Owner);
    }
    const bool Attack=Phase==EPlay::Tell || Rising() ||
        (Phase==EPlay::Carry && (H.Committed || H.Lay || H.Comet));
    for (int I:Players())
    {
        if (!PlayCreditGain(I)) continue;
        const auto& D=Data[I];
        if (D.UltimatePoints)
        {
            // Pick Six is a team transition. Charge on the live recovery
            // so the passer can see and set up the outlet.
            const bool TransitionRelay=D.UltimatePrimary=="SplitLaser";
            if (TeamOf(I)==Team && Phase==EPlay::Carry && Grace<=0 &&
                (TransitionRelay ? AfterLiveStop(T.Pass.OutletWindowS) :
                 I==Owner && (H.P.X*Rim(Team).X>=0 || AfterLiveStop(T.Pass.OutletWindowS))))
                Earn(I,PlayCredit);
        }
        else if (TeamOf(I)!=Team)
        {
            const bool Defending=D.UltimatePrimary=="LaneCutOutlet" ? Phase==EPlay::Pass :
                D.UltimatePrimary=="CageStrip" ? Phase==EPlay::Carry && A[I].Pinch>0 : Attack;
            // A tell this specialist cannot answer is not her defensive assignment.
            if (Defending && (Phase!=EPlay::Tell || AnswersTell(I))) Earn(I,PlayCredit);
        }
    }
}

int FMatch::PlayCreditGain(int I) const
{
    // No new rim-defense credit on an uncontested run. Earned counters,
    // the first-use deadline and the outlet forecast remain available.
    if (Economy.RimRunner==Owner && Economy.ClearRun && TeamOf(I)!=Team &&
        Data[I].UltimatePrimary!="LaneCutOutlet" && Data[I].UltimatePrimary!="CageStrip") return 0;
    if (Live<ChargeRules().TrioPlayStartS || Ultimate || CanAfford(I,true) || (A[I].Awards & PlayCredit) ||
        (Economy.Uses[I][true] && A[I].Meter<ChargeRules().TrioPlayRefillMin)) return 0;
    return ChargeRules().UltimateGain(TeamSize,ChargeGain(PlayCredit),Economy.Uses[I][true]>0,DefensiveKit(I));
}

int FMatch::ChargeGain(int Category) const
{
    const auto& Rules=ChargeRules();
    switch (Category)
    {
        case PlayCredit: return Rules.TrioPlay;
        case FirstTrioCredit: return Rules.Ultimate.Cost;
        case Make: return Rules.Make;
        case Assist: return Rules.Assist;
        case Stop: return Rules.Stop;
        case Board: return Rules.DefensiveBoard;
        case OffensiveBoard: return Rules.OffensiveBoard;
        case ContestCredit: return Rules.Contest;
        case ScreenAssist: return Rules.ScreenAssist;
        case SupportPlay: return TeamSize==3 ? Rules.SupportTrio : Rules.SupportPair;
        default: return 0;
    }
}

void FMatch::Earn(int I,int Category)
{
    const int Amount=ChargeGain(Category);
    auto& P=A[I];
    if (!Amount || (P.Awards & Category)) return;
    P.Awards|=Category;
    int Delta[2]{};
    for (bool Super:{false,true})
    {
        // Team POWER is retired with RB skills: awards fill Ultimate meters only (PACE EARN signature=0).
        if (Super && DunkOnly(I)) continue;
        if (!Super && (Category==FirstTrioCredit || Category==PlayCredit || !RBSkills)) continue;
        int& Balance=Super ? P.Meter : Economy.Power[TeamOf(I)];
        const int Limit=Super ? ChargeCost(I,true) : ChargeRules().Signature.Cost*ChargeRules().PowerSegments;
        const int Gain=Category==FirstTrioCredit ? Limit : Super ? ChargeRules().UltimateGain(TeamSize,Amount,Economy.Uses[I][true]>0,DefensiveKit(I))
                             : ChargeRules().PowerGain(Amount);
        Delta[Super]=FMath::Clamp(Limit-Balance,0,Gain);
        Balance+=Delta[Super];
        if (Harness && Super && Delta[Super] && Balance==Limit) Audit.Charges.Add(FCharge{I,Live});
    }
    if (Delta[0] || Delta[1])
    {
        Economy.LastAward[I]=Category;
        Economy.LastAt[I]=Live;
        if (Harness) COURT_REPORT(TEXT("PACE EARN id=%d actor=%d award=%d signature=%d ultimate=%d live=%.3f defense=%d"),
            Id,I,Category,Delta[0],Delta[1],Live,DefensiveKit(I) ? 1 : 0);
    }
    // Report in credit order, including when the team hits capacity.
    if (Category==Stop && Phase!=EPlay::Loose) CreditSupport(I,false);
}

// Only completed basketball plays qualify. Require active off-ball movement
// or real screen contact. Never stack support with individual credit.
void FMatch::CreditSupport(int I,bool Scored)
{
    for (int J:Teammates(I))
    {
        if (A[J].Awards & (Assist|Stop|Board|ContestCredit|ScreenAssist|SupportPlay)) continue;
        if (Scored && Economy.PoweredAssist && J==Passer) continue;
        if (Scored && Economy.Screener==J && Live-Economy.ScreenAt<=ChargeRules().AssistWindowS)
            Earn(J,ScreenAssist);
        else if (Economy.OffBallM[J]>=1 && !A[J].Down && !A[J].Arm && !A[J].Slide && !A[J].Rush)
            Earn(J,SupportPlay);
    }
}

void FMatch::RecordBlock(int I)
{
    if (A[I].Air) A[I].JumpBlocked=true;
    if (!EarnedSpecials()) { Award(I,Stop,T.StopAward); return; }
    const auto& P=A[I];
    Economy.Blocker=P.Roof || P.Chasing || P.RearClaw ? -1 : I;
}

// Called before Change clears the outgoing possession ledger. A single defender
// can qualify for several events on this miss, but earns only the best one.
void FMatch::SecureMiss(int I)
{
    if (TeamOf(I)==Team)
    {
        if (RimHit) Earn(I,OffensiveBoard);
    }
    else
    {
        for (int J:TeamPlayers(TeamOf(I)))
        {
            int Best=J==I ? Board : 0;
            if (Economy.Challenger==J && ChargeGain(ContestCredit)>ChargeGain(Best)) Best=ContestCredit;
            if (Economy.Blocker==J && ChargeGain(Stop)>ChargeGain(Best)) Best=Stop;
            Earn(J,Best);
        }
        CreditSupport(I,false);
    }
    Economy.Blocker=Economy.Challenger=-1;
}

#include "Match.h"
#include "CourtReport.h"

void FMatch::ConfigureQuickMatch()
{
    bool Enabled=true;
    GConfig->GetBool(TEXT("Match"),TEXT("EarnedSpecials"),Enabled,GGameIni);
    Economy.Enabled=Enabled && !Basics;
    if (!EarnedSpecials()) return;
    if (!T.Specials.Ultimate.Cost)
    {
        UE_LOG(LogTemp,Warning,TEXT("Stale DT_Rules, rebake CHARGE.json. Using legacy rules until reimport."));
        Economy.Enabled=false;
        return;
    }
    for (auto& P:ActiveAthletes()) P.Meter=0;
}

int FMatch::ChargeCost(int I) const
{
    return EarnedSpecials() ? ChargeRules().Ultimate.Cost : Data[I].UltimateCost;
}

int FMatch::Charge(int I) const
{
    return HasUltimate(I) ? A[I].Meter : 0;
}

bool FMatch::CanAfford(int I) const
{
    return HasUltimate(I) && Charge(I)>=ChargeCost(I);
}

void FMatch::SpendSpecial(int I)
{
    if (!HasUltimate(I)) return;
    ++SpecialGrants[I];
    if (!EarnedSpecials())
    {
        A[I].Meter-=ChargeCost(I);
        return;
    }
    ++Economy.Uses[I];
    A[I].Meter=0;
    Economy.Any=true;
    if (Harness) COURT_REPORT(TEXT("PACE SPEND id=%d actor=%d source=ultimate live=%.3f"),Id,I,Live);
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
        (Phase==EPlay::Carry && (H.Committed || H.Lay));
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
    if (Live<ChargeRules().TrioPlayStartS || Ultimate || CanAfford(I) || (A[I].Awards & PlayCredit) ||
        (Economy.Uses[I] && A[I].Meter<ChargeRules().TrioPlayRefillMin)) return 0;
    return ChargeRules().UltimateGain(ChargeGain(PlayCredit),Economy.Uses[I]>0,DefensiveKit(I));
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
        case SupportPlay: return Rules.SupportTrio;
        default: return 0;
    }
}

void FMatch::Earn(int I,int Category)
{
    const int Amount=ChargeGain(Category);
    auto& P=A[I];
    if (!Amount || (P.Awards & Category)) return;
    P.Awards|=Category;
    if (HasUltimate(I))
    {
        const int Limit=ChargeCost(I);
        const int Gain=Category==FirstTrioCredit ? Limit : ChargeRules().UltimateGain(Amount,Economy.Uses[I]>0,DefensiveKit(I));
        const int Delta=FMath::Clamp(Limit-P.Meter,0,Gain);
        P.Meter+=Delta;
        if (Delta)
        {
            Economy.LastAward[I]=Category;
            Economy.LastAt[I]=Live;
            if (Harness)
            {
                if (P.Meter==Limit) Audit.Charges.Add(FCharge{I,Live});
                COURT_REPORT(TEXT("PACE EARN id=%d actor=%d award=%d ultimate=%d live=%.3f defense=%d"),
                    Id,I,Category,Delta,Live,DefensiveKit(I) ? 1 : 0);
            }
        }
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
        if (Scored && Economy.Screener==J && Live-Economy.ScreenAt<=ChargeRules().AssistWindowS)
            Earn(J,ScreenAssist);
        else if (Economy.OffBallM[J]>=1 && !A[J].Down)
            Earn(J,SupportPlay);
    }
}

void FMatch::RecordBlock(int I)
{
    if (A[I].Air) A[I].JumpBlocked=true;
    if (!EarnedSpecials()) { Award(I,Stop,T.StopAward); return; }
    const auto& P=A[I];
    Economy.Blocker=P.RearClaw ? -1 : I;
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

#include "Match.h"
#include "PassBoundary.h"

FMatch::FSlots FMatch::ActionOrder(bool DefenseFirst) const
{
    FSlots Order;
    Order.Add(Owner);
    if (DefenseFirst) Order.Append(RivalOrder(Owner));
    Order.Append(Teammates(Owner));
    if (!DefenseFirst) Order.Append(RivalOrder(Owner));
    return Order;
}

int FMatch::NearestOpponent(int I,bool LastTie) const
{
    int Best=-1;
    double Gap=0;
    for (int J:RivalOrder(I))
    {
        const double D=V2::Distance(A[I].P,A[J].P);
        if (Best<0 || D<Gap || (LastTie && D==Gap)) { Best=J; Gap=D; }
    }
    return Best;
}

int FMatch::SwitchChoice(int I,V2 Aim) const
{
    int Best=I;
    double ScoreBest=0;
    for (int J:Teammates(I))
    {
        if (A[J].Down || (LocalTeams && !Cpu[J])) continue;
        const double Value=Aim.Size()>=T.InputMin ? (Aim|(A[J].P-A[I].P).GetSafeNormal())
            : -V2::DistSquared(A[J].P,Phase==EPlay::Carry ? A[Owner].P : Ball);
        if (Best==I || Value>ScoreBest) { Best=J; ScoreBest=Value; }
    }
    return Best;
}

int FMatch::PassChoice(int I,V2 Aim,int Requested) const
{
    if (!IsPlayer(I)) return -1;
    if (IsTeammate(I,Requested) && CanReceive(Requested)) return Requested;
    const auto& Call=Audit.Set;
    if (Call.Manual && Call.Trip==Id && Call.Phase>=0 && I==Owner && Aim.Size()<T.InputMin &&
        IsTeammate(I,Call.AwayTarget) && CanReceive(Call.AwayTarget)) return Call.AwayTarget;
    int Best=-1;
    double ScoreBest=0;
    for (int J:Teammates(I))
    {
        if (!CanReceive(J)) continue;
        const V2 At=TeamSize==3 ? PassBoundary::Target(*this,A[J].P) : A[J].P;
        const V2 To=At-A[I].P;
        double Value=Aim|To.GetSafeNormal();
        if (Aim.Size()<T.InputMin || Aim.IsNearlyZero())
        {
            Value=-V2::Distance(At,Rim(TeamOf(I)));
            for (int D:Opponents(I))
                if (!A[D].Down && FMath::PointDistToSegment(FVector(A[D].P,0),FVector(A[I].P,0),
                    FVector(At,0))<=T.Lane) { Value-=T.Length; break; }
        }
        if (Best<0 || Value>ScoreBest) { Best=J; ScoreBest=Value; }
    }
    return Best;
}

int FMatch::UltimatePartner(int I,V2 Aim) const
{
    const auto& D=Data[I];
    const auto& K=D.UltimatePrimary;
    const V2 Hoop=Rim(Team);
    int Best=-1;
    double ScoreBest=0;
    for (int J:Teammates(I))
    {
        if (!CanReceive(J)) continue;
        const auto& Q=A[J];
        const V2 To=Q.P-A[I].P;
        if ((K=="CageStrip" || K=="LaneCutOutlet") && !Q.Free()) continue;
        // 20 Dec (director, 3v3): a person's lob or laser takes the best frontcourt teammate, one inside the
        // arc first (ReleaseUltimate leads the others inside it). No catch circle, lead line or pass length.
        if (PressAnywhere(I) && (K=="BlindGlassLob" || K=="SplitLaser"))
        {
            if (!InFrontcourt(Q.P)) continue;
            const double Fit=(InsideDunkArc(Q.P) ? 0. : -1000.)+
                (Aim.IsNearlyZero() ? -V2::DistSquared(Q.P,Hoop) : (Aim|To.GetSafeNormal()));
            if (Best<0 || Fit>ScoreBest) { Best=J; ScoreBest=Fit; }
            continue;
        }
        // 3v3 (19 Dec): lob and laser receivers catch and take off strictly inside the arc; Return to
        // Sender's relay partner throws the lob back, so she must be in the frontcourt.
        if ((K=="BlindGlassLob" || K=="SplitLaser") && !InsideDunkArc(Q.P)) continue;
        if (K=="PartnerMonsterDunk" && !InFrontcourt(Q.P)) continue;
        if (K=="BlindGlassLob" && (V2::Distance(Q.P,Hoop)>D.UltimatePartnerRimM ||
            To.Size()<D.UltimateMinLengthM)) continue;
        // Air Mail glides its runner from the catch to the rim for the guaranteed slam, so the
        // runner must already be inside the kit's catch circle (b0001 slammed from 13-19 m).
        if (K=="SplitLaser" && (To.X*FMath::Sign(Hoop.X)<D.UltimateLeadM ||
            (D.UltimatePartnerRimM>0 && V2::Distance(Q.P,Hoop)>D.UltimatePartnerRimM))) continue;
        const double Value=Aim.IsNearlyZero() ? -V2::DistSquared(Q.P,Rim(TeamOf(I))) : (Aim|To.GetSafeNormal());
        if (Best<0 || Value>ScoreBest) { Best=J; ScoreBest=Value; }
    }
    return Best;
}

bool FMatch::ValidLineup(TConstArrayView<FName> Lineup,int PerTeam,FString* Error)
{
    if (Error) Error->Reset();
    auto Reject=[Error](const FString& Message)
    {
        if (Error) *Error=Message;
        return false;
    };
    if (PerTeam!=2 && PerTeam!=MaxPlayers/2) return Reject(TEXT("CHOOSE A MATCH FORMAT"));
    if (Lineup.Num()!=PerTeam*2)
        return Reject(PerTeam==2 ? TEXT("CHOOSE FOUR ATHLETES") : TEXT("CHOOSE THREE ATHLETES FOR EACH TEAM"));
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!Table) return Reject(TEXT("ATHLETE ROSTER UNAVAILABLE"));
    int Roles[2]={};
    for (int I=0;I<Lineup.Num();++I)
    {
        const auto* Row=Table->FindRow<FAthleteRow>(Lineup[I],TEXT("Quick Play"),false);
        if (!Row || (Row->Archetype!="Offense" && Row->Archetype!="Defense"))
            return Reject(FString::Printf(TEXT("%s   /   CHOOSE AN ATHLETE FOR SLOT %d"),
                I<PerTeam ? TEXT("HOME") : TEXT("AWAY"),1+I%PerTeam));
        const int First=PerTeam==2 ? 0 : (I/PerTeam)*PerTeam;
        if (I>First && Lineup.Slice(First,I-First).Contains(Lineup[I]))
            return Reject(PerTeam==2 ? FString(TEXT("CHOOSE FOUR DIFFERENT ATHLETES")) :
                HeroUI::DisplayName(*Row)+TEXT(" IS ALREADY PICKED"));
        Roles[I/PerTeam]|=Row->Archetype=="Offense" ? 1 : 2;
    }
    for (int Team=0;Team<2;++Team)
    {
        if (Roles[Team]==3) continue;
        const FString Label=Team ? TEXT("AWAY") : TEXT("HOME");
        if (PerTeam==2) return Reject(Label+(Roles[Team]==1 ?
            TEXT(" HAS TWO OFFENSE   /   PICK ONE DEFENSE") : TEXT(" HAS TWO DEFENSE   /   PICK ONE OFFENSE")));
        return Reject(Label+(Roles[Team]==1 ? TEXT(" NEEDS A DEFENSE ATHLETE") : TEXT(" NEEDS AN OFFENSE ATHLETE")));
    }
    return true;
}

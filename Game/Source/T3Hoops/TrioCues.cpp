#include "TrioCues.h"

FTrioCues FTrioCues::Layout(const FMatch& M,const FFrame& Frame)
{
    auto Out=ReadPlay(M,Frame.Intent,M.IsPlayer(M.Owner) && Frame.Controlled[M.Owner]);

    auto Reserve=[&](const FBox2D& Box)
    {
        if (Frame.Occupied && Box.bIsValid) Frame.Occupied->Add(Box);
    };
    Reserve(Frame.Score);
    for (int I:M.Players())
    {
        auto& Slot=Out.Slot[I];
        Slot.CardLabel=HeroUI::DisplayName(M.Data[I]);
        Slot.Controlled=Frame.Controlled[I];
        Slot.OnScreen=Frame.FloorArea.bIsValid && Frame.FloorArea.IsInsideOrOn(Frame.Feet[I]);
        Slot.SignatureLeft=M.RemainingUses(I,false);
        Slot.UltimateLeft=M.RemainingUses(I,true);
        Reserve(Frame.Strip[I]);
    }
    return Out;
}

FTrioCues FTrioCues::ReadPlay(const FMatch& M,const FCommands& Intent,bool OwnerControlled)
{
    FTrioCues Out;
    // Keep strip identities through the horn, but retire all live ring cues.
    if (M.Phase==EPlay::Final || !M.IsPlayer(M.Owner) || M.Paused || M.LegendaryFrozen() || M.StopLeft>0)
        return Out;

    // A turn, powered feed, inbound and ordinary flight already have an identity.
    // An alley-oop transfers ownership at launch, before the actual catch.
    const auto& Handler=M.A[M.Owner];
    const bool Carry=M.Phase==EPlay::Carry;
    if (M.Phase==EPlay::Dunk && M.Alley.Valid() && !M.AlleyCaught && M.Owner==M.PassReceiver)
        Out.Target=M.Owner;
    else if (M.Phase==EPlay::Pass || M.Phase==EPlay::Inbound ||
             (Carry && (Handler.Throw.Left>0 || Handler.Feed)))
    {
        if (M.IsTeammate(M.Owner,M.PassReceiver)) Out.Target=M.PassReceiver;
    }
    Out.Committed=Out.Target!=INDEX_NONE;
    const bool Jump=M.CanJumpPass(M.Owner);
    if (!Out.Committed && OwnerControlled && M.TeamOf(M.Owner)==M.Team &&
        (Jump || (Carry && !Handler.Feed && Handler.Throw.Left<=0 && Handler.Free() && M.LivePlay())))
    {
        // Preview the exact A edge with the existing routed stick, even before the thumb presses A.
        FCommands Press=Intent;
        if (!Press.Pass)
        {
            Press.Pass=true;
            Press.Lob=Press.OopHeld;
            Press.PlainLob=false;
        }
        Out.Target=M.CommandReceiver(M.Owner,Press);
        Out.Oop=!Jump && (Press.OopHeld || Press.Turbo) && Press.Lob && !Press.PlainLob && M.IsPlayer(Out.Target) &&
            M.OopDecision(M.Owner,Out.Target,nullptr,Press.Move)!=EOopDecision::Pass;
    }

    // Strips retain route and matchup identity even when a ring is off screen.
    for (int I:M.Players())
    {
        auto& Slot=Out.Slot[I];
        const auto& P=M.A[I];
        if (M.TeamOf(I)!=M.Team && M.IsPlayer(P.Mark) && M.TeamOf(P.Mark)==M.Team && M.A[P.Mark].Mark==I)
            Slot.Mark=P.Mark;
        if (P.Down) continue;
        if ((Carry || M.Phase==EPlay::Pass) && M.IsTeammate(M.Owner,I))
        {
            Slot.Screen=P.Route==ERoute::Set || P.Route==ERoute::Approach;
            Slot.Roll=P.Route==ERoute::Roll;
        }
    }
    return Out;
}

void FTrioCues::DrawSummary(const FMatch& M,const FSummary& Result,const FPaint& Paint)
{
    if (!Result.Rows) return;

    // Leave the host's venue, brand and rematch/Watch controls intact.
    Paint.Banner(580,119,760,124,Paint.Gold,Paint.Gold);
    Paint.Label(Result.Title(),960,180,106,Paint.Navy,false);
    Paint.Label(FString::Printf(TEXT("%dv%d    /    %s"),M.TeamSize,M.TeamSize,
        M.OT>1 ? *FString::Printf(TEXT("%dOT"), M.OT) : M.OT ? TEXT("OVERTIME") : TEXT("FINAL")),960,271,30,Paint.White,true);

    for (int Side:{0,1})
    {
        const float X=110+870*Side;
        const auto Tint=Paint.Sides[Side];
        Paint.Rect(X,306,830,92,Paint.Navy);
        Paint.Rect(X,306,830,5,Tint);
        Paint.Label(Side ? TEXT("AWAY") : TEXT("HOME"),X+92,352,42,Paint.White,false);
        Paint.Label(FString::FromInt(M.Score[Side]),X+240,350,78,Tint,false);
        const TCHAR* Headers[]={TEXT("PTS"),TEXT("DUNKS"),TEXT("STEALS"),TEXT("BLOCKS")};
        constexpr int Columns=UE_ARRAY_COUNT(Headers);
        int Totals[Columns]{};
        auto ColumnX=[X](int K){ return X+440+110*K; };
        for (int K=0;K<Columns;++K)
            Paint.Label(Headers[K],ColumnX(K),332,19,Paint.Muted,false);
        for (int I:M.TeamPlayers(Side))
        {
            const float Y=408+182*(I-M.First(Side));
            const auto& Line=Result.Lines[I];
            const bool Star=I==Result.MVP;
            Paint.Rect(X,Y,830,172,Paint.Navy);
            Paint.Rect(X,Y,6,172,Star ? Paint.Gold : Paint.Edge);
            Paint.Portrait(I,V2(X+22,Y+12),148,Tint);
            Paint.Label(HeroUI::DisplayName(M.Data[I]),X+296,Y+68,34,Paint.White,true);
            if (Star)
            {
                Paint.Banner(X+238,Y+96,116,42,Paint.Gold,Paint.Gold);
                Paint.Label(TEXT("MVP"),X+296,Y+117,29,Paint.Navy,false);
            }
            else
                Paint.Label(M.Data[I].Archetype.ToString().ToUpper(),X+296,Y+115,23,Paint.Muted,false);
            const int Stats[]={Line.Points,Line.Dunks,Line.Steals,Line.Blocks};
            static_assert(UE_ARRAY_COUNT(Stats)==Columns);
            for (int K=0;K<Columns;++K)
            {
                Totals[K]+=Stats[K];
                Paint.Label(FString::FromInt(Stats[K]),ColumnX(K),Y+86,K ? 38 : 52,K ? Paint.White : Tint,false);
            }
        }
        for (int K=0;K<Columns;++K)
            Paint.Label(FString::FromInt(Totals[K]),ColumnX(K),370,32,Tint,false);
    }
}

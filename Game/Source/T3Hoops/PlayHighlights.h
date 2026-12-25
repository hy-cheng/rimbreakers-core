#pragma once
#include "Match.h"

// Presentation observes confirmed events only. It owns no possession, match clock or stun.
struct FPlayHighlights
{
    struct FBeat
    {
        FName Clip;
        float Age = 0;
        bool Cosmetic = false;
        V2 Face{};
        bool Bump = false;
        int Partner=-1;
        bool Pair() const { return Bump || Clip=="Cel_High_Five_A" || Clip=="Cel_High_Five_B"; }
    };
    FBeat Beats[FMatch::MaxPlayers];
    int Blocker = -1, Missed = -1;
    double Runup[FMatch::MaxPlayers]{};
    bool Layup = false, Super = false;
    V2 From{}, PreviousBall{};

    void Read(const FMatch& M)
    {
        From = M.A[M.Owner].P;
        PreviousBall = M.Ball;
        Super = M.Ultimate;
        Layup = M.Scoop || M.A[M.Owner].Lay > 0;
        for (int I=0; I<M.PlayerCount(); ++I)
            if (M.A[I].Air <= 0)
                Runup[I] = V2::Distance(M.A[I].P,M.Rim(M.Team));
    }

    static FName Block(EPlay Phase, bool TrailingLayup, double ToGlass)
    {
        if (Phase == EPlay::Dunk) return "Def_Two_Hand_Wall";
        if (TrailingLayup && ToGlass >= 2.2 && ToGlass <= 5.8) return "Def_Glass_Pin";
        return "Def_Crowd_Spike";
    }
    static FName Strip(double Gap, bool Clear)
    {
        return Gap >= 1.2 && Gap <= 3.5 && Clear ? "Def_Dive_Poke" : "Def_Spin_Strip";
    }
    static bool Dead(const FMatch& M)
    {
        return M.Phase == EPlay::Inbound && M.Resetting && !M.Elapsed;
    }
    void Step(const FMatch& M, const FCommands& Input, float Dt, EPlay Before, int Handler,
              bool Scored, bool Event, bool TwoHands)
    {
        if (M.Paused) return;
        const bool Cancel = Input.Stance || Input.Palm || Input.SpecialUp || Input.Pass || Input.Shoot || Input.Jump || Input.Reach || Input.Special ||
            Input.Ultimate || Input.Move.SizeSquared() > .04 || Input.Lob || Input.Release || Input.Turbo;
        const bool Quiet = Dead(M) && !Cancel;
        for (int I=0; I<M.PlayerCount(); ++I)
        {
            auto& B = Beats[I];
            if (B.Clip.IsNone()) continue;
            const auto& P = M.A[I];
            if (!M.HoldFrame) B.Age += Dt;
            if (B.Cosmetic ? !Quiet || B.Age >= 1.16f || (B.Pair() && (P.Down || !M.IsTeammate(I,B.Partner) || M.A[B.Partner].Down))
                : B.Age >= .54f || P.Down || P.Hold || P.Lay || P.CrossAge || M.StopLeft ||
                  M.Ultimate || M.Phase==EPlay::Tell || M.Phase==EPlay::Inbound || (I==M.Owner && M.Phase!=EPlay::Carry && M.Phase!=EPlay::Loose) ||
                  ((B.Clip=="Def_High_Board" || B.Clip=="Def_Spin_Strip" || B.Clip=="Def_Dive_Poke")
                   && (M.Owner!=I || M.Phase!=EPlay::Carry)))
                B = {};
        }
        const int J = M.Actor;
        if (Event && M.IsPlayer(J) && !Dead(M))
        {
            const auto& P = M.A[J];
            const V2 Dir = (From-P.P).GetSafeNormal();
            FName Action;
            if (M.Message=="BLOCK!")
            {
                Blocker = J;
                Action = Block(Before,Layup,Runup[J]);
            }
            else if (M.Message=="BODY BLOCK") // Contact.cpp already checked legal stance and facing.
                Action = "Def_Set_Chest";
            else if (M.Message=="REBOUND" && M.Owner==J && !P.Lay)
                Action = "Def_High_Board";
            else if ((M.Message.Contains("STEAL") || M.Message=="SWIPE") && M.Owner==J)
            {
                const V2 Lane = P.P + Dir * 1.4;
                bool Clear=true;
                for (int K:M.Players())
                    if (K!=J && K!=Handler && V2::Distance(M.A[K].P,Lane)<=.75) Clear=false;
                Action = Strip(V2::Distance(PreviousBall,P.P),Clear);
            }
            else if (M.Message=="OFF THE RIM") Missed = Handler;
            if (!Action.IsNone()) Beats[J] = {Action,0,false,Dir};
        }
        if (Quiet && Before!=EPlay::Inbound)
        {
            const int Star = Scored ? Handler : Blocker;
            if (Star >= 0 && !M.A[Star].Down)
            {
                int Mate=M.Teammates(Star)[0];
                for (int K:M.Teammates(Star))
                    if (!M.A[K].Down && (M.A[Mate].Down || V2::DistSquared(M.A[Star].P,M.A[K].P)<
                        V2::DistSquared(M.A[Star].P,M.A[Mate].P))) Mate=K;
                const auto& P = M.A[Star];
                const V2 Delta = M.A[Mate].P-P.P;
                const double Gap = Delta.Size();
                const double Rival = V2::Distance(P.P,M.A[M.NearestOpponent(Star)].P);
                if (Scored && Before==EPlay::Dunk && TwoHands && M.BrokenEnd<0 && P.Landing>0)
                    Beats[Star] = {"Cel_Rim_Pullup",0,true,P.Face};
                else if (Gap>=.55 && Gap<=2.1 && !M.A[Mate].Down && !P.Landing && !M.A[Mate].Landing)
                {
                    // At chest distance reuse the two chest accents with a shared jump.
                    const bool Bump = Gap<1;
                    Beats[Star] = {Bump?"Cel_Chest_Beat":"Cel_High_Five_A",0,true,Delta.GetSafeNormal(),Bump,Mate};
                    Beats[Mate] = {Bump?"Cel_Chest_Beat":"Cel_High_Five_B",0,true,-Delta.GetSafeNormal(),Bump,Star};
                }
                else
                {
                    FName Clip = Super || Before==EPlay::Shot ? "Cel_Crowd_Point" :
                        Rival>=.6 && Rival<=3.5 ? "Cel_Too_Small" : "Cel_Chest_Beat";
                    Beats[Star] = {Clip,-P.Landing,true,Clip=="Cel_Crowd_Point"?V2(0,1):P.Face};
                }
            }
            if (!Scored && Missed>=0 && !M.A[Missed].Down && Beats[Missed].Clip.IsNone())
                Beats[Missed] = {"React_Miss",0,true,M.A[Missed].Face};
            for (int I=0; I<M.PlayerCount(); ++I)
                if (M.A[I].Down && M.A[I].Fallen>1 && M.A[I].Pose!="React_Seated")
                    Beats[I] = {"React_GetUp_Glare",-FMath::Max(0.f,M.A[I].Down-1.2f),true,M.A[I].Face};
        }
        if (M.Phase==EPlay::Carry || M.Phase==EPlay::Inbound) Blocker = Missed = -1;
    }
};

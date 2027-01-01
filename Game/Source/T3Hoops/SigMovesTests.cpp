#include "Match.h"
#include "PowerDunks.h"
#include "HandleRhythm.h"
#include "recast.h"
#include "fixture.h"
CORE_TEST(FSigMovesTest, "T3.Rules.SigMoves")
bool FSigMovesTest::RunTest(const FString&)
{
    using E=SigMoves::ETake;
    using B=SigMoves::EBand;
    // Speeds inside each of Animator 15's bands ([TravelAnimation]).
    const auto& Bands=TravelBands::Get();
    const double Stand=.2, Walk=1.2, Jog=.5*(Bands.JogStart+Bands.JogEnd), Run=.5*(Bands.RunStart+Bands.SprintStart)-.3,
        Sprint=Bands.SprintStart+.5;
    TestTrue(TEXT("Bands follow the walk and jog profile"),SigMoves::Band(Stand)==B::Stand && SigMoves::Band(Walk)==B::Walk &&
        SigMoves::Band(Jog)==B::Jog && SigMoves::Band(Run)==B::Run && SigMoves::Band(Sprint)==B::Sprint);
    // Pick(speed, stick toward defender, gap m, her retreat m/s, stick held)
    TestTrue(TEXT("Neutral B is a crossover"),SigMoves::Pick(Sprint,0,3,1,false)==E::Quick);
    TestTrue(TEXT("Neutral B when tight goes between the legs"),SigMoves::Pick(Stand,0,1,0,false)==E::Between);
    TestTrue(TEXT("Slow sideways is a crossover"),SigMoves::Pick(Walk,0,2,0,true)==E::Quick);
    TestTrue(TEXT("Slow sideways and tight goes between the legs"),SigMoves::Pick(Walk,0,1,0,true)==E::Between);
    TestTrue(TEXT("Slow at her is a crossover"),SigMoves::Pick(Walk,1,2,0,true)==E::Quick);
    TestTrue(TEXT("Jogging sideways goes behind the back"),SigMoves::Pick(Jog,0,1,0,true)==E::Behind);
    TestTrue(TEXT("Fast sideways is a crossover"),SigMoves::Pick(Run,0,2,0,true)==E::Quick);
    TestTrue(TEXT("Driving at her spins"),SigMoves::Pick(Jog,1,1,0,true)==E::Spin && SigMoves::Pick(Run,.9,1.5,0,true)==E::Spin);
    TestTrue(TEXT("Fast while she backs off hesitates"),SigMoves::Pick(Run,1,2,1,true)==E::DropHesitation &&
        SigMoves::Pick(Sprint,.3,3,1,true)==E::DropHesitation);
    TestTrue(TEXT("Jogging while she backs off is not fast"),SigMoves::Pick(Jog,1,2,1,true)==E::Spin);
    TestTrue(TEXT("Stick away steps back at any speed"),SigMoves::Pick(Stand,-1,1,0,true)==E::Back &&
        SigMoves::Pick(Sprint,-.8,1,1,true)==E::Back);
    // Kit moves replace their slot.
    TestTrue(TEXT("Crossover kit replaces both crossover rows only"),SigMoves::KitReplaces(TEXT("Crossover:StepBack"),E::Quick) &&
        SigMoves::KitReplaces(TEXT("Crossover:LongStride"),E::Between) && SigMoves::KitReplaces(TEXT("Crossover:DropStep"),E::Auto) &&
        !SigMoves::KitReplaces(TEXT("Crossover:StepBack"),E::Spin) && !SigMoves::KitReplaces(TEXT("Crossover:StepBack"),E::Behind) &&
        !SigMoves::KitReplaces(TEXT("Handle:CurtainCall"),E::Quick));
    constexpr int Size = 3;
    for (int Mode:{0,1,2})
    {
        FMatch M;
        M.Start(0,119,nullptr,180,false);
        M.Gain(0);
        M.Live=3;
        Recast(M, 0, Mode==1 ? "val_kovacs" : "ji_yeon_park");
        M.Data[0].Handle=Mode==1 ? 55 : 90; // Rows follow the Id.
        auto& P=M.A[0];
        P.Fuel=Mode==2 ? 0.f : 80.f;
        const float Fuel=P.Fuel;
        FCommands C;
        C.SigHeld=C.Pick=true;
        M.Act(0,C,1.f/60);
        TestTrue(TEXT("Normal fallback or equipped move"),P.CrossAge && !P.Call &&
            P.SigSerial==(Mode==0 ? 1 : 0) &&
            P.Fuel==Fuel-(Mode==0 ? M.SigSlots(0).Cost : 0.f));
    }
    using S=SigMoves::EMove;
    for (auto Expected:{S::Shot,S::Dunk,S::Pass,S::Post,S::Board})
    {
        FMatch M;
        M.Start(0,119,nullptr,180,false);
        M.Gain(0);
        M.Live=3;
        auto& P=M.A[0];
        P.P=M.Rim(0)-V2(Expected==S::Shot ? 7. : 1.,0.);
        P.Face={1,0};
        P.Fuel=80;
        for (int J:M.Opponents(0)) M.A[J].P=M.Rim(1);
        M.A[1].P=P.P+V2(0,4);
        M.A[2].P=P.P-V2(0,4);
        FCommands C;
        C.SigHeld=true;
        constexpr float Dt=1.f/60;
        if (Expected==S::Pass)
        {
            Recast(M, 0, "ishani_menon");
            C.Pass=true;
            C.PassTarget=1;
        }
        else if (Expected==S::Board)
        {
            Recast(M, 0, "amara_okafor");
            M.Phase=EPlay::Loose;
            M.RimHit=true;
            P.Rank=10;
            C.Jump=true;
        }
        else if (Expected==S::Post)
        {
            Recast(M, 0, "sina_taufa");
            C.Jump=C.Post=true;
        }
        else
        {
            Recast(M, 0, Expected==S::Shot ? "dani_reyes" : "val_kovacs");
            C.Shoot=true;
        }
        M.Act(0,C,Dt);
        // The press owns the modifier through a later shot commit.
        if (C.Shoot)
        {
            M.LocalTeams=true;
            for (int I:M.Players()) M.Cpu[I]=false;
            for (int K=0;K<16 && P.Hold && !P.Committed;++K) M.Step(Dt,{});
        }
        TestTrue(*FString::Printf(TEXT("%s routes once"),SigMoves::Label(Expected)),
            P.LastSig==Expected && P.SigSerial==1 && (C.Shoot || P.Fuel==65));
    }
    return true;
}

CORE_TEST(FSigMovesShammgodTest, "T3.Rules.SigMovesShammgod")
bool FSigMovesShammgodTest::RunTest(const FString&)
{
    double RightSide=0; // The right-hand take's lateral travel, which the left hand mirrors.
    for (int Mode:{0,1,2,3})
    {
        // 0: LT+B from the right hand plays the Shammgod. 1: from the left hand it plays mirrored
        // and exits right. 2: B alone is the context move. 3: LT+B on defense is not a move.
        FMatch M;
        M.Start(0,119,nullptr,180,false);
        M.Gain(0);
        M.Live=3;
        const int I=Mode==3 ? M.Opponents(0)[0] : 0;
        Recast(M, 0, "tala_dizon");
        M.Data[0].Handle=80;
        auto& P=M.A[0];
        P.Left=Mode==1;
        P.Fuel=80;
        FCommands C;
        C.Pick=true;
        C.SigHeld=Mode!=2;
        if (Mode==3)
        {
            Recast(M, I, "tala_dizon");
            M.Data[I].Handle=80;
            M.A[I].Fuel=80;
        }
        M.Act(I,C,1.f/60);
        const bool Sig=P.MoveClip=="UL_Tala_Shammgod";
        const double Lateral=(M.Rim(0)-P.P).GetSafeNormal()^P.Stride;
        if (Mode==0) RightSide=Lateral;
        if (Mode==0)
            TestTrue(TEXT("Shammgod plays and ends in the left hand"),Sig && P.SigId=="Shammgod" && P.CrossAge>0 &&
                P.Left && P.Fuel==80-M.SigSlots(0).Cost && P.LastSig==SigMoves::EMove::Handle);
        else if (Mode==1)
            TestTrue(TEXT("Left hand plays the mirrored Shammgod"),Sig && P.CrossAge>0 && !P.Left && Lateral*RightSide<0 &&
                P.SigMove==SigMoves::EMove::Handle && P.Fuel==80-M.SigSlots(0).Cost);
        else if (Mode==2)
            TestTrue(TEXT("B alone is free"),!Sig && P.CrossAge>0 && P.SigSerial==0 && P.Fuel==80);
        else
            TestTrue(TEXT("Defense ignores it"),M.A[I].SigSerial==0 && M.A[I].Fuel==80 && !P.CrossAge);
    }
    return true;
}

CORE_TEST(FCrossoverClockTest, "T3.Rules.CrossoverClock")
bool FCrossoverClockTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(0,119,nullptr,180,false);
    constexpr float Dt=1.f/60;
    for (FName Clip : {FName("OB_Quick_L"),FName("OB_Quick_R"),FName("OB_Quick_L_Repeat"),FName("OB_Quick_R_Repeat")})
    {
        const auto& D=M.MoveTiming(Clip);
        TestTrue(TEXT("Quick uses 57 ticks on both hands and repeats"),
            FMath::IsNearlyEqual(D.DurationS,57*Dt,.0001f));
        TestTrue(TEXT("Resolve on the last beat"),FMath::IsNearlyEqual(D.BreakResolveS,D.DurationS,.0001f));
        TestTrue(TEXT("The plant loads opposite the exit before covering a full stride"),
            D.Progress(.5f*D.DurationS)<0 && FMath::IsNearlyEqual(D.Progress(D.DurationS),1.f,.0001f));
    }
    return true;
}

CORE_TEST(FStickDribbleTest, "T3.Rules.StickDribble")
bool FStickDribbleTest::RunTest(const FString&)
{
    // Optional right stick on Animator 14's double-crossover take: a flick plays OB_DoubleCross
    // from its starting hand and, unreturned, exits at ChainCancelEndS in the other hand. A flick
    // back returns it on the same clip, clock and read: buffered, at ChainCancelStartS; later, on
    // its own frame. The double exits at BreakResolveS in the starting hand. Separate crossovers
    // keep the ResetGapS repeat rule.
    constexpr float Dt=1.f/60;
    for (int Mode:{0,1,2,3,4,5})
    {
        // 0: flick back at 0.15 s (buffered). 1: flick back after the marker (late).
        // 2: B, then a stick flick back (only stick crossovers return).
        // 3: the read wins with an ankle break; the flick back still finishes the double.
        // 4: no flick back: the single, then a separate flick keeps the repeat rule.
        // 5: a flick back after the single exited is no double.
        FMatch M;
        M.Start(0,119,nullptr,180,false);
        M.Gain(0);
        M.Live=3;
        Recast(M, 0, "val_kovacs");
        M.Data[0].Handle=55;
        auto& P=M.A[0];
        const V2 In=(M.Rim(0)-P.P).GetSafeNormal(), Side=In.GetRotated(90.);
        // A set, planted defender would make the reactive picker go behind the back.
        for (int J:M.Opponents(0)) { M.A[J].Stance=1.f; M.A[J].Plant=1.f; }
        if (Mode==3)
        {
            // Force the read to win, severe.
            M.Basics=true;
            M.Cpu[0]=false;
            const int J=M.Opponents(0)[0];
            P.Face=In;
            P.Mark=J;
            M.A[J].P=P.P+In*1.;
            M.A[J].Face=-In;
            M.A[J].Velocity={};
            M.T.DefenderReads.AnkleBreakerPct=100;
            M.Data[0].Handle=99;
            M.Data[J].Steal=1;
        }
        const bool StartLeft=P.Left;
        FCommands First;
        if (Mode==2) First.Pick=true;
        else First.Flick=Side;
        M.Act(0,First,Dt);
        if (Mode==3)
        {
            // The defender hard-commits to the fake: stick toward it with turbo (DribbleRead.h).
            auto& Q=M.A[M.Opponents(0)[0]];
            Q.ReadMove=P.Read.Fake;
            Q.ReadTurbo=true;
        }
        const FName Clip=P.MoveClip;
        const auto& D=M.MoveTiming(Clip);
        if (Mode!=2)
        {
            TestTrue(TEXT("A stick flick is the single crossover on the double-crossover take"),
                Clip==FName(StartLeft ? TEXT("OB_DoubleCross_L") : TEXT("OB_DoubleCross_R")) &&
                M.Message==(P.Repeat ? TEXT("WIDE CROSS") : TEXT("CROSSOVER")) && P.StickCross==1);
            TestTrue(TEXT("The single transfers the ball"),P.Left!=StartLeft);
            TestTrue(TEXT("Stick return, single exit and double exit are on ticks 17, 34 and 68"),
                FMath::IsNearlyEqual(D.ChainCancelStartS,17*Dt,.0001f) &&
                FMath::IsNearlyEqual(D.ChainCancelEndS,34*Dt,.0001f) && FMath::IsNearlyEqual(D.BreakResolveS,68*Dt,.0001f));
        }
        const bool Started=P.CrossAge>0 && (Mode==2 || P.StickCross);
        const int Back=Mode==1 ? FMath::CeilToInt(.40f/Dt) : Mode==5 ? FMath::CeilToInt((D.ChainCancelEndS+.05f)/Dt) : 9;
        bool Double=false, Ankle=false, Finish=false, Exposed=false, SameClip=false, Rewound=false, Hand=false;
        float Commit=-1, Latency=-1, End=-1, Last=P.CrossAge;
        for (int K=1;K<240;++K)
        {
            M.Live+=Dt;
            FCommands C;
            if (K==Back && Mode!=4) C.Flick=-Side;
            M.Act(0,C,Dt);
            if (P.CrossAge && P.CrossAge<Last) Rewound=true;
            if (!Double && M.Message==TEXT("ANKLE BREAK")) Ankle=true;
            if (Double && P.CrossAge && M.Window(0,0.f)) Exposed=true;
            if (!Double && M.Message==TEXT("DOUBLE CROSSOVER"))
            {
                Double=true;
                Commit=P.CrossAge;
                Latency=(K-Back)*Dt;
                SameClip=P.MoveClip==Clip && P.StickCross==3;
                Hand=P.Left==StartLeft;
                Finish=P.Read.Finish && P.Read.Resolved && P.Read.Won;
                Exposed=M.Window(0,0.f);
            }
            if (P.CrossAge) Last=P.CrossAge;
            else if (End<0) End=Last;
            if (!P.CrossAge && !P.Extra && K>Back) break;
        }
        if (Mode==0 || Mode==3)
            TestTrue(FString::Printf(TEXT("A buffered flick back commits at the chain-cancel marker (%.3f s)"),Commit),
                Double && Commit>=D.ChainCancelStartS-UE_KINDA_SMALL_NUMBER && Commit<=D.ChainCancelStartS+Dt+UE_KINDA_SMALL_NUMBER);
        if (Mode==1)
            TestTrue(FString::Printf(TEXT("A later flick back commits on its own frame (%.3f s)"),Latency),Double && Latency>=0 && Latency<=.15f);
        if (Mode<=1 || Mode==3)
        {
            TestTrue(TEXT("The return keeps the clip and clock and restores the starting hand"),SameClip && !Rewound && Hand);
            TestTrue(FString::Printf(TEXT("The double exits at BreakResolveS (%.3f s)"),End),
                FMath::IsNearlyEqual(End,D.BreakResolveS,Dt+.001f));
        }
        if (Mode==3)
        {
            TestTrue(TEXT("Ankle break, then the flick back still plays the double crossover"),Started && Ankle && Double);
            TestTrue(TEXT("A won read keeps its result through the return"),Finish);
            TestTrue(TEXT("A won read's return never exposes the ball"),!Exposed && M.Owner==0 && !P.Turnovers);
        }
        if (Mode==2 || Mode==4 || Mode==5) TestTrue(TEXT("No double crossover"),Started && !Double);
        if (Mode==4)
        {
            TestTrue(FString::Printf(TEXT("The single exits at ChainCancelEndS in the other hand (%.3f s)"),End),
                FMath::IsNearlyEqual(End,D.ChainCancelEndS,Dt+.001f) && P.Left!=StartLeft);
            M.Live=FMath::Max(M.Live,P.LastCross+M.T.CooldownS);
            const float Prior=P.LastCross;
            FCommands C;
            C.Flick=-Side;
            M.Act(0,C,Dt);
            TestTrue(TEXT("A separate crossover keeps the ResetGapS repeat rule"),P.CrossAge>0 &&
                P.Repeat==(M.Live-Prior<=M.T.ResetGapS+.0001f) && M.Message!=TEXT("DOUBLE CROSSOVER"));
        }
    }
    return true;
}

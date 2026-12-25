#include "Match.h"
#include "PowerDunks.h"
#include "HandleRhythm.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSigMovesTest,"T3.Rules.SigMoves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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
    for (int Size:{2,3})
    for (int Mode:{0,1,2})
    {
        FMatch M;
        M.Start(0,119,nullptr,180,false,FString(),Size);
        M.Gain(0);
        M.Live=3;
        M.Data[0].Id=Mode==1 ? "val_kovacs" : "ji_yeon_park";
        M.Data[0].Handle=Mode==1 ? 55 : 90; // Rows follow the Id.
        auto& P=M.A[0];
        P.Fuel=Mode==2 ? 0.f : 80.f;
        const float Fuel=P.Fuel, Power=M.TeamPower(0);
        FCommands C;
        C.SigHeld=C.Pick=true;
        M.Act(0,C,1.f/60);
        TestTrue(TEXT("Normal fallback or equipped move"),P.CrossAge && !P.Call &&
            P.SigSerial==(Mode==0 ? 1 : 0) && M.TeamPower(0)==Power &&
            P.Fuel==Fuel-(Mode==0 ? M.SigSlots(0).Cost : 0.f));
    }
    using S=SigMoves::EMove;
    for (auto Expected:{S::Shot,S::Dunk,S::Pass,S::Post,S::Board})
    {
        FMatch M;
        M.Start(0,119,nullptr,180,false,FString(),3);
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
            M.Data[0].Id="ishani_menon";
            C.Pass=true;
            C.PassTarget=1;
        }
        else if (Expected==S::Board)
        {
            M.Data[0].Id="amara_okafor";
            M.Phase=EPlay::Loose;
            M.RimHit=true;
            P.Rank=10;
            C.Jump=true;
        }
        else if (Expected==S::Post)
        {
            M.Data[0].Id="sina_taufa";
            C.Jump=C.Post=true;
        }
        else
        {
            M.Data[0].Id=Expected==S::Shot ? "dani_reyes" : "val_kovacs";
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSigMovesDataTest,"T3.Rules.SigMovesData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSigMovesDataTest::RunTest(const FString&)
{
    // Every hero ships a loadout that fits its buttons and its requirements. Turbo only.
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Roster"),Roster)) return false;
    int Heroes=0;
    for (const auto& Row : Roster->GetRowMap())
    {
        const auto& D=*reinterpret_cast<const FAthleteRow*>(Row.Value);
        const auto L=SigMoves::Defaults(D.Id);
        ++Heroes;
        int Equipped=0;
        struct FSlot { TCHAR Button; SigMoves::EMove Kind; FName Id; };
        for (const FSlot& S : {FSlot{'X',L.X,L.XId},FSlot{'A',L.A,L.AId},FSlot{'B',L.B,L.BId},FSlot{'Y',L.Y,L.YId}})
        {
            if (S.Kind==SigMoves::EMove::Empty) continue;
            ++Equipped;
            TestTrue(*FString::Printf(TEXT("%s %c fits"),*D.Id.ToString(),S.Button),SigMoves::CanEquip(S.Id,S.Button,D.Handle));
        }
        TestTrue(*FString::Printf(TEXT("%s has a signature move"),*D.Id.ToString()),Equipped>0 && L.Cost>0);
    }
    TestEqual(TEXT("All 26 heroes"),Heroes,26);
    const auto* Shammgod=SigMoves::FindMove("Shammgod");
    TestTrue(TEXT("Shammgod reuses the dribble portion of Lights Out"),Shammgod && Shammgod->Clip=="UL_Tala_Shammgod" &&
        Shammgod->EndFrame==43 && Shammgod->AnkleBreaker && !M.MoveTiming(Shammgod->Clip).Root.IsEmpty() &&
        M.MoveTiming(Shammgod->Clip).bSwitchesHand);
    TestTrue(TEXT("Shammgod has no rating gate"),SigMoves::CanEquip("Shammgod",TEXT('B'),40) && Shammgod && Shammgod->MinHandle<=0);
    TestFalse(TEXT("A pass is not a dribble"),SigMoves::CanEquip("SigPass",TEXT('B'),99));
    // A future loadout overrides the default per seat.
    M.SigEquip[0]=SigMoves::Defaults("val_kovacs");
    M.SigEquipped[0]=true;
    TestTrue(TEXT("Equipped override"),M.SigSlots(0).X==SigMoves::EMove::Dunk);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSigMovesShammgodTest,"T3.Rules.SigMovesShammgod",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSigMovesShammgodTest::RunTest(const FString&)
{
    double RightSide=0; // The right-hand take's lateral travel, which the left hand mirrors.
    for (int Mode:{0,1,2,3})
    {
        // 0: LT+B from the right hand plays the Shammgod. 1: from the left hand it plays mirrored
        // and exits right. 2: B alone is the context move. 3: LT+B on defense is not a move.
        FMatch M;
        M.Start(0,119,nullptr,180,false,FString(),3);
        M.Gain(0);
        M.Live=3;
        const int I=Mode==3 ? M.Opponents(0)[0] : 0;
        M.Data[0].Id="tala_dizon";
        M.Data[0].Handle=80;
        auto& P=M.A[0];
        P.Left=Mode==1;
        P.Fuel=80;
        const float Power=M.TeamPower(0);
        FCommands C;
        C.Pick=true;
        C.SigHeld=Mode!=2;
        if (Mode==3)
        {
            M.Data[I].Id="tala_dizon";
            M.Data[I].Handle=80;
            M.A[I].Fuel=80;
        }
        M.Act(I,C,1.f/60);
        const bool Sig=P.MoveClip=="UL_Tala_Shammgod";
        const double Lateral=(M.Rim(0)-P.P).GetSafeNormal()^P.Stride;
        if (Mode==0) RightSide=Lateral;
        if (Mode==0)
            TestTrue(TEXT("Shammgod plays and ends in the left hand"),Sig && P.SigId=="Shammgod" && P.CrossAge>0 &&
                P.Left && P.Fuel==80-M.SigSlots(0).Cost && M.TeamPower(0)==Power && P.LastSig==SigMoves::EMove::Handle);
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSigMovesTracedTest,"T3.Rules.SigMovesTraced",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSigMovesTracedTest::RunTest(const FString&)
{
    using E=SigMoves::ETake;
    const auto& Bands=TravelBands::Get();
    const double Run=.5*(Bands.RunStart+Bands.SprintStart)-.3, Sprint=Bands.SprintStart+.5;
    // Running sideways within the traced trigger distance (1.65 m) is the push crossover.
    TestTrue(TEXT("Fast sideways and tight is a push cross"),SigMoves::Pick(Run,0,1.2,0,true)==E::PushCross &&
        SigMoves::Pick(Sprint,.3,1.6,0,true)==E::PushCross);
    TestTrue(TEXT("Fast sideways with room is a crossover"),SigMoves::Pick(Run,0,2,0,true)==E::Quick);
    TestTrue(TEXT("A crossover kit replaces the push cross"),SigMoves::KitReplaces(TEXT("Crossover:StepBack"),E::PushCross));
    TestTrue(TEXT("In and out is Signature-only"),SigMoves::Slot(E::InAndOut).IsNone());

    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    // The alias keeps OB_Behind's beats: the traced takes' rhythm keys (from their source
    // markers) must match the base family's. Compiled data, so committed lanes check it too.
    for (const auto& Alias : SigMoves::Aliases())
    {
        const HandleRhythm::FTake *Take=nullptr, *Base=nullptr;
        for (const auto& K : HandleRhythm::Takes)
        {
            if (Alias.Family==K.Family) Take=&K;
            if (Alias.Base==K.Family) Base=&K;
        }
        bool Same=Take && Base && Take->Count==Base->Count;
        for (int K=0; Same && K<Take->Count; ++K)
            Same=Take->Keys[K].Beat==Base->Keys[K].Beat && Take->Keys[K].Frame==Base->Keys[K].Frame;
        TestTrue(*(Alias.Family+TEXT(" shares its base beats")),Same);
    }
    for (const auto& Alias : SigMoves::Aliases())
        for (const TCHAR* Suffix : {TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
        {
            const FString Name=TEXT("OB_")+Alias.Family+Suffix, BaseName=TEXT("OB_")+Alias.Base+Suffix;
            const auto* Got=M.T.MoveTiming.Find(FName(*Name));
            const auto& Want=M.MoveTiming(FName(*BaseName));
            TestTrue(*(Name+TEXT(" has the base profile")),Got && Got->DurationS==Want.DurationS &&
                Got->BreakResolveS==Want.BreakResolveS && Got->FirstExposureSStart==Want.FirstExposureSStart &&
                Got->RepeatExposureSEnd==Want.RepeatExposureSEnd && Got->bSwitchesHand==Alias.bSwitchesHand);
        }

    for (int Mode:{0,1,2})
    {
        // 0: LT+B plays the in-and-out with the edge. 1: no turbo keeps the context move.
        // 2: the context push cross switches hands.
        FMatch G;
        G.Start(0,119,nullptr,180,false,FString(),3);
        G.Gain(0);
        G.Live=3;
        G.Data[0].Id="mina_takahashi";
        G.Data[0].Handle=68;
        auto& P=G.A[0];
        P.Fuel=Mode==1 ? 0.f : 80.f;
        const bool Left=P.Left;
        if (Mode==2) G.StartCross(0,{1,0},false,false,0,false,E::PushCross);
        else
        {
            FCommands C;
            C.Pick=C.SigHeld=true;
            G.Act(0,C,1.f/60);
        }
        const FString Clip=P.MoveClip.ToString();
        if (Mode==0)
            TestTrue(TEXT("LT+B in and out"),Clip.StartsWith(TEXT("OB_InAndOut")) && P.Left==Left && P.SigSerial==1 &&
                P.LastSig==SigMoves::EMove::Handle && G.Message==TEXT("IN AND OUT"));
        else if (Mode==1)
            TestTrue(TEXT("Unpaid LT+B is the context move"),P.CrossAge>0 && !Clip.StartsWith(TEXT("OB_InAndOut")) && P.SigSerial==0);
        else
            TestTrue(TEXT("Push cross"),Clip.StartsWith(TEXT("OB_PushCross")) && P.Left!=Left && G.Message==TEXT("PUSH CROSS"));
    }

    // Dunk_H and Dunk_I are active tracks. With DunkLimits on, only their Signature dunks reach 3.6-4.5 m.
    const int H=PowerDunks::TrackFor("Dunk_H",4.), I=PowerDunks::TrackFor("Dunk_I",4.);
    TestTrue(TEXT("Double pump and euro tracks are active"),H>=0 && I>=0 && PowerDunks::Timing(H)->Weight>0 &&
        FName(PowerDunks::Timing(I)->Clip)=="Dunk_I");
    TestTrue(TEXT("Out of band or not a track"),PowerDunks::TrackFor("Dunk_H",6.)<0 && PowerDunks::TrackFor("Dunk_Long",4.)<0);
    TestTrue(TEXT("Loadouts"),SigMoves::Defaults("val_kovacs").XId=="SigDunkDoublePump" &&
        SigMoves::Defaults("luana_ferraz").XId=="SigDunkEuro" && SigMoves::Defaults("mina_takahashi").BId=="SigDribble");
    for (int Paid:{1,0})
    {
        // Ji-yeon (Finish 64) has no long lane rating: only her paid euro step takes off from 4 m.
        FMatch D;
        D.Start(0,119,nullptr,180,false,FString(),3);
        D.Gain(0);
        D.Live=3;
        D.Data[0].Id="ji_yeon_park";
        auto& P=D.A[0];
        P.P=D.Rim(0)-V2(4.,0.);
        for (int J:D.Opponents(0)) D.A[J].P=D.Rim(1);
        P.Finish=EFinish::Power;
        P.PressD=4;
        P.Fuel=80;
        P.SigMove=Paid ? SigMoves::EMove::Dunk : SigMoves::EMove::Empty;
        P.SigId=Paid ? FName("SigDunkEuro") : NAME_None;
        FCommands Drive;
        Drive.Move=V2(1,0);
        Drive.Turbo=true;
        Drive.SigHeld=Paid==1;
        P.Velocity=Drive.Move*D.T.DriveSpeed;
        TestEqual(TEXT("Only LT opens her 4 m takeoff"),D.CanPowerDunk(0,Drive),Paid==1);
        D.LaunchGather(0);
        const auto* Track=PowerDunks::Timing(D.DunkIndex);
        if (Paid) TestTrue(TEXT("Signature euro step plays its track for DunkCost"),D.Phase==EPlay::Dunk && Track &&
            FName(Track->Clip)=="Dunk_I" && P.Fuel==80-D.T.DunkCost);
        else TestTrue(TEXT("Without it she finishes at the rim"),D.Phase!=EPlay::Dunk && P.Fuel==80);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStickDribbleTest,"T3.Rules.StickDribble",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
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
        M.Start(0,119,nullptr,180,false,FString(),3);
        M.Gain(0);
        M.Live=3;
        M.Data[0].Id="val_kovacs";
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
            TestTrue(TEXT("Contract markers"),FMath::IsNearlyEqual(D.ChainCancelStartS,.266667f,.002f) &&
                FMath::IsNearlyEqual(D.ChainCancelEndS,.533333f,.002f) && FMath::IsNearlyEqual(D.BreakResolveS,1.066667f,.002f));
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
#endif

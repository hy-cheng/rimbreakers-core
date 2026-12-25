#include "TrioCues.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/AutomationTest.h"
#include "Styling/CoreStyle.h"
#include "CourtSeats.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioReceiverTest,"T3.HUD.Trio.Receiver",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioReceiverTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    for (int I:M.Players())
    {
        const auto Pair=M.Teammates(I);
        for (int J:Pair)
        for (bool Requested:{false,true})
        {
            M.Gain(I);
            M.Live=1;
            M.A[I].P={};
            M.A[Pair[0]].P={2,-3};
            M.A[Pair[1]].P={2,3};
            for (int D:M.Opponents(I)) M.A[D].Prev=M.A[D].P={-9,0};
            FTrioCues::FFrame Frame;
            Frame.Controlled[I]=true;
            Frame.FloorArea=FBox2D({40,185},{1560,860});
            Frame.Feet[J]={910,540};
            auto& Intent=Frame.Intent;
            Intent.Move=M.A[J].P.GetSafeNormal();
            M.A[I].Face=-Intent.Move;
            if (Requested) { Intent.PassTarget=J; Intent.Move*=-1; }
            const auto Preview=FTrioCues::Layout(M,Frame);
            TestTrue(TEXT("One preview, including slot five"),Preview.Highlight(J) && !Preview.Committed);
            M.OrientForPass(I,Intent,1.f/120);
            TestEqual(TEXT("Same receiver at turn"),M.PassReceiver,Preview.Target);
            Intent.Move*=-1;
            Intent.PassTarget=INDEX_NONE;
            Frame.Controlled[I]=false;
            const auto Turn=FTrioCues::Layout(M,Frame);
            TestTrue(TEXT("No retarget on stick or control change"),Turn.Committed && Turn.Highlight(J));
            if (M.A[I].Throw.Left) M.OrientForPass(I,Intent,M.A[I].Throw.Left);
            const auto Flight=FTrioCues::Layout(M,Frame);
            TestTrue(TEXT("Release stays attached"),M.Phase==EPlay::Pass && Flight.Highlight(J) &&
                Flight.Committed && Flight.Slot[J].OnScreen);
            M.Elapsed=M.Duration;
            M.PassFlight(1,M.Duration);
            TestEqual(TEXT("Unobstructed catch matches preview"),M.Owner,Preview.Target);
            TestEqual(TEXT("Retire on catch"),FTrioCues::Layout(M,Frame).Target,INDEX_NONE);
        }
    }
    FTrioCues::FFrame Frame;
    Frame.Controlled[3]=true;
    M.Gain(3);
    M.A[4].Down=M.A[5].Down=1;
    TestFalse(TEXT("No downed fallback"),FTrioCues::Layout(M,Frame).Highlight(4));
    TestEqual(TEXT("No legal outlet"),FTrioCues::Layout(M,Frame).Target,INDEX_NONE);
    M.A[4].Down=M.A[5].Down=0;
    M.NextReceiver=5;
    M.Restart(1);
    TestTrue(TEXT("Inbound"),FTrioCues::Layout(M,Frame).Highlight(5));
    M.Gain(3);
    M.BeginPass(3,false,{},5);
    M.Gain(2);
    TestEqual(TEXT("Interception removes previous highlight"),FTrioCues::Layout(M,Frame).Target,INDEX_NONE);
    M.Gain(5);
    M.Phase=EPlay::Dunk;
    M.Alley.Index=0;
    M.PassReceiver=5;
    TestTrue(TEXT("Oop identity after ownership transfer"),FTrioCues::Layout(M,Frame).Highlight(5));
    M.AlleyCaught=true;
    TestFalse(TEXT("Oop catch clears"),FTrioCues::Layout(M,Frame).Highlight(5));

    // Same neutral stick, different pass chords. Preview before seat routing
    // has filled PassTarget, then check the receiver locked by the turn.
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Gain(0);
    M.Live=2;
    M.A[0].P=M.Ball=M.Rim(0)-V2(4.8,3);
    M.Data[2].Finish=86;
    M.A[1].P=M.Rim(0)-V2(2.1,2.5);
    M.A[2].P=M.Rim(0)-V2(4.2,0);
    M.A[2].Route=ERoute::Roll;
    M.A[2].Fuel=M.T.MaxTurbo;
    for (int D:M.Opponents(0)) M.A[D].P=M.Rim(1);
    Frame.Controlled[0]=true;
    Frame.Intent.Pass=true;
    TestEqual(TEXT("Neutral pass"),FTrioCues::Layout(M,Frame).Target,1);
    Frame.Intent.Lob=Frame.Intent.Turbo=true;
    M.A[2].Velocity={};
    M.A[3].P=M.A[2].P+V2(0,1.2);
    M.A[3].Fuel=M.T.MaxTurbo;
    TestEqual(TEXT("Guarded roller loses to the open outlet"),FTrioCues::Layout(M,Frame).Target,1);
    M.A[3].P=M.Rim(1);
    const auto Roller=FTrioCues::Layout(M,Frame);
    TestTrue(TEXT("Neutral alley preview follows roller"),Roller.Highlight(2) && !Roller.Committed);
    FCommands Held;
    Held.OopHeld=true;
    const auto Preview=FTrioCues::ReadPlay(M,Held,true);
    TestTrue(TEXT("Held RB anticipates the actual alley before A"),Preview.Preview()==Roller.Target && Preview.Oop);
    TestTrue(TEXT("Defense and Watch do not target"),FTrioCues::ReadPlay(M,Held,false).Preview()==INDEX_NONE);
    M.Phase=EPlay::Shot;
    TestEqual(TEXT("Release clears preview even while the shooter remains selected"),
        FTrioCues::Layout(M,Frame).Preview(),INDEX_NONE);
    M.Phase=EPlay::Carry;
    M.A[0].Throw.Left=.1f;
    M.PassReceiver=INDEX_NONE;
    TestEqual(TEXT("No speculative target during a throw"),FTrioCues::ReadPlay(M,Held,true).Preview(),INDEX_NONE);
    M.A[0].Throw.Left=0;
    M.OrientForPass(0,Frame.Intent,1.f/60);
    TestEqual(TEXT("Alley release matches preview"),M.PassReceiver,Roller.Target);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioRingReadTest,"T3.HUD.Trio.RingRead",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioRingReadTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Live=3;
    for (int Owner:M.Players())
    {
        M.Gain(Owner);
        M.Matchups(Owner);
        FCommands Intent;
        Intent.PassTarget=M.Teammates(Owner).Last();
        const auto Rings=FTrioCues::ReadPlay(M,Intent,true);
        int Targets=0, Links=0;
        for (int I:M.Players())
        {
            const auto& Slot=Rings.Slot[I];
            TestTrue(TEXT("World ring state needs no name or projection"),Slot.CardLabel.IsEmpty() && !Slot.OnScreen);
            if (Rings.Highlight(I)) ++Targets;
            if (Slot.Mark==INDEX_NONE) continue;
            ++Links;
            TestTrue(TEXT("Each matchup originates at a defender and has a reciprocal assignment"),
                M.TeamOf(I)!=M.Team && M.IsPlayer(Slot.Mark) && M.TeamOf(Slot.Mark)==M.Team &&
                M.A[Slot.Mark].Mark==I);
        }
        TestTrue(TEXT("One receiver and three links"),Targets==1 && Rings.Highlight(Intent.PassTarget) &&
            !Rings.Committed && Links==M.TeamSize);
        const int Defender=M.A[Intent.PassTarget].Mark;
        if (!TestTrue(TEXT("Receiver has a defender"),M.IsPlayer(Defender))) return false;
        M.A[Intent.PassTarget].Mark=INDEX_NONE;
        const auto Switching=FTrioCues::ReadPlay(M,Intent,true);
        TestTrue(TEXT("Drop a stale link during a switch without losing the receiver"),
            Switching.Slot[Defender].Mark==INDEX_NONE && Switching.Highlight(Intent.PassTarget));
        M.A[Intent.PassTarget].Mark=Defender;
        const auto Spectator=FTrioCues::ReadPlay(M,Intent,false);
        TestTrue(TEXT("Watch still shows assignments without guessing a pass"),
            Spectator.Target==INDEX_NONE && Spectator.Slot[Defender].Mark==Intent.PassTarget);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioLayoutTest,"T3.HUD.Trio.Layout",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioLayoutTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(1,119,nullptr,180,false,FString(),3);
    M.Gain(3);
    M.Matchups(3);
    M.Live=3;
    M.ConfigureQuickMatch();
    M.Economy.Enabled=true;
    M.Data[5].DisplayName=TEXT("Nad\u00E8ge");
    M.A[4].Route=ERoute::Set;
    M.A[5].Route=ERoute::Roll;
    FTrioCues::FFrame F;
    F.Intent.PassTarget=5;
    F.Controlled[3]=F.Controlled[0]=true;
    TArray<FBox2D> Occupied;
    for (int Height:{720,1080})
    for (bool Behind:{false,true})
    {
        const double S=Height/900.;
        F.FloorArea=FBox2D(V2(40,185)*S,V2(1560,860)*S);
        F.Score=FBox2D(V2(466,28)*S,V2(1063,101)*S);
        F.Occupied=&Occupied;
        Occupied.Reset();
        // Existing ball, banner, control ring and input prompt reservations.
        for (V2 P:{V2(800,480),V2(800,180),V2(800,600),V2(800,670)})
            Occupied.Add(FBox2D((P-V2(49,25))*S,(P+V2(49,25))*S));
        for (int I:M.Players())
        {
            const int Side=M.TeamOf(I), K=I-M.First(Side);
            const V2 Top(Side ? 1152 : 80,42+96*K);
            F.Strip[I]=FBox2D(Top*S,(Top+V2(368,84))*S);
            F.Feet[I]=V2(300+400*K,400+Side*200)*S;
        }
        if (Behind) { F.Feet[4].X=-80*S; F.Feet[5].X=1680*S; }
        const auto C=FTrioCues::Layout(M,F);
        TestEqual(TEXT("Preserve four reservations, add score and six strips"),Occupied.Num(),11);
        for (int A=0;A<Occupied.Num();++A)
        {
            TestTrue(TEXT("Inside viewport"),FBox2D(V2::ZeroVector,V2(1600,900)*S).IsInside(Occupied[A]));
            for (int B=0;B<A;++B) TestFalse(TEXT("Disjoint reservations"),Occupied[A].Intersect(Occupied[B]));
        }
        TestTrue(TEXT("Both outlets offscreen retain one highlighted edge"),
            C.Highlight(5) && !C.Highlight(4) && C.Slot[5].CardLabel==TEXT("NAD\u00C8GE"));
        TestTrue(TEXT("Leave offscreen cues to HUD"),
            C.Slot[4].OnScreen==!Behind && C.Slot[5].OnScreen==!Behind);
        TestTrue(TEXT("Strips retain screen and roll cues in both views"),
            C.Slot[4].Screen && !C.Slot[4].Roll && C.Slot[5].Roll && !C.Slot[5].Screen);
        for (int I:M.Players())
        {
            TestFalse(TEXT("Roster identity"),C.Slot[I].CardLabel.IsEmpty());
            TestEqual(TEXT("Ring identity"),C.Slot[I].Controlled,F.Controlled[I]);
            if (M.TeamOf(I)==0)
                TestTrue(TEXT("Guard identifies current mark"),C.Slot[I].Mark==M.A[I].Mark &&
                    M.IsPlayer(C.Slot[I].Mark) && M.A[C.Slot[I].Mark].Mark==I);
            TestTrue(TEXT("Spendability follows the shared gameplay budget"),
                C.Slot[I].SignatureLeft==M.RemainingUses(I,false) && C.Slot[I].UltimateLeft==M.RemainingUses(I,true));
        }
    }
    F.Occupied=nullptr;
    Swap(M.A[0].Mark,M.A[2].Mark);
    M.A[M.A[0].Mark].Mark=0;
    M.A[M.A[2].Mark].Mark=2;
    TestEqual(TEXT("Switch on next frame"),FTrioCues::Layout(M,F).Slot[0].Mark,M.A[0].Mark);
    M.LegendaryActor=3;
    auto Frozen=FTrioCues::Layout(M,F);
    TestTrue(TEXT("No duplicate legendary overlay"),Frozen.Target==INDEX_NONE && Frozen.Slot[0].Mark==INDEX_NONE &&
        !Frozen.Slot[4].Screen && !Frozen.Slot[5].Roll);
    M.ClearLegendary();
    M.OT=true;
    M.Time=0;
    TestTrue(TEXT("Live OT"),FTrioCues::Layout(M,F).Highlight(5));
    M.Paused=true;
    TestEqual(TEXT("Pause or early exit"),FTrioCues::Layout(M,F).Target,INDEX_NONE);
    M.Paused=false;
    M.Phase=EPlay::Final;
    const auto Horn=FTrioCues::Layout(M,F);
    TestTrue(TEXT("Horn retains identities but clears play prompts"),Horn.Target==INDEX_NONE &&
        Horn.Slot[3].Controlled && Horn.Slot[5].CardLabel==TEXT("NAD\u00C8GE") && Horn.Slot[0].Mark==INDEX_NONE);
    M.Start(0,119);
    M.Data[0].DisplayName=TEXT("Mina");
    const auto Reset=FTrioCues::Layout(M,F);
    TestTrue(TEXT("Layout follows active roster after resize"),Reset.Slot[0].CardLabel==TEXT("MINA") &&
        Reset.Slot[5].CardLabel.IsEmpty() && !Reset.Slot[5].Controlled);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioCoopPreviewTest,"T3.HUD.Trio.CoopPreview",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioCoopPreviewTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Live=3;
    for (double Yaw:{-90.,-180.})
    {
        FCameraBasis Camera;
        Camera.Yaw=Yaw;
        FCourtSeats Seats(M.TeamSize);
        // Opposite stick intents on the same team. Only the carrier can preview.
        if (!TestTrue(TEXT("Keyboard and pad on away"),Seats.Decode(TEXT("000102")))) return false;
        Seats.Devices[0].Connected=Seats.Devices[1].Connected=true;
        Seats.Devices[0].Input.Move={-1,0};
        Seats.Devices[1].Input.Move={1,0};
        M.Gain(5);
        M.A[5].P={};
        M.A[3].P=Camera.World({-3,0});
        M.A[4].P=Camera.World({3,0});
        FTrioCues::FFrame F;
        auto Sample=[&] {
            Seats.Route(M,1.f/60,Camera);
            F.Intent=M.Script[M.Owner];
            for (int I:M.Players()) F.Controlled[I]=Seats.Driver(I)>=0;
            return FTrioCues::Layout(M,F);
        };
        const auto Preview=Sample();
        TestTrue(TEXT("Slot five selects the CPU outlet"),Preview.Highlight(4) && !Preview.Committed &&
            Preview.Slot[3].Controlled && Preview.Slot[5].Controlled && !Preview.Slot[4].Controlled);
        Seats.Devices[1].Input.Pass=true;
        const auto Press=Sample();
        TestEqual(TEXT("U2 release agrees with HUD preview"),M.Script[5].PassTarget,Preview.Target);
        TestEqual(TEXT("Button edge retains preview"),Press.Target,Preview.Target);
        M.Gain(4);
        TestEqual(TEXT("CPU catch cannot borrow a teammate's stick"),Sample().Target,INDEX_NONE);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioSummaryTest,"T3.HUD.Trio.Summary",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioSummaryTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(0,119,nullptr,180,false,FString(),3);
    M.Data[5].DisplayName=TEXT("Nad\u00E8ge");
    using FLine=FMatch::FBoxLine;
    FLine Lines[FMatch::MaxPlayers]={{2},{3},{2},{0},{3},{6,2,1,17,4}};
    M.Score[0]=7;
    M.Score[1]=9;
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    for (int Height:{720,1080})
    {
        const double S=Height/1080.;
        const FBox2D Body(V2(96,110)*S,V2(1824,974)*S);
        TArray<FBox2D> Faces;
        TArray<FBox2D> Captions;
        TArray<FString> Text;
        auto Panel=[&](float X,float Y,float W,float H,FLinearColor)
        {
            TestTrue(TEXT("Clear brand and footer"),Body.IsInside(FBox2D(V2(X,Y)*S,V2(X+W,Y+H)*S)));
        };
        auto Label=[&](FString Value,float X,float Y,float Size,FLinearColor,bool Shadow)
        {
            // Measure the runtime font used by Results.cpp, including the shadow.
            auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8.f,Size*float(S)*.56f));
            Font.FontObject=GEngine->GetLargeFont();
            const V2 Half=V2(Measure->Measure(Value,Font))*.5;
            const V2 Center=V2(X,Y)*S;
            const FBox2D Area(Center-Half,Center+Half+(Shadow ? V2(2,3)*S : V2::ZeroVector));
            TestTrue(TEXT("Unclipped text: ")+Value,Body.IsInside(Area));
            for (const auto& Other:Captions) TestFalse(TEXT("Clear caption: ")+Value,Area.Intersect(Other));
            for (const auto& Face:Faces) TestFalse(TEXT("Clear portrait: ")+Value,Area.Intersect(Face));
            Captions.Add(Area);
            Text.Add(Value);
        };
        auto Banner=[&](float X,float Y,float W,float H,FLinearColor C,FLinearColor){ Panel(X,Y,W,H,C); };
        auto Portrait=[&](int I,V2 P,float Size,FLinearColor)
        {
            TestEqual(TEXT("Every active slot once, in order"),I,Faces.Num());
            const FBox2D Area(P*S,(P+V2(Size,Size))*S);
            TestTrue(TEXT("Unclipped portrait"),Body.IsInside(Area));
            for (const auto& Other:Faces) TestFalse(TEXT("No overlap"),Other.Intersect(Area));
            for (const auto& Other:Captions) TestFalse(TEXT("Portrait clears text"),Other.Intersect(Area));
            Faces.Add(Area);
        };
        const FTrioCues::FPaint Paint{Panel,Label,Banner,Portrait,{},{},{},{},{},{}};
        M.Phase=EPlay::Carry;
        TestEqual(TEXT("No premature results on exit"),FTrioCues::Summarize(M,Lines).Rows,0);
        M.Phase=EPlay::Final;
        M.OT=true;
        const auto Result=FTrioCues::Summarize(M,Lines);
        FTrioCues::DrawSummary(M,Result,Paint);
        TestTrue(TEXT("Four stat columns without Ultimate labels or values"),
            Text.Contains(TEXT("PTS")) && Text.Contains(TEXT("DUNKS")) &&
            !Text.Contains(TEXT("ULT")) && !Text.Contains(TEXT("17")));
        TestTrue(TEXT("Six lines reconcile with both official totals"),
            Text.Contains(TEXT("BLOCKS")) && Text.Contains(TEXT("STEALS")) && Text.Contains(TEXT("4")) &&
            Result.Rows==6 && Faces.Num()==6 && Result.Reconciled && Result.Total[0]==7 && Result.Total[1]==9);
        TestTrue(TEXT("Winning third player and overtime"),Result.MVP==5 && Result.Winner==1 &&
            Text.Contains(TEXT("AWAY WINS")) && Text.Contains(TEXT("NAD\u00C8GE")) &&
            Text.Contains(TEXT("6")) && Text.ContainsByPredicate([](const FString& T){return T.Contains(TEXT("OVERTIME"));}));
        Faces.Reset();
        Captions.Reset();
        Text.Reset();
        M.Score[0]=9;
        const auto Tie=FTrioCues::Summarize(M,Lines);
        FTrioCues::DrawSummary(M,Tie,Paint);
        TestTrue(TEXT("Expose ledger mismatch and never invent winner"),!Tie.Reconciled && Tie.MVP==INDEX_NONE &&
            Text.Contains(TEXT("TIE")) && !Text.Contains(TEXT("MVP")));
        M.Score[0]=7;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSummaryResizeTest,"T3.HUD.SummaryResize",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSummaryResizeTest::RunTest(const FString&)
{
    FMatch M;
    M.TeamSize=3;
    M.Phase=EPlay::Final;
    M.Score[1]=2;
    M.BoxScore[2].Points=2;
    M.BoxScore[5].Points=6;
    M.TeamSize=2;
    const auto Resized=FTrioCues::Summarize(M,M.BoxScore);
    TestTrue(TEXT("Summary excludes inactive slots after resize"),Resized.Rows==M.PlayerCount() &&
        Resized.Winner==1 && Resized.MVP==2 && Resized.Total[1]==2 && Resized.Lines[5].Points==0);
    return true;
}
#endif

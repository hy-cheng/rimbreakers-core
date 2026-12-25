#include "Match.h"
#include "ShotOpenness.h"
#include "CourtAudio.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
namespace RoundTwoTests
{
#define ROUND_TEST(N)                                                                                        \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRound##N, "T3.RoundTwo." #N,                                           \
                                     EAutomationTestFlags::EditorContext |                                   \
                                         EAutomationTestFlags::EngineFilter)                                 \
    bool FRound##N::RunTest(const FString &Parameters)

namespace
{
constexpr float Frame = 1.f / 60;
const FName OffensiveLineup[] = {"val_kovacs", "camille_laurent", "dani_reyes", "ji_yeon_park"};
const FName Def[] = {"amara_okafor", "mina_takahashi", "soraia_vance", "freya_lindqvist"};
FMatch Court(int O = 0, int D = 0)
{
    FMatch M;
    FName Names[] = {OffensiveLineup[O], Def[(D + 1) % 4], OffensiveLineup[(O + 1) % 4], Def[D]};
    M.Start(-1, 119, Names);
    M.Gain(0);
    M.Live = 1;
    double R[] = {6, 7, 10, 3.1};
    auto &A = M.A;
    A[0].P = M.Rim(0) - V2(R[O], 0);

    A[0].Face = V2(1, 0);
    A[1].P = V2(1, 5);
    A[2].P = A[0].P + V2(0, 1.5);
    V2 Zone[] = {M.Rim(0) - V2(3, 0), A[0].P + V2(2.5, 0), (A[0].P + M.Rim(0)) * .5 + V2(0, 1.5),
                 A[0].P + V2(4, 0)};
    A[3].P = Zone[D];
    A[3].Face = (A[0].P - A[3].P).GetSafeNormal();
    A[3].Plant = .25f;
    for (auto &P : A)
        P.Meter = 100;
    M.Ball = A[0].P;
    return M;
}
} // namespace
ROUND_TEST(JumpShotMarkers)
{
    auto M=Court();
    auto& P=M.A[0];
    TestEqual(TEXT("30 frames from press"),M.ShotTarget(0),1.f);
    using EBand=FShotGrade::EBand;
    auto Band=[&](float Hold){return M.Grade(0,P.P,EFinish::Jumper,Hold,0,false,false).Band;};
    TestTrue(TEXT("Early edge"),Band(.849f)==EBand::Early && Band(.85f)==EBand::Good);
    // Green half from the rating table (BASKETBALL_FIRST.md "Shot meter windows").
    const float Green=ShotOpenness::Windows(M,0,ShotOpenness::Assumed(M,0,P.P,false)).GreenS;
    TestTrue(TEXT("Perfect edges"),Band(1-Green-.001f)==EBand::Good && Band(1-Green+.001f)==EBand::Perfect &&
        Band(1+Green-.001f)==EBand::Perfect && Band(1+Green+.001f)==EBand::Good);
    TestTrue(TEXT("Late edge"),Band(1.15f)==EBand::Good && Band(1.151f)==EBand::Late);
    TestTrue(TEXT("Pump and automatic release"),FMath::IsNearlyEqual(M.T.ReadTime,.15f) &&
        FMath::IsNearlyEqual(M.ShotLimit(0),1.4f));
    FCommands Up;
    Up.Release=true;
    for (float Age : {.149f,.15f,.59f,.60f,1.40f})
    {
        auto Trial=M;
        Trial.A[0].Hold=Age-Frame;
        Trial.HandleShot(0,Age<1.4f ? Up : FCommands{},Frame);
        if (Age<.15f)
            TestTrue(TEXT("Fake retains recovery"),Trial.Message=="PUMP FAKE" && Trial.A[0].Lock>0);
        else
            TestTrue(TEXT("Minimum and auto-release launch"),Trial.Phase==EPlay::Shot &&
                Trial.Message==(Age<1.f ? TEXT("EARLY") : TEXT("LATE")));
    }
    P.ReadTimer=1;
    TestTrue(TEXT("Left Margin"),FMath::IsNearlyEqual(M.ShotTarget(0),.81f) && FMath::IsNearlyEqual(M.ShotLimit(0),1.21f) &&
        Band(.75f)==EBand::Perfect && Band(.87f)==EBand::Perfect && Band(.871f)==EBand::Good);
    P.ReadTimer=0;
    P.Hold=M.ShotTarget(0);
    P.ForwardRig=true;
    auto& Q=M.A[2];
    Q.P=P.P+V2(1.,0); Q.Face={-1,0};
    TestFalse(TEXT("Grounded closeout falls short"),M.ShotContested(0,P.P,true));
    Q.Air=M.T.Jump*.5f;
    TestTrue(TEXT("Airborne closeout reaches"),M.ShotContested(0,P.P,true));
    TestTrue(TEXT("Root at apex"),FMath::IsNearlyEqual(M.Height(0),1.28f,.001f));
    M.Shoot();
    TestTrue(TEXT("Forward release height"),FMath::IsNearlyEqual(float(M.Z),3.42994f,.001f));
    const FVector Ball(M.Ball,M.Z);
    Q.P=M.Ball-Q.Face*M.T.HandOffset;
    float Gap;
    M.HandGap(2,Q,Ball,Ball,false,Gap);
    TestTrue(TEXT("Block segment uses elevated release"),FMath::IsNearlyEqual(Gap,FMath::Abs(float(M.Z)-M.T.Hand-M.AirHeight(Q)),.001f));
    return true;
}
ROUND_TEST(LeftMarginRelease)
{
    auto Check = [this](float Hold, const TCHAR* Expected, bool Planted=false, float WindowDelta=0.f, bool Read=true)
    {
        auto M = Court(1);
        auto& P = M.A[0];
        P.ReadTimer = Read ? 1.f : 0.f;
        P.Hold = Hold;
        P.Planted = Planted;
        M.T.Window += WindowDelta;
        const auto Grade = M.Grade(0,P.P,EFinish::Jumper,P.Hold,0,false,false);
        M.Shoot();
        TestEqual(TEXT("Feedback survives read consumption"),M.Message,FString(Expected));
        TestEqual(TEXT("Perfect award matches feedback"),M.Perfect,M.Message==TEXT("PERFECT"));
        TestEqual(TEXT("Make chance uses forecast band"),M.ChancePct,Grade.Pct);
        TestEqual(TEXT("Read consumed"),P.ReadTimer,0.f);
    };
    Check(.63f,TEXT("EARLY"));
    Check(.70f,TEXT("GOOD"));
    Check(.81f,TEXT("PERFECT"));
    Check(.92f,TEXT("GOOD"));
    Check(1.f,TEXT("LATE"));
    Check(1.f,TEXT("PERFECT"),false,0.f,false);
    // Green edges come from the rating table; Set Square's plant widens them x1.4.
    for (bool Planted : {false, true})
    {
        auto M = Court(1);
        M.A[0].ReadTimer = 1.f;
        M.A[0].Planted = Planted;
        const float Green = ShotOpenness::Windows(M,0,ShotOpenness::Assumed(M,0,M.A[0].P,false)).GreenS;
        const float Target = M.ShotTarget(0);
        Check(Target+Green-.002f,TEXT("PERFECT"),Planted);
        Check(Target+Green+.002f,TEXT("GOOD"),Planted);
    }
    return true;
}
ROUND_TEST(PerfectReleaseCue)
{
    FCourtMix Mix;
    const FName Ching("UI_PerfectRelease");
    for (float Hold : {.61f,.70f,.81f,.92f,1.f})
    {
        auto M=Court(1);
        M.Selected=0;
        M.A[0].ReadTimer=1;
        M.A[0].Hold=Hold;
        M.Shoot();
        TestEqual(TEXT("Only the Second Sight green window rings"),Mix.GreenCue(M,M.Owner),
                  Hold==.81f ? Ching : NAME_None);
    }
    auto M=Court();
    M.A[0].Hold=M.T.Perfect;
    M.Shoot();
    M.Made=false;
    TestTrue(TEXT("CPU green stays silent"),Mix.GreenCue(M,M.Owner).IsNone());
    M.Selected=M.Owner;
    TestEqual(TEXT("Selected human"),Mix.GreenCue(M,M.Owner),Ching);
    M.LocalTeams=true;
    M.Cpu[M.Owner]=true;
    TestTrue(TEXT("Local CPU"),Mix.GreenCue(M,M.Owner).IsNone());
    M.Cpu[M.Owner]=false;
    TestEqual(TEXT("Local human"),Mix.GreenCue(M,M.Owner),Ching);
    // A previous perfect must never leak into another action.
    M.Ultimate=true;
    TestTrue(TEXT("Ultimate"),Mix.GreenCue(M,M.Owner).IsNone());
    M.Ultimate=false;
    M.Scoop=true;
    TestEqual(TEXT("Green layup rings on its final grade"),Mix.GreenCue(M,M.Owner),Ching);
    M.Perfect=false;
    TestTrue(TEXT("Untimed or off-window layup stays silent"),Mix.GreenCue(M,M.Owner).IsNone());
    M.Perfect=true;
    M.Scoop=false;
    int Calls=0;
    const auto Binding=ShotOpenness::OnGreen.AddLambda([&](const FMatch& Game,int)
    {
        if (&Game==&M) ++Calls;
    });
    M.Gain(0);
    M.PumpFake(0,false);
    ShotOpenness::OnGreen.Remove(Binding);
    TestEqual(TEXT("No green event for a fake"),Calls,0);
    return true;
}
ROUND_TEST(Reload)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *(FPaths::ProjectDir() / TEXT("../design/ABILITIES_V2.json"))))
        return false;
    auto *R = NewObject<UDataTable>();
    R->RowStruct = FAthleteRow::StaticStruct();
    R->bIgnoreMissingFields=true;
    if (R->CreateTableFromJSONString(Json).Num() || R->GetRowMap().Num() != 17)
        return false;
    for (int I = 0; I < 4; I++)
    {
        auto M = Court(I, I);
        for (int J : M.Players())
        {
            const auto& D=M.Data[J];
            auto *Source = R->FindRow<FAthleteRow>(D.Id, TEXT("Compare"));
            if (!Source || !FAthleteRow::StaticStruct()->CompareScriptStruct(Source, &D, 0))
                return false;
        }
    }
    return true;
}
ROUND_TEST(PaintCatch)
{
    auto M=Court();
    M.A[0].Committed=true;
    M.A[0].Finish=EFinish::Jumper;
    M.A[0].P=M.Rim(0)-V2(7,0);
    TestFalse(TEXT("No Fly Zone cannot catch an open three"),M.CanUltimate(3,{}));
    M.A[0].P=M.Rim(0)-V2(3.49,0);
    TestTrue(TEXT("Paint jumper in reach"),M.CanUltimate(3,{}));
    M.Phase=EPlay::Shot;
    M.Duration=1;
    M.Elapsed=.1f;
    M.Origin=M.Rim(0)-V2(7,0);
    M.Points=M.Value(7,false);
    M.Made=true;
    TestEqual(TEXT("Seven metres is a three"),M.Points,int(M.T.Outside));
    TestFalse(TEXT("Use release spot even if shooter moves inside"),M.Commit(3,{}));
    TestTrue(TEXT("Three continues without spending Amara's meter"),
        M.Phase==EPlay::Shot && M.Made && M.Owner==0 && M.A[3].Meter==100);
    auto Outside=M;
    Outside.Scoop=true;
    TestFalse(TEXT("A layup flag cannot bypass the release radius"),Outside.CanUltimate(3,{}));
    M.Travel(M.Duration);
    TestEqual(TEXT("The open three scores"),M.Score[0],int(M.T.Outside));

    auto Lay=Court();
    Lay.Phase=EPlay::Shot;
    Lay.Scoop=Lay.Made=true;
    Lay.Duration=Lay.T.LayFlight;
    Lay.Elapsed=.1f;
    Lay.Origin=Lay.Rim(0)-V2(1.5,0);
    Lay.A[0].P=Lay.Rim(0)-V2(4,0);
    Lay.Points=Lay.T.Inside;
    TestTrue(TEXT("No Fly Zone stops the paint layup"),Lay.Commit(3,{}));
    TestTrue(TEXT("No Fly Zone waits for palm contact"),Lay.PendingBlock.Counter && Lay.Phase==EPlay::Shot && Lay.Owner==0);
    for (int FrameIndex=0;FrameIndex<20 && Lay.PendingBlock.Counter;++FrameIndex)
    {
        Lay.Act(3,{},1.f/60);
        Lay.Travel(1.f/60);
    }
    TestTrue(TEXT("Amara secures possession without conceding points"),
        Lay.Owner==3 && Lay.Phase==EPlay::Carry && Lay.Score[0]==0 && Lay.A[3].Meter<100);
    return true;
}
ROUND_TEST(Priority)
{
    for (int O = 0; O < 4; O++)
        for (int D = 0; D < 4; D++)
        {
            auto M = Court(O, D);
            if(O==0) M.A[0].P.X-=.5;
            if(O==2) { M.A[0].P=M.Rim(0)-V2(4,0); M.A[2].P=M.A[0].P+V2(0,2); }
            if(D==1) { M.A[3].P=M.A[0].P+V2(2,0); M.A[3].Face=V2(-1,0); }
            if(D==3) {M.A[3].P=M.Rim(0)-V2(1,0); M.A[3].Face=(M.A[0].P-M.A[3].P).GetSafeNormal();}
            V2 Forward(1, 0);
            M.A[0].Meter = 99;
            TestFalse(TEXT("99"), M.Commit(0, Forward));
            M.A[0].Meter = 100;
            TestTrue(TEXT("Legal commitment"), M.Commit(0, Forward));
            if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
            M.Travel(.5f);
            auto Late = M, Far = M;
            bool Universal=(D==0 && O!=1) || D==1 || (D==3 && O>=2);
            TestEqual(TEXT("Allowed counter"), M.Commit(3, {}),Universal);
            TestTrue(TEXT("One transfer"),
                     Universal ? M.Owner==3 && M.A[0].Meter==M.T.Shared && M.A[3].Meter==M.T.StopAward+M.T.Shared && !M.Score[0] : M.Phase==EPlay::Tell && M.A[3].Meter==100);
            Far.A[3].P = V2(-9, 5);
            TestFalse(TEXT("Outside"), Far.Commit(3, {}));
            Late.Travel(.26f);
            TestFalse(TEXT("Released"), Late.Commit(3, {}));
            Late.Travel(Late.Duration);
            TestTrue(TEXT("Certain points"), Late.Score[0] == Late.Data[0].UltimatePoints &&
                                                 Late.A[3].Meter == 105 && Late.A[0].Meter == Late.T.MakeAward+Late.T.Shared);
            for (auto Phase : {EPlay::Shot, EPlay::Dunk})
            {
                auto B = Court(O, D);
                B.Phase = Phase;
                B.Origin = B.A[0].P;
                B.Duration = .9f;
                B.Elapsed = .2f;
                if (Phase == EPlay::Shot)
                {
                    auto Falling = B;
                    Falling.Elapsed = .8f;
                    TestFalse(TEXT("Descending"), Falling.Commit(3, {}));
                }
                TestEqual(TEXT("Ordinary stop"), B.Commit(3, {}),(D==0 && (Phase==EPlay::Dunk || O==3 || O==0)) || D==1 || D==3);
            }
        }
    for (float Time : {.7f, .8f})
    {
        auto M = Court();
        // Isolate the release/horn boundary from the new tell counter.
        M.A[2].P = M.A[3].P = V2(-8, 4);
        M.A[0].P.X-=1;
        M.Time = Time;
        M.Score[1] = 1;
        M.Commit(0, V2(1, 0));
        for (auto &P : M.A)
            P.Meter = 0;
        for (int I = 0; I < 190; I++)
            M.Step(Frame, {});
        TestEqual(TEXT("Committed Val dunk survives either side of tell end"), M.Score[0], 2);
    }
    return true;
}
ROUND_TEST(Zones)
{
    auto M = Court();
    M.A[0].P.X-=1;
    TestTrue(TEXT("Relay from either stance"), M.Commit(0, V2(-1, 0)));
    M = Court(1);
    M.A[0].Caught = .7f;
    TestTrue(TEXT("Corner"), M.CanUltimate(0, {}));
    M.A[0].Caught = M.Data[0].UltimateCatchS + .01f;
    TestFalse(TEXT("Late"), M.CanUltimate(0, {}));
    M.A[0].Caught = 0;
    for (double R : {6., 8.01})
    {
        M.A[0].P = M.Rim(0) - V2(R, 0);
        TestTrue(TEXT("Orbital catch anywhere"), M.CanUltimate(0, {}));
    }
    M = Court(2);
    M.A[0].P = M.Rim(0) - V2(7.99, 0);
    TestFalse(TEXT("Double Take outside shooting range"), M.CanUltimate(0, {}));
    M = Court(3);
    M.A[2].P.Y = M.Data[0].UltimateRangeM + .01;
    M.A[3].P = M.Rim(0);
    TestFalse(TEXT("No rival"), M.CanUltimate(0, {}));
    for (int D = 0; D < 4; D++)
    {
        M = Court(0, D);
        M.A[0].P.X-=.5;
        M.Commit(0, V2(1, 0));
        if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
        auto &Q = M.A[3];
        if (!D)
            Q.P = M.Rim(0) - V2(M.Data[3].UltimateRadiusM + .01,0);
        if (D == 1)
            Q.Face *= -1;
        if (D == 2)
        {
            Q.P.Y += .01;
            TestFalse(TEXT("Offset"), M.CanUltimate(3, {}));
            Q.P = M.Origin + (M.Goal - M.Origin) * .19;
            TestFalse(TEXT("Projection"), M.CanUltimate(3, {}));
            M.Origin = M.Goal;
        }
        if (D == 3)
            Q.Face *= -1;
        TestFalse(TEXT("Defensive gate"), M.Commit(3, {}));
    }
    return true;
}
ROUND_TEST(Contacts)
{
    for (int Hz : {30, 60, 120})
        for (float Plant : {.24f, .25f})
            for (double Speed : {1.9, 6.})
            {
                auto M = Court();
                auto &P = M.A[0];
                auto &Q = M.A[3];
                M.Data[0].Power=M.Data[3].Power=70;
                Q.Plant = Plant;
                Q.P = P.P + V2(.81, 0);
                M.Sweep(0, V2(Speed / Hz, 0), 1.f / Hz);
                TestTrue(TEXT("Equal power stays upright and keeps possession"), !Q.Stun && Q.Bowl.Resolved &&
                         !P.Stun && !P.Lock && M.Owner==0 && V2::Distance(P.P,Q.P)>=M.T.Gap-.001);
                const auto Attempts=Q.Bowl.Drives;
                M.Sweep(0, V2(.4, 0), .05f);
                TestTrue(TEXT("No reroll on sustained pressure"),Q.Bowl.Drives==Attempts && !Q.Stun && !P.Stun);
            }
    return true;
}
ROUND_TEST(Exposure)
{
    for (float Window : {0.f, .30f, .4f})
        for (float Press : {.1f, .2f, .3f})
            for (int Case = 0; Case < 5; Case++)
            {
                auto M = Court();
                auto &Q = M.A[3];
                auto &P = M.A[0];
                Q.P = P.P + V2(Case == 1 ? 1.31 : 1, 0);
                if (Case == 2)
                    Q.Face *= -1;
                if (Case == 3)
                    P.Shield = .55f;
                FCommands C;
                C.Reach = true;
                M.Act(3, C, Frame);
                if (Case == 4)
                    M.Phase = EPlay::Pass;
                for (int J = 1; J <= 8; J++)
                {
                    P.Exposed = FMath::Max(0.f, Window - Press - J * Frame);
                    M.Act(3, C, Frame);
                }
                bool Win = !Case && Press + .12f < Window;
                TestTrue(TEXT("Timed sample"), Win ? M.Owner == 3 : Q.Lock == .9f);
            }
    auto M = Court();
    M.Human = 1;
    M.Selected = 3;
    M.A[3].P = M.A[0].P + V2(1, 0);
    M.A[0].Lock = 6;
    M.A[2].Lock = 6;
    int Starts = 0;
    for (int J = 0; J < 300; J++)
    {
        FCommands C;
        C.Reach = J % 6 == 0;
        bool Free = M.A[3].Free();
        M.Step(Frame, C);
        Starts += Free && M.A[3].Reach > 0;
    }
    return M.Owner == 0 && Starts > 0 && Starts <= 5;
}
ROUND_TEST(Ledger)
{
    auto M = Court();
    for (auto &P : M.A)
        P.Meter = 0;
    M.Passer = 1;
    M.A[0].Hold = M.T.Perfect;
    M.Shoot();
    M.Basket();
    TestTrue(TEXT("Perfect assist"), M.A[0].Meter == 27 && M.A[1].Meter == 17 && M.A[2].Meter == 5);
    for (int Mode = 0; Mode < 3; Mode++)
    {
        M = Court();
        M.A[3].Meter = 0;
        if (!Mode)
        {
            M.Award(3, M.Stop, M.T.StopAward);
            M.Award(3, M.Stop, M.T.StopAward);
            M.Phase = EPlay::Loose;
            M.RimHit = true;
        }
        else if (Mode == 1)
        {
            M.Award(3, M.ForcedStumble, M.T.ChargeAward);
            M.Award(3, M.Stop, M.T.StopAward);
        }
        else
            M.Award(3, M.Stop, M.T.StopAward);
        M.Gain(3);
        TestEqual(TEXT("Outgoing categories"), M.A[3].Meter, !Mode ? 35 : Mode == 1 ? 31 : 23);
    }
    M.A[0].Meter = 99;
    M.Gain(0);
    TestEqual(TEXT("Overflow"), M.A[0].Meter, 104);
    M.Horn();
    TestEqual(TEXT("Overtime"), M.A[0].Meter, 104);
    M.Start(0, 1);
    return !M.A[0].Meter;
}
ROUND_TEST(Skills)
{
    FCommands C;
    C.Move = V2(1, 0);
    C.Special = true;
    auto M = Court();
    auto &A = M.A;
    A[0].Fuel = 29;
    M.Act(0, C, Frame);
    TestEqual(TEXT("Free rejection"), A[0].Used, -1);
    A[0].Fuel = 100;
    M.Paused = true;
    M.Act(0, C, Frame);
    M.Paused = false;
    M.Live = 0;
    M.Act(0, C, Frame);
    TestTrue(TEXT("Gate"), !M.Pop && A[0].Fuel == 100);
    M.Live = 1;
    M.Act(0, C, Frame);
    int Id = M.Id;
    M.Gain(1);
    M.Gain(0);
    M.Restart(0, true);
    M.Gain(0);
    M.RimHit = true;
    M.Gain(0);
    M.Live += 11;
    TestTrue(TEXT("Retention"), M.Id == Id && !M.Ready(0) && M.Clock == 8 && A[0].Fuel == 70);
    M.Gain(2);
    TestTrue(TEXT("Refresh"), M.Id == Id + 1 && M.Ready(0));
    M = Court(1);
    A[0].Caught = .6f;
    M.Act(0, C, Frame);
    for (int I = 0; I < 13; I++)
        M.Act(0, {}, Frame);
    TestTrue(TEXT("Left"), A[0].ReadTimer > 0 && FMath::IsNearlyEqual(A[0].P.Y, -.5657, .001));
    M = Court(2);
    A[0].P.X += 1;
    A[0].Hot = true;
    M.Data[0].Range = 90;
    M.Act(0, C, Frame);
    M.Shoot();
    TestTrue(TEXT("Comet and Rail"), M.DeepPenalty == 12 && M.ShotRating == 115 && A[0].Fuel == 100);
    M = Court(3);
    C.Move = V2(0, -1);
    auto& Mark=A[A[0].Mark];
    Mark.P=A[0].P+V2(1,0);
    Mark.Face=V2(-1,0);
    M.Act(0, C, Frame);
    TestTrue(TEXT("Feint starts against the assigned mark"), A[0].Cross && A[0].Victim==A[0].Mark);
    for (int I = 0; I < 27; I++)
        M.Act(0, {}, Frame);
    TestTrue(TEXT("Stationary feint"), !A[0].Cross && A[0].P.Y==0);
    M = Court(0, 2);
    M.Phase = EPlay::Pass;
    M.Act(3, C, Frame);
    for (int I = 0; I < 16; I++)
        M.Act(3, {}, Frame);
    TestTrue(TEXT("Missed cut"), A[3].Lock == .4f);
    M = Court(0, 3);
    M.Phase = EPlay::Shot;
    A[3].P = M.Rim(0);
    A[0].P = A[3].P + V2(1, 0);
    M.Act(3, C, Frame);
    TestTrue(TEXT("Clear"),
             !A[3].Deck && M.Radius(3) == M.T.Rebound && A[0].P == A[3].P + V2(1, 0) && !A[0].Lock && !A[3].Lock);
    return true;
}
ROUND_TEST(Strategy)
{
    for (int Seed : {73, 119})
    {
        FMatch M;
        M.Start(-1, Seed);
        float Last[] = {-2, -2};
        for (int I = 0; I < 850; I++)
        {
            bool Busy[4];
            for (int J = 0; J < 4; J++)
                Busy[J] = M.A[J].Rush || M.A[J].Reach;
            M.Step(Frame, {});
            for (int J = 0; J < 4; J++)
                if (!Busy[J] && (M.A[J].Rush || M.A[J].Reach))
                {
                    TestTrue(TEXT("Team spacing"), M.Live - Last[J / 2] >= 1.999f);
                    Last[J / 2] = M.Live;
                    if (M.A[J].Reach)
                    {
                        // Check the projected hand at poke contact. Crossovers have
                        // authored windows even when the catch timer is zero.
                        const auto& Read = M.Plans[J];
                        const int H = Read.Owner;
                        if (!TestTrue(TEXT("Opponent read"), H == (J ^ 2) || H == (J ^ 3)))
                            continue;
                        auto View = MakeUnique<FMatch>(M);
                        View->Owner = H;
                        View->Phase = Read.Phase;
                        View->A[H] = Read.Seen[H ^ J ^ 2];
                        TestTrue(FString::Printf(TEXT("Visible seed=%d frame=%d guard=%d"), Seed, I, J),
                                 View->Window(H, M.T.Poke));
                    }
                }
        }
    }
    auto M = Court();
    M.A[0].P = M.Rim(0) - V2(5, 0);
    M.A[3].P = M.A[0].P + V2(1, 0);
    M.A[0].Meter=0;
    M.Bot(1, Frame);
    TestTrue(TEXT("Help cut"), M.A[1].Cut > 0);
    M.A[0].Meter=100; M.A[0].P.X-=2;
    M.Commit(0, V2(1, 0));
    M.A[3].P = M.Rim(0);
    M.Attempt = .45f;
    return M.Bot(3, Frame).Ultimate;
}
ROUND_TEST(GatesAndIds)
{
    FCommands Both;
    Both.Special = Both.Ultimate = true;
    Both.Move = V2(1, 0);
    auto M = Court();
    M.Human = M.Selected = 0;
    M.Restart(0);
    int Id = M.Id;
    for (int F = 0; F < 60; ++F)
        M.Step(Frame, Both);
    TestTrue(TEXT("Inbound consumes edges"), M.Id == Id && !M.Pop && M.A[0].Meter == 100 && M.Ready(0));
    M.A[0].P = M.Rim(0) - V2(7, 0);
    M.Paused = true;
    M.Step(Frame, Both);
    M.Paused = false;
    M.Step(Frame, {});
    TestTrue(TEXT("No queued attempt"), M.Phase == EPlay::Carry && M.A[0].Meter == 100 && M.Ready(0));
    M.Step(Frame, Both);
    TestTrue(TEXT("Ultimate wins simultaneous input"), M.Phase == EPlay::Tell && !M.A[0].Meter && M.Ready(0));
    if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
    M.A[3].P = M.A[0].P + V2(1, 0);
    M.A[3].Face = V2(-1, 0);
    M.Elapsed = .4f;
    M.A[3].Victim = 0;
    M.Steal(3);
    TestTrue(TEXT("Tell poke without refund"),
             M.Owner == 3 && M.A[0].Meter == M.T.Shared && M.Phase == EPlay::Carry);
    for (int Mode = 0; Mode < 5; ++Mode)
    {
        M = Court();
        for (auto &P : M.A)
            P.Used = M.Id;
        Id = M.Id;
        switch (Mode)
        {
        case 0:
            M.Gain(3);
            break;
        case 1:
            M.Phase = EPlay::Loose;
            M.RimHit = true;
            M.Gain(3);
            break;
        case 2:
            M.Clock = Frame / 2;
            M.Step(Frame, {});
            break;
        case 3:
            M.Points = 2;
            M.Basket();
            break;
        case 4:
            M.Horn();
            break;
        }
        if (M.Phase == EPlay::Inbound)
            M.Travel(M.Duration);
        TestEqual(TEXT("One ID including catch"), M.Id, Id + 1);
        for (int I = 0; I < 4; ++I)
            TestTrue(TEXT("Four refresh"), M.Ready(I));
    }
    return true;
}
ROUND_TEST(LaunchLimits)
{
    auto M = Court();
    auto &P = M.A[0];
    FCommands C;
    C.Move = V2(1, 0);
    C.Turbo = true;
    P.P = M.Rim(0) - V2(M.T.DunkRadius+.01, 0);
    TestEqual(TEXT("Distance cue"), M.DunkCue(0, C), FString::Printf(TEXT("%.2f M"), M.T.DunkRadius+.01));
    P.P = M.Rim(0) - V2(M.T.DunkRadius, 0);
    P.Fuel = 19;
    TestEqual(TEXT("Cost cue"), M.DunkCue(0, C), FString("NEED 20"));
    P.Fuel = 20;
    C.Move *= -1;
    TestEqual(TEXT("Direction cue"), M.DunkCue(0, C), FString("DRIVE"));
    C.Move *= -1;
    P.Velocity=V2(M.T.DriveSpeed,0);
    TestEqual(TEXT("Launch cue"), M.DunkCue(0, C), FString("DUNK"));
    for (bool Sky : {false, true})
    {
        M = Court();
        // Isolate the launch gate from the planted body at the old 3 m mark.
        M.A[3].P=M.Rim(1);
        P.P = M.Rim(0) - V2(Sky ? 7.01 : M.T.DunkRadius+.01, 0);
        C.Special = Sky;
        C.Shoot = !Sky;
        M.Act(0, C, Frame);
        TestTrue(TEXT("Out of range"), M.Phase == EPlay::Carry && P.Fuel == 100 && M.Ready(0));
        P.Cancel();
        P.P = M.Rim(0) - V2(Sky ? 7 : M.T.DunkRadius, 0);
        P.Velocity=V2(M.T.DriveSpeed,0);
        M.Act(0, C, Frame);
        if (!Sky)
        {
            FCommands Up;
            Up.Release = true;
            M.Act(0, Up, .2f);
        }
        TestTrue(TEXT("Exact range"), M.Phase == EPlay::Dunk && P.Fuel == (Sky ? 70 : 80));
        const double Contact=M.DunkTrack() ? M.DunkTrack()->Contact : M.T.DunkTime;
        const int ScoreFrame=FMath::CeilToInt(Contact/Frame-.0001);
        for (int F = 1; F < ScoreFrame; ++F)
            M.Travel(Frame);
        TestTrue(TEXT("Pre-impact"), !M.Score[0] && M.Phase == EPlay::Dunk);
        M.Travel(Frame);
        TestEqual(TEXT("Score on rim contact"), M.Score[0], 2);
    }
    return true;
}
ROUND_TEST(DefensiveRecovery)
{
    auto M = Court();
    auto &Q = M.A[2];
    Q.P = M.A[0].P - V2(3, 0);
    Q.Face = V2(-1, 0);
    Q.Mark = 0;
    Q.Route = ERoute::Face;
    Q.Broken = true;
    Q.Lock = .35f;
    const V2 Start = Q.P;
    for (int Tick = 0; Tick < 25; ++Tick)
    {
        const V2 Previous = Q.P, Facing = Q.Face;
        M.Step(Frame, {});
        TestTrue(TEXT("Recovery stays within sprint speed"),
                 V2::Distance(Q.P, Previous) <= M.Speed(2,true) * Frame + .0001);
        TestTrue(TEXT("Recovery turns at the common turn rate"),
                 (Facing | Q.Face) >= FMath::Cos(FMath::DegreesToRadians(720 * Frame)) - .0001);
    }
    TestTrue(TEXT("Beaten defender stays behind"), Q.P.X < M.A[0].P.X && Q.P.X > Start.X);
    return true;
}

ROUND_TEST(RecoveryAndRail)
{
    auto M = Court(0, 1);
    auto &P = M.A[0];
    auto &Q = M.A[3];
    FCommands C;
    C.Special = true;
    M.Act(3, C, Frame);
    TestTrue(TEXT("Rush warns"), Q.Delay == .2f && Q.Fuel == 70);
    M.Phase = EPlay::Pass;
    for (int F = 0; F < 22; ++F)
        M.Act(3, {}, Frame);
    TestTrue(TEXT("Pass beats Rush"), Q.Whiff == .9f && Q.Retreat == 1.5f);
    C.Move = V2(1, 0);
    M.Act(3, C, Frame);
    TestTrue(TEXT("Whiff speed"),
             FMath::IsNearlyEqual(Q.Velocity.Size(), .35 * M.Speed(3), .001));
    M = Court();
    P.Hot = true;
    P.Chain = 3;
    C.Special = false;
    C.Turbo = true;
    for (int F = 0; F < 1500; ++F)
    {
        C.Move = V2(0, F % 2 ? 1 : -1);
        M.Act(0, C, Frame);
    }
    TestTrue(TEXT("Sustained sprint"), P.Hot && P.Fuel == 100);
    C.Move = V2(1, 0);
    C.Special = true;
    M.Act(0, C, Frame);
    TestTrue(TEXT("Hot Skywire"), M.Sky && !M.Ready(0) && P.Fuel == 100);
    M.Gain(0);
    TestFalse(TEXT("No second signature"), M.Signature(0, C, Frame));
    // Acceleration gives the alternating sprint a small residual displacement.
    // Check both sides of the radius explicitly, independently of that displacement.
    TestTrue(TEXT("Reversals stay local"), FMath::Abs(P.P.Y) < .5);
    P.P = M.Rim(0) - V2(M.Data[0].UltimateMaxM + .01, 0);
    TestFalse(TEXT("Rail cannot extend range"), M.CanUltimate(0, C.Move));
    P.P = M.Rim(0) - V2(M.Data[0].UltimateMaxM, 0);
    TestTrue(TEXT("Rail still pays meter"), M.Commit(0, C.Move) && !P.Meter);
    M.Score[0] = 2;
    M.Horn();
    TestTrue(TEXT("Final clears Rail"), !P.Hot && !P.Chain);
    return true;
}
#if WITH_EDITOR
ROUND_TEST(Counterplay)
{
    FCommands Use;
    Use.Special = true;
    Use.Move = V2(0, 1);
    for (int Kit = 0; Kit < 8; ++Kit)
    {
        auto M = Court(Kit % 4, Kit % 4);
        int I = Kit < 4 ? 0 : 3;
        switch (Kit)
        {
        case 0:
            Use.Move = V2(-1, 0);
            break;
        case 1:
            M.A[0].P = M.Rim(0) - V2(8.01,0);
            break;
        case 2:
            M.A[0].P = M.Rim(0) - V2(9.01, 0);
            break;
        case 3:
            Use.Move = V2(1, 0);
            break;
        case 4:
            M.A[3].P.X -= .01;
            break;
        case 5:
            M.A[3].Face *= -1;
            break;
        case 6:
            Use.Move = V2(0, -1);
            break; // No airborne pass
        case 7:
            M.Phase = EPlay::Loose;
            M.RimHit = false;
            break;
        }
        M.Act(I, Use, Frame);
        TestTrue(TEXT("Invalid kit preserves resources"), M.Ready(I) && M.A[I].Fuel == 100 && !M.Pop);
    }

    auto M = Court(0, 2);
    M.Phase = EPlay::Pass;
    M.A[0].P = M.Ball = V2(0, 0);
    M.A[1].P = V2(6, 0);
    M.A[2].P = V2(-5, -5);
    M.BeginPass(0, false);
    M.A[3].P = V2(2, 1.4);
    M.A[3].Face = V2(-1, -1).GetSafeNormal();
    M.Act(3, Use, Frame);
    for (int F = 0; F < 15 && M.Phase == EPlay::Pass; ++F)
    {
        M.A[3].Prev = M.A[3].P;
        M.Act(3, {}, Frame);
        M.Travel(Frame);
    }
    TestTrue(TEXT("Cut intercepts without recovery"), M.Owner == 3 && !M.A[3].Lock && !M.A[3].Slide);
    M = Court();
    M.A[3].P = M.Rim(0) - V2(3, 0);
    M.Act(3, Use, Frame);
    TestTrue(TEXT("Roofline starts at boundary"), M.A[3].Roof && M.A[3].Stride.IsNearlyZero());
    for (int F = 0; F < 40; ++F)
        M.Act(3, {}, Frame);
    TestTrue(TEXT("Roofline expires"), !M.A[3].Roof && M.A[3].Lock > 0);
    return true;
}

ROUND_TEST(ImpactAndRoutes)
{
    auto M = Court();
    M.Human = M.Selected = 0;
    for (auto &P : M.A)
        P.Meter = 0;
    M.Launch(0, true);
    M.Beat(0, false);
    for (int F = 0; F < 9; ++F)
        M.Step(Frame, {});
    TestTrue(TEXT("Nine slowed frames consume real clock"), FMath::IsNearlyEqual(M.Live, 1.15f, .0001f));
    TestTrue(TEXT("Flash and name persist"), M.Flash > .069f && M.Pop > .99f);
    M = Court();
    M.A[1].P = M.Rim(0) - V2(6, 0);
    M.A[0].Hold = M.T.Perfect;
    M.Shoot();
    auto Route = M.Bot(1, Frame);
    TestTrue(TEXT("Crash toward projected board"),
             (Route.Move | (M.ReboundSpot - M.A[1].P).GetSafeNormal()) > .99);
    // At release Val is still airborne. Re-evaluate the outlet once she lands
    // and can beat the retreating teammate to the board.
    M.Elapsed=M.A[0].Lock;
    M.A[0].PoseTime-=M.Elapsed;
    M.A[0].Lock=0;
    M.A[1].P = M.Rim(0) - V2(9, 3);
    Route = M.Bot(1, Frame);
    TestTrue(TEXT("Second player protects the outlet"), M.A[1].Route==ERoute::Outlet);
    M.A[0].P=M.Rim(0)-V2(14,0);
    Route = M.Bot(1, Frame);
    TestTrue(TEXT("Distant crash"), (Route.Move | (M.ReboundSpot - M.A[1].P).GetSafeNormal()) > .99);
    M = Court();
    M.A[3].P = M.A[0].P - V2(1, 0);
    M.Steal(3);
    M.A[3].Lock = M.A[3].Whiff = 0;
    M.A[3].Retreat = M.T.Retreat;
    Route = M.Bot(3, Frame);
    TestTrue(TEXT("Goal-side retreat"), Route.Move.X > .99 && !Route.Reach && !Route.Special);
    M.Human = 1;
    M.Selected = 2;
    M.A[3].P = M.Rim(0);
    M.A[0].Hold = M.Attempt = .5f;
    TestTrue(TEXT("Human teammate answers the shot with Auto"), M.Bot(3, Frame).Ultimate);
    return true;
}
#endif
} // namespace RoundTwoTests
#endif

#include "SetBook.h"
#include "TrioPlay.h"
#include "AIScreens.h"
#include "AIPower.h"
#include "LanternProof.h"
#include "CourtReport.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ShotOpenness.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"

namespace HoopsAI::Lab
{
using namespace Book;
static void Place(FMatch &M,int Index,int Defense,int Mirror)
{
    M.Gain(0);
    M.Live = 5;
    M.Clock = M.T.Possession;
    M.Transition = M.Takeaway = -100;
    M.Audit.Set.Forced = Index;
    auto &D = M.T.Defense;
    if (Defense == 1)
    {
        D.SwitchM *= .5f;
        D.HelpDepthM *= 2;
        D.ShooterGapM *= 1.3f;
    }
    if (Defense == 2)
    {
        D.SwitchM *= 1.6f;
        D.ShooterGapM *= .75f;
        D.LowGapM *= .8f;
    }
    const V2 Hoop = M.Rim(0);
    const V2 Spots[] = {V2(-8.5,0),V2(-5.6,4.75*Mirror),V2(-5.6,-4.75*Mirror)};
    for (int I : M.Players())
    {
        auto &P = M.A[I];
        P.Cancel();
        const V2 Spot = Hoop + Spots[I%3];
        P.Face = Unit(Hoop-Spot)*(I<3 ? 1. : -1.);
        P.P = P.Prev = M.Bound(Spot - P.Face*(I<3 ? 0. : D.ShooterGapM));
        P.Velocity = {};
        P.Mark = (I+3)%6;
    }
    M.Ball = M.A[0].P;
}

static void Stage(FMatch &M, int Seed, int Index, FName *Draft, int Defense, int Mirror, bool Manual)
{
    M.Start(Manual ? 0 : -1, Seed, Draft, 180, !Manual, FString(), 3);
    M.ConfigureQuickMatch();
    Place(M,Index,Defense,Mirror);
}

static bool Trial(const FString &Line, const FString &File)
{
    TArray<FString> F;
    Line.ParseIntoArray(F,TEXT(","),false);
    if (F.Num()<10 || (F.Num()-10)%3) return false;
    const bool Manual = F[0] == TEXT("path");
    int Index = -1;
    for (int K=0; K<UE_ARRAY_COUNT(Sets); ++K)
        if (F[0] == Sets[K].Key) Index = K;
    if (Index<0 && !Manual && F[0]!=TEXT("auto")) return false;
    FName Draft[6];
    for (int I=0; I<6; ++I) Draft[I] = FName(*F[I+4]);
    if (!FMatch::ValidTriplets(Draft)) return false;
    FMatch M;
    Stage(M,FCString::Atoi(*F[1]),Index,Draft,FCString::Atoi(*F[2]),FCString::Atoi(*F[3]),Manual);
    M.Harness = true;
    const double Start = M.Live;
    const int Trip = M.Id;
    TArray<FString> Rows;
    Rows.Add(FString::Printf(TEXT("%.3f %.3f %.3f %.3f"), M.T.Length,M.T.Width,M.Rim(0).X,M.ThreeLine()));
    int Node = 10;
    constexpr float Dt = 1.f/60;
    for (int Frame=0; Frame<1800; ++Frame)
    {
        FCommands Input;
        if (Manual)
        {
            while (Node<F.Num() && M.Live-Start >= FCString::Atod(*F[Node])) Node+=3;
            if (Node<F.Num())
            {
                const V2 Goal=M.Rim(0)+V2(-FCString::Atod(*F[Node+1]),FCString::Atod(*F[Node+2]));
                Input.Move=((Goal-M.A[0].P)/M.T.Decision.ArrivalM).GetClampedToMaxSize(1.);
                Input.Turbo = Gap(Goal,M.A[0].P)>M.Speed(0)*(FCString::Atod(*F[Node])-(M.Live-Start));
            }
        }
        const float Clock = M.Clock;
        M.Step(Dt,Input);
        const auto &S=M.Audit.Set;
        const auto &H=M.Audit.Help;
        const bool Shot=M.Phase==EPlay::Shot || M.Phase==EPlay::Dunk;
        const bool Lost=M.Id!=Trip || M.Team!=0 || M.Phase==EPlay::Inbound;
        const bool Done=Shot || Lost || (Manual && Node==F.Num());
        const float Pct = M.Phase==EPlay::Dunk ? M.T.MaxMake : Shot ? M.ChancePct : -1.f;
        const V2 Ball = M.Phase==EPlay::Carry ? M.A[M.Owner].P : M.Ball;
        FString Row = FString::Printf(TEXT("%.4f %d %d %d %d %d %.3f %.3f %d %d %d %d %d %d %.3f %d %d %d %d %d %d %d"),
            M.Live-Start,S.Index,S.Phase,int(S.Exit),M.Owner,int(M.Phase),Ball.X,Ball.Y,
            M.Audit.IntoSet,M.Audit.Trio.Screens,H.Helper,H.Vacated,int(H.Switched),int(H.HelpedDrive),
            Pct,int(Lost),int(Lost && Clock<=Dt),S.Slots[0],S.Slots[1],S.Slots[2],M.Audit.Low,M.Audit.Hopeless);
        for (int I:M.Players())
        {
            const auto &P=M.A[I];
            Row+=FString::Printf(TEXT(" %.3f %.3f %d %d %d %d"), P.P.X,P.P.Y,P.Mark,
                int(P.Route==ERoute::Set),P.Bowl.ScreenLeft>0 ? P.Bowl.ScreenBy : -1,int(P.Bowl.ScreenResult));
        }
        Rows.Add(MoveTemp(Row));
        if (Done) break;
    }
    return FFileHelper::SaveStringArrayToFile(Rows,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
}

// Explicit runner target, separate from the regular T3 automation suite.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayLabExport,"PlayLab.Export",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayLabExport::RunTest(const FString &)
{
    FString Dir;
    TArray<FString> Requests;
    if (!FParse::Value(FCommandLine::Get(),TEXT("-PlayLabDir="),Dir) ||
        !FFileHelper::LoadFileToStringArray(Requests,*(Dir/TEXT("batch.csv"))) || !Requests.Num()) return false;
    for (int K=0; K<Requests.Num(); ++K)
        if (!HoopsAI::Lab::Trial(Requests[K],Dir/FString::Printf(TEXT("%d.trace"),K)))
        {
            AddError(FString::Printf(TEXT("Invalid trial %d or trace write failure"),K));
            return false;
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSetBookTest,"T3.Policy.PlayLab.Sets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSetBookTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace HoopsAI::Book;
    constexpr int K=0;
    TestEqual(TEXT("Back screen fixture"),FString(Sets[K].Key),FString(TEXT("back1")));
    {
        const auto &Play=Sets[K];
        TestTrue(Play.Key,Play.Beats[0].Trigger==Form && Play.BailS>0 && Play.Count<=UE_ARRAY_COUNT(Play.Beats));
        for (int N=0; N<Play.Count; ++N)
        {
            const auto &Beat=Play.Beats[N];
            int Passes=0;
            for (auto &Job:Beat.Jobs)
            {
                const bool Send=Job.Move==Feed || Job.Move==HandOffPass;
                Passes+=int(Send);
                if (Send || Job.Move==Pick || Job.Move==Use)
                    TestTrue(TEXT("Action has a partner"),Job.Partner<Nobody && &Job!=&Beat.Jobs[Job.Partner]);
            }
            TestTrue(TEXT("Bounded phase with a unique passer on catch"),Beat.MinS<=Beat.LimitS &&
                Beat.LimitS>0 && Passes==int(Beat.Trigger==Catch));
        }
        for (int Mirror:{-1,1})
        {
            FMatch M;
            Lab::Stage(M,119,K,nullptr,0,Mirror,false);
            PlanTeam(M,M);
            UpdateSet(M,M);
            const auto &S=M.Audit.Set;
            TestTrue(TEXT("Set begins with three roles"), S.Index==K && S.Phase==0 &&
                S.Slots[Lead]==0 && S.Slots[Wing]!=S.Slots[Post]);
            if (S.Phase<0) continue;
            const int I=S.Slots[Wing];
            TestTrue(TEXT("Wings mirror their entry"), RunSet(M,FPlanRead(M,I)) && M.Plans[I].Target.Y*M.A[I].P.Y>0);
            M.Clock=Play.BailS;
            UpdateSet(M,M);
            TestTrue(TEXT("Freelance on a short clock"), S.Phase<0 && !RunSet(M,FPlanRead(M,I)));
        }
    }
    FMatch Human;
    Lab::Stage(Human,119,0,nullptr,0,1,true);
    PlanTeam(Human,Human);
    UpdateSet(Human,Human);
    TestTrue(TEXT("Human team stays freelance"),Human.Audit.Set.Phase<0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenUseTest,"T3.Policy.PlayLab.ScreenUse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenUseTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    using namespace HoopsAI::Book;
    // Drive the real planner, not successive calls with preassigned owners.
    // Every observed advance needs its corresponding basketball action.
    int Full=0, Plants=0;
    constexpr int K=0;
    {
        FName Lineup[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
        FMatch G;
        Lab::Stage(G,404,K,Lineup,0,1,false);
        G.Harness=true;
        const auto &Play=Sets[K];
        const auto &Call=G.Audit.Set;
        const int Trip=G.Id;
        int Last=-1;
        float Planted=-1;
        float Set=-1, ContactAt=-1, UseAt=-1, Sent=-1, Caught=-1, Rim=-1;
        int Guard=-1;
        float Hip=-1;
        for (int Tick=0; Tick<1080 && G.Id==Trip; ++Tick)
        {
            G.Step(1.f/60,{});
            if (G.Id!=Trip) break;
            const auto& Ride=G.Audit.Picks[2];
            if (Ride.Active(Trip) && Ride.User==0)
            {
                if (Set<0)
                {
                    Set=Ride.At;
                    Guard=Ride.Guard;
                    TestTrue(TEXT("Screener planted on the cutter's mark"),
                        G.A[2].Route==ERoute::Set && G.A[2].Velocity.Size()<=G.T.PlantSpeed &&
                        Gap(G.A[Guard].P,G.A[2].P)<=ScreenUse::NearM);
                }
                if (Ride.Passed>=0) { UseAt=Ride.Passed; Hip=Ride.Clearance; }
            }
            if (Guard>=0 && ContactAt<0 && G.A[Guard].Bowl.ScreenId==Trip &&
                G.A[Guard].Bowl.ScreenBy==2 && G.A[Guard].Bowl.ScreenLeft>0) ContactAt=G.Live;
            if (UseAt>=0 && Sent<0 && Call.Phase==3 && G.Phase==EPlay::Pass && G.Owner==1 && G.PassReceiver==0)
                Sent=G.Live;
            if (Sent>=0 && Caught<0 && G.Phase==EPlay::Carry && G.Owner==0) Caught=G.Live;
            if (G.Phase==EPlay::Shot || G.Phase==EPlay::Dunk)
            {
                if (G.Owner==0 && (G.Phase==EPlay::Dunk || G.Scoop || G.Floater ||
                    Gap(G.A[0].P,G.Rim(0))<=G.T.LayTravel)) Rim=G.Live;
                break;
            }
            if (Call.Exit!=FSetCall::None) continue;
            if (Call.Phase!=Last)
            {
                TestEqual(TEXT("Set actions advance in sequence"),Call.Phase,Last+1);
                if (Last>=0 && Play.Beats[Last].Trigger==Catch)
                    for (const auto &Job : Play.Beats[Last].Jobs)
                        if (Job.Move==Feed || Job.Move==HandOffPass)
                            TestEqual(TEXT("The intended receiver caught the ball"),G.Owner,Call.Slots[Job.Partner]);
                if (Last>=0 && Play.Beats[Last].Trigger==Contact)
                {
                    TestTrue(TEXT("A timeout cannot substitute for a held screen"),
                        Planted>=0 && G.Live-Planted>=PlantS-.001f);
                    ++Plants;
                }
                Last=Call.Phase;
            }
            Planted=Call.Planted;
        }
        Full+=Last==Play.Count-1;
        UE_LOG(LogTemp,Display,TEXT("BACK_CHAIN seed=404 id=%d guard=%d plant=%.3f contact=%.3f use=%.3f hip=%.3f pass=%.3f catch=%.3f rim=%.3f"),
            Trip,Guard,Set,ContactAt,UseAt,Hip,Sent,Caught,Rim);
        TestTrue(TEXT("Physical screen and tight cut before the return pass"),
            Set>=0 && ContactAt>=Set && UseAt>=Set && Hip<=.5f && Sent>=FMath::Max(ContactAt,UseAt));
        TestTrue(TEXT("The cutter receives and takes a rim attempt"),Sent>0 && Caught>Sent && Rim>Caught);
        UE_LOG(LogTemp,Display,TEXT("SET_TRIAL play=%s visited=%d total=%d exit=%d elapsed=%.3f"),
            Play.Key,Last+1,Play.Count,int(Call.Exit),G.Live-5);
    }
    TestTrue(TEXT("Live entries reach a finish and use planted picks"),Full>0 && Plants>0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenAwayTest,"T3.Policy.PlayLab.ScreenAway",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FScreenAwayTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FName Lineup[]={"ishani_menon","mina_takahashi","sina_taufa","ji_yeon_park","amara_okafor","luana_ferraz"};
    FMatch G;
    Lab::Stage(G,404,Book::AwayIndex,Lineup,0,1,false);
    G.Harness=true;
    const auto& Call=G.Audit.Set;
    const int Trip=G.Id;
    float Entry=-1, Plant=-1, Used=-1, Hip=-1, Sent=-1, Received=-1, Attempt=-1;
    int Target=-1, Shooter=-1, Grade=-1;
    bool Jumper=false;
    float ReceiveSpeed=-1;
    const auto Handle=ShotOpenness::OnRelease.AddLambda(
        [&](const FMatch& M,int I,const FShotGrade&,const ShotOpenness::FRead& Open)
        {
            if (&M!=&G || M.Id!=Trip) return;
            Shooter=I;
            Grade=int(Open.Band);
            Jumper=!M.Scoop;
            Attempt=M.Live;
        });
    for (int Tick=0; Tick<900 && G.Id==Trip; ++Tick)
    {
        G.Step(1.f/60,{});
        if (G.Id!=Trip) break;
        if (Entry<0 && G.Owner==1 && G.Phase==EPlay::Carry && G.Passer==0) Entry=G.Live;
        const auto& Pick=G.Audit.Picks[0];
        if (Pick.Active(Trip) && Pick.User==2 && Pick.Ball==1 && (Call.Phase==2 || Call.Phase==3))
        {
            if (Plant<0 && G.A[0].Route==ERoute::Set && G.A[0].Velocity.Size()<=G.T.PlantSpeed)
                Plant=Pick.At;
            if (Pick.Passed>=0) { Used=Pick.Passed; Hip=Pick.Clearance; }
        }
        if (Call.AwayTarget>=0) Target=Call.AwayTarget;
        if (Used>=0 && Sent<0 && Call.Phase==3 && G.Phase==EPlay::Pass &&
            G.Owner==1 && G.PassReceiver==Target) Sent=G.Live;
        if (Sent>0 && Received<0 && G.Phase==EPlay::Carry && G.Owner==Target && G.Passer==1)
        {
            Received=G.Live;
            ReceiveSpeed=G.A[Target].Velocity.Size();
        }
        if (G.Phase==EPlay::Dunk)
        {
            Shooter=G.Owner;
            const auto Open=ShotOpenness::Read(G,Shooter,G.A[Shooter].P,EFinish::Power);
            Grade=int(Open.Band);
            UE_LOG(LogTemp,Display,TEXT("AWAY_TAKEOFF id=%d live=%.3f actor=%d defender=%d gap=%.3f top=%.3f team=%.3f handUp=%d earned=%d contained=%d at=%.3f,%.3f"),
                Trip,G.Live,Shooter,Open.Defender,Open.GapM,Open.Top,Open.Team,int(Open.HandUp),int(Open.Earned),
                int(G.IsContained(Shooter)),G.A[Shooter].P.X,G.A[Shooter].P.Y);
            Attempt=G.Live;
        }
        if (Attempt>=0 || G.Phase==EPlay::Shot) break;
        if (Tick%3==0 && Received>=0 && G.Owner==Target && G.Phase==EPlay::Carry && Call.Phase>=0)
        {
            FCommands Press;
            Press.Turbo=Press.Shoot=true;
            const auto& H=G.A[Target];
            Press.Move=Unit(G.Rim(G.Team)-H.P);
            const auto Space=ShotOpenness::Read(G,Target,H.P,EFinish::Power);
            UE_LOG(LogTemp,Display,TEXT("AWAY_WINDOW live=%.3f range=%.3f downhill=%.3f power=%d team=%.3f defender=%d gap=%.3f"),
                G.Live,Gap(H.P,G.Rim(G.Team)),H.Velocity|Press.Move,int(G.CanPowerDunk(Target,Press)),
                Space.Team,Space.Defender,Space.GapM);
        }
        if (Tick%12==0 && Call.Phase>=2)
            UE_LOG(LogTemp,Display,TEXT("AWAY_PATH live=%.3f phase=%d s=%.2f,%.2f ball=%.2f,%.2f u=%.2f,%.2f d=%.2f,%.2f point=%.2f,%.2f"),
                G.Live,Call.Phase,G.A[0].P.X,G.A[0].P.Y,G.A[1].P.X,G.A[1].P.Y,G.A[2].P.X,G.A[2].P.Y,G.A[5].P.X,G.A[5].P.Y,G.A[4].P.X,G.A[4].P.Y);
    }
    ShotOpenness::OnRelease.Remove(Handle);
    UE_LOG(LogTemp,Display,TEXT("AWAY_CHAIN seed=404 id=%d entry=%.3f plant=%.3f use=%.3f hip=%.3f move=%d target=%d pass=%.3f catch=%.3f shot=%.3f actor=%d grade=%d jumper=%d speed=%.3f"),
        Trip,Entry,Plant,Used,Hip,int(Call.Break),Target,Sent,Received,Attempt,Shooter,Grade,int(Jumper),ReceiveSpeed);
    TestTrue(TEXT("Passer plants for a tight weak-side cut"),Entry>0 && Plant>Entry && Used>=Plant && Hip<=.5f);
    TestTrue(TEXT("Return finds the read in stride"),(Target==0 || Target==2) && Sent>=Used && Received>Sent);
    TestTrue(TEXT("The screen produces a prompt shot"),Shooter==Target && Received>0 && Attempt>Received && Attempt-Plant<=2.f);
    TestTrue(TEXT("Open-ish or better"),Grade>=int(ShotOpenness::EBand::OpenIsh));
    TestTrue(TEXT("Immediate jumper release"),!Jumper || (Received>0 && Attempt-Received<=.601f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFinishTest,"T3.Policy.PlayLab.Finishes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayFinishTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (int Sign : {-1,1})
    {
        TestTrue(TEXT("Entry preserves the near shoulder"), Book::KeepsFlank({5,3.*Sign},{3,1.5*Sign}));
        TestTrue(TEXT("Follow an open baseline"), Book::KeepsFlank({1,4.*Sign},{.6,2.*Sign}));
        TestFalse(TEXT("Do not cut across help"), Book::KeepsFlank({5,3.*Sign},{3,-1.5*Sign}));
        FMatch M;
        Lab::Stage(M,119,0,nullptr,0,Sign,false);
        const V2 Hoop=M.Rim(0);
        FCommands C;
        C.Post=C.Shoot=true;
        M.A[0].P=Hoop-V2(M.PostRules.HookM+.1,0);
        TestFalse(TEXT("No hook outside the seal"),FPlanRead(M,0).Look(C).Cmd.Shoot);
        M.A[0].P=Hoop-V2(M.PostRules.HookM-.1,0);
        const auto Close=FPlanRead(M,0).Look(C);
        TestTrue(TEXT("Stationary hook uses the ordinary post release"),
            Close.Cmd.Post && Close.Finish==EFinish::Lay && FMath::IsNearlyEqual(Close.Release,M.PostRules.HookS));
        M.Act(0,C,1.f/60);
        TestTrue(TEXT("Legal close gather, no signature"),M.A[0].Post.Hook && !M.A[0].Hook);
        M.A[0].Cancel();
        M.Phase=EPlay::Shot;
        M.Origin=Hoop+V2(-4,2.*Sign);
        M.ReboundSpot=Hoop;
        M.Reserved=-1;
        M.A[0].P=Hoop;
        M.A[1].P=Hoop+V2(-3,-3.*Sign);
        M.Audit.Trio.Id=M.Id;
        M.Audit.Trio.Safety=2;
        Board(M,FPlanRead(M,1));
        Board(M,FPlanRead(M,2));
        TestTrue(TEXT("One opposite the short miss and one stays back"),
            M.A[1].Route==ERoute::Crash && M.Plans[1].Target.Y*Sign<0 &&
            M.A[2].Route==ERoute::Outlet && M.Plans[2].Target.X<0);
    }
    return true;
}

namespace HoopsAI::Lab
{
static void PlaceLantern(FMatch &M)
{
    const int I=M.First(1);
    M.Gain(I);
    M.Transition=M.Takeaway=-100;
    M.Live=7;
    M.Clock=M.T.Possession-3;
    const V2 Rim=M.Rim(1), In=Unit(Rim).GetRotated(25.);
    auto &P=M.A[I];
    P.P=P.Prev=M.Ball=Rim-In*4.9;
    P.Face=In;
    P.Fuel=0;
    for (int J : M.Players())
        if (J!=I)
            M.A[J].P=M.A[J].Prev=M.Rim(0)+V2(0,J-3);
    M.A[0].P=M.A[0].Prev=Rim+V2(0,-2.);
    M.Economy.Power[1]=0;
    PlanTeam(M,M);
    UpdateSet(M,M);
}

static FCommands LanternChoice(FMatch &M,int I,float Dt)
{
    FCommands Presses[6]{};
    bool Done[6]{};
    Presses[I]=M.Bot(I,Dt);
    ChoosePower(M,Presses,Done,Dt);
    return Presses[I];
}

#if WITH_EDITOR
// Controlled shot for QA only. Warm the camera before the decision. Do not
// force a skill, pose or flight. The AI must buy and release its own shot.
void LanternFrame(FMatch &M,int N,float Dt,TFunctionRef<void()> Advance)
{
    if (M.PlayerCount()!=6 || M.Audit.Seed!=119 || M.Data[3].Id!="tala_dizon")
    {
        Advance();
        return;
    }
    const int I=M.First(1);
    if (N==0)
    {
        Place(M,0,0,1);
        PlaceLantern(M);
        M.Economy.Power[1]=M.ChargeRules().PowerSegments*M.ChargeRules().Signature.Cost;
        COURT_REPORT(TEXT("LANTERN_PROOF stage=begin seed=%d slot=%d trip=%d live=%.3f"),
                     int32(M.Audit.Seed),I,M.Id,M.Live);
    }
    if (N<60) return;
    if (N==60)
    {
        const int Before=M.TeamPower(1);
        const int Cost=M.ChargeCost(I,false);
        const FCommands Bid=LanternChoice(M,I,Dt);
        const bool Legal=Bid.Special && M.Signature(I,Bid,Dt,true);
        if (Legal) M.Act(I,Bid,Dt);
        COURT_REPORT(TEXT("LANTERN_PROOF stage=cast seed=%d slot=%d trip=%d live=%.3f legal=%d debit=%d cost=%d hold=%d"),
                     int32(M.Audit.Seed),I,M.Id,M.Live,int(Legal),Before-M.TeamPower(1),Cost,int(M.A[I].FloatShot));
        return;
    }
    const bool Holding=M.Phase==EPlay::Carry && M.Owner==I && M.A[I].FloatShot;
    Advance();
    if (Holding && M.Phase==EPlay::Shot && M.Owner==I && M.Floater && !M.Ultimate)
        COURT_REPORT(TEXT("LANTERN_PROOF stage=release seed=%d slot=%d trip=%d live=%.3f frame=%d"),
                     int32(M.Audit.Seed),I,M.Id,M.Live,N);
}
#endif
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayLanternTest,"T3.Policy.PlayLab.Lantern",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayLanternTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    FName Draft[]={"ishani_menon","mina_takahashi","sina_taufa","tala_dizon","amara_okafor","luana_ferraz"};
    FMatch M;
    Lab::Stage(M,119,0,Draft,0,1,false);
    Lab::PlaceLantern(M);
    const int I=M.First(1);
    auto &P=M.A[I];
    const V2 Rim=M.Rim(1);
    const FPlanRead R(M,I);
    TestTrue(TEXT("Tala is the set handler"),M.Audit.Set.Phase==0 && M.Audit.Set.Slots[0]==I);
    TestFalse(TEXT("Cannot cast on an empty bar"),R.BestShot(true).Cmd.Special);
    const int Cost=M.ChargeCost(I,false);
    const int Before=M.ChargeRules().PowerSegments*Cost;
    M.Economy.Power[1]=Before;
    const auto Normal=R.BestShot(), Skill=R.BestShot(true);
    constexpr float Dt=1.f/60;
    const FCommands Bid=Lab::LanternChoice(M,I,Dt);
    const bool Cast=Bid.Special && M.Signature(I,Bid,Dt,true);
    UE_LOG(LogTemp,Display,TEXT("AI LANTERN seed=119 actor=%d range=%.2f ordinary=%.3f skill=%.3f floor=%.3f risk=%.3f cast=%d"),
        I,Gap(P.P,Rim),Normal.EV,Skill.EV,Skill.Floor,Skill.Risk,int(Cast));
    TestTrue(TEXT("Open floater earns the team bid"),PowerShot(Skill,Normal) && Cast);
    if (!Cast) return false;
    M.Act(I,Bid,Dt);
    TestTrue(TEXT("One paid Lantern Drop"),P.FloatShot && M.TeamPower(1)==Before-Cost && !M.CanSpendPower(I));
    for (int Tick=0; Tick<120 && M.Phase==EPlay::Carry; ++Tick)
        M.Act(I,M.Steer(I,Dt),Dt);
    TestTrue(TEXT("Release through the legal hold"),M.Phase==EPlay::Shot && M.Floater && !M.Ultimate);
#if WITH_EDITOR
    // Also exercise the capture clock and normal match step after the AI bid.
    M.Start(-1,119,Draft,180,true,TEXT("Solstice"),3);
    M.ConfigureQuickMatch();
    M.Harness=true;
    for (int N=0; N<=180; ++N)
    {
        Lab::LanternFrame(M,N,Dt,[&]{ M.Step(Dt,{}); });
        if (N==60)
            TestTrue(TEXT("Controlled gather buys Lantern Drop"),M.A[I].FloatShot && M.TeamPower(1)==Before-Cost);
        if (N>60 && M.Phase==EPlay::Shot) break;
    }
    TestTrue(TEXT("Controlled match releases the floater"),M.Owner==I && M.Phase==EPlay::Shot && M.Floater && !M.Ultimate);
#endif
    return true;
}
#endif

#include "roster/roster.h"
#include "Match.h"

#include "AIAdvantage.h"
#include "DribbleRead.h"
#include "RimProtection.h"
#include "fixture.h"

CORE_TEST(FDriveOutcomeTest, "T3.AI.DriveOutcomes")
bool FDriveOutcomeTest::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    FName Names[]={"freya_lindqvist","tala_dizon","ari","mina_takahashi","kai","nour_el_sayed"};
    for (int Side:{0,1})
    {
        if (Side) for (int I=0;I<3;++I) Swap(Names[I],Names[I+3]);
        FMatch M;
        M.Start(-1,119,Names,300,true);
        RimRoster::Deal(M);
        M.ConfigureQuickMatch();
        const int I=M.First(Side),J=M.First(1-Side);
        M.Gain(I);
        M.Live=9;
        M.Clock=10;
        M.Transition=-100;
        const V2 In=M.Rim(Side).GetSafeNormal();
        for (int K:M.Players())
        {
            auto& P=M.A[K];
            P.Cancel();
            P.P=P.Prev=-In*6+V2(0,K-3);
            P.Face=M.TeamOf(K)==Side ? In : -In;
            P.Velocity={};
            P.Caught=5;
            P.Mark=(K+3)%6;
        }
        auto& H=M.A[I];
        H.P=M.Rim(Side)-In*6;
        H.TargetMark=J;
        H.LastCross=M.Live-.6f;
        H.CrossExitAt=M.Live;
        H.Velocity=In*4.;
        M.A[J].P=H.P-In*(M.T.TargetRangeM+.1);
        TestTrue(TEXT("First free read can use the beaten hip after clip cleanup"),HoopsAI::Advantage(M,I).Beaten);
        H.Caught=.05f;
        TestFalse(TEXT("New touch cannot borrow a drive"),HoopsAI::Advantage(M,I).Beaten);
        H.Caught=5;
        H.Velocity={};
        TestFalse(TEXT("Standing still is not a blow-by"),HoopsAI::Advantage(M,I).Beaten);
        H.Velocity=In*5.;
        M.A[J].P=H.P+In;
        TestFalse(TEXT("Recovered mark closes the window"),HoopsAI::Advantage(M,I).Beaten);

        H.P=M.Rim(Side)-In*1.2;
        H.SprintCommit=4000;
        H.Fuel=70;
        FCommands C;
        C.Turbo=C.Shoot=true;
        C.Move=In;
        TestTrue(TEXT("Power finish is available"),M.CanPowerDunk(I,C));
        M.CommitSprint(I,C,Dt);
        TestTrue(TEXT("Last sprint step carries into the paid dunk"),C.Turbo && H.SprintCommit<0);
        M.CommitSprint(I,C,Dt);
        TestFalse(TEXT("A second request cannot skip cooldown"),C.Turbo);
    }
    return true;
}

CORE_TEST(FDriveRecoveryTest, "T3.Rules.DriveRecovery")
bool FDriveRecoveryTest::RunTest(const FString&)
{
    const FName Names[]={"kira","val_kovacs","ari","amara_okafor","mina_takahashi","kai"};
    FMatch M;
    M.Start(-1,119,Names,300,true);
    RimRoster::Deal(M);
    M.Gain(0);
    auto& H=M.A[0];
    H.MoveClip="OB_Quick_L";
    H.CrossAge=.1f;
    H.GuardState={};
    H.TargetMark=-1;
    M.Data[0].Handle=35;
    const float Base=M.HandleLossPct(0);
    TestTrue(TEXT("Clean crossover has lower risk"),DribbleRead::CrossLossPct(M,0)<Base);
    H.GuardState.Pressured=true;
    TestTrue(TEXT("Past pressure alone cannot penalize a free crossover"),DribbleRead::CrossLossPct(M,0)<Base);
    auto Pressed=M;
    Pressed.A[0].P={};
    Pressed.A[3].P={.9,0};
    Pressed.A[3].Face={-1,0};
    Pressed.A[3].Stance=Pressed.T.PlantTime;
    TestTrue(TEXT("Active containment retains the risk"),Pressed.IsContained(0) && DribbleRead::CrossLossPct(Pressed,0)>=Base);
    H.GuardState.Pressured=false;
    H.TargetMark=3;
    TestEqual(TEXT("Low-handle guard forcing a move"),DribbleRead::CrossLossPct(M,0),Base);
    H.TargetMark=-1;
    H.GuardState.Burst=true;
    TestEqual(TEXT("Speed does not fix poor handling"),DribbleRead::CrossLossPct(M,0),Base);
    H.GuardState.Burst=false;
    H.Repeat=true;
    TestEqual(TEXT("Repeat stays exposed"),DribbleRead::CrossLossPct(M,0),Base);
    M.Data[0].Handle=55;
    const float Mid=DribbleRead::CrossLossPct(M,0);
    TestTrue(TEXT("Developing handler has lower risk"),Mid>0 && Mid<Base);
    M.Data[0].Handle=79;
    const float Near=DribbleRead::CrossLossPct(M,0);
    TestTrue(TEXT("79 still has a small risk on a repeat"),Near>0 && Near<Mid);
    M.Data[0].Handle=80;
    TestEqual(TEXT("80 removes self-drops even on a repeat"),DribbleRead::CrossLossPct(M,0),0.f);
    M.Data[0].Handle=90;
    TestEqual(TEXT("Skilled handler can be stripped but does not self-drop"),DribbleRead::CrossLossPct(M,0),0.f);
    M.Data[0].Handle=35;
    for (auto& Band:M.T.HandleBands) Band.StartPct=Band.EndPct=100;
    const float Marker=M.MoveTiming(H.MoveClip).FumbleS;
    if (!TestTrue(TEXT("Drop at the authored marker"),M.RollHandle(0,Marker-.001f,Marker))) return false;
    TestTrue(TEXT("Loose ball pending"),H.SelfLosses==1 && H.Turnovers==0 && M.Phase==EPlay::Loose);
    for (int Winner:{0,1,3})
    {
        auto Recovered=M;
        Recovered.Gain(Winner);
        Recovered.Gain(Winner);
        TestEqual(TEXT("Only opponent recovery costs a turnover, once"),
            Recovered.A[0].Turnovers,Winner==3 ? 1 : 0);
    }
    M.Restart(1,true);
    TestEqual(TEXT("Lost inbound also counts"),H.Turnovers,1);

    // A defensive Ultimate can secure the ball directly, without a Loose phase.
    for (bool Block:{false,true})
    {
        FMatch Play;
        Play.Start(-1,119,Names,300,true);
        RimRoster::Deal(Play);
        Play.Gain(0);
        const int J=Block ? 3 : 4;
        Play.Phase=Block ? EPlay::Shot : EPlay::Pass;
        Play.Stopper=J;
        Play.Stopped=Play.Owner;
        Play.SecureStop();
        TestEqual(TEXT("Paid steal charges the passer, caught block records a miss"),
            Play.A[0].Turnovers,Block ? 0 : 1);
        TestTrue(TEXT("Credit belongs to the defender securing the ball"),
            Play.Owner==J && (Block ? Play.BoxScore[J].Blocks : Play.BoxScore[J].Steals)==1);
    }
    return true;
}

CORE_TEST(FRimMatchupTest, "T3.Block.RelativeReach")
bool FRimMatchupTest::RunTest(const FString&)
{
    const FName Names[]={"kira","val_kovacs","freya_lindqvist","mina_takahashi","zane","amara_okafor"};
    FMatch M;
    M.Start(-1,119,Names,300,true);
    RimRoster::Deal(M);
    const auto Reach=[&](int I,int J)
    {
        M.Gain(I);
        return RimProtection::PalmAllowance(M,J);
    };
    for (int J:{3,4,5})
    {
        const double Small=Reach(0,J),Mid=Reach(1,J),Large=Reach(2,J);
        TestTrue(TEXT("Each higher release tier costs reach"),Small>Mid && Mid>Large && Large>0);
    }
    const double Anchor=Reach(2,5),Scorer=Reach(2,4);
    TestTrue(TEXT("A rim protector beats a scoring big on the same release"),Anchor>Scorer);
    // Repeat the same gather at different positions and times. Neither a
    // close guard nor a well-positioned anchor should get an automatic result.
    auto Trials=[&](int I,int J)
    {
        constexpr float Dt=1.f/60;
        int Hits=0;
        M.Gain(I);
        M.Live=9;
        for (double Gap:{.65,.85,1.05,1.25,1.45})
        for (double Offset:{-.5,-.25,0.,.25,.5})
        for (int Tick=3;Tick<=14;++Tick)
        {
            auto Play=M;
            auto& H=Play.A[I];
            auto& D=Play.A[J];
            H.Face={1,0};
            H.PressD=1.65f;
            Play.Ball=H.P=Play.Rim(0)-H.Face*H.PressD;
            Play.Z=Play.T.Hand;
            H.Finish=EFinish::Lay;
            H.Lay=.3f;
            D.P=H.P+V2(Gap,Offset);
            D.Face=-H.Face;
            D.NormalJump=true;
            D.Air=Tick*Dt;
            Play.Shoot();
            Hits+=Play.PendingBlock.Player==J;
        }
        return Hits;
    };
    const int Even=Trials(0,3),Up=Trials(1,3),TwoUp=Trials(2,3);
    TestTrue(TEXT("A smaller defender can still win on timing"),Even>Up && Up>TwoUp && TwoUp>0);
    const int Big=Trials(2,4),Protector=Trials(2,5);
    TestTrue(TEXT("Height helps and technique separates two bigs"),TwoUp<Big && Big<Protector && Protector<300);
    M.Data[4].Block=35;
    const double Weak=Reach(2,4);
    M.Data[4].Block=90;
    TestTrue(TEXT("Block skill matters at fixed height and rim help"),Reach(2,4)>Weak);
    return true;
}

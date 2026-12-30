#include "Match.h"
#include "DribbleRead.h"
#include "FrameMods.h"
#include "ShotOpenness.h"
#include "recast.h"
#include "fixture.h"

CORE_TEST(FFrameModsHandleTest, "T3.Rules.FrameModsHandle")
bool FFrameModsHandleTest::RunTest(const FString&)
{
    // Frame tuning, Handle side (BASKETBALL_FIRST.md "Frame tuning", FRAME_BALANCE.md 1).
    const auto& Fwd=FrameMods(true);
    const auto& Grd=FrameMods(false);
    TestTrue(TEXT("Forward row"),Fwd.HandleDelta==-12 && Fwd.PlainDribbleExposed && FMath::IsNearlyEqual(Fwd.FumbleCap,.35f));
    TestTrue(TEXT("Guards are unchanged"),Grd.HandleDelta==0 && !Grd.PlainDribbleExposed && Grd.FumbleCap==1.f &&
        Grd.PassSpeedScale==1.f && Grd.BlockReachM==0.f && Grd.SealBonus==0.f);
    TestEqual(TEXT("Effective and rated Handle round-trip"),RatedHandle(EffectiveHandle(55,true),true),55);
    FMatch M;
    M.Start(0,119,nullptr,180,false);
    const auto* Roster=RimBridge::GRosterTable.get();
    if (!TestNotNull(TEXT("Roster"),Roster)) return false;
    for (int I=0;I<M.PlayerCount();++I)
    {
        const auto* Row=Roster->FindRow(M.Data[I].Id);
        if (Row && !M.Data[I].Id.IsNone())
            TestEqual(*FString::Printf(TEXT("%s plays at effective Handle"),*M.Data[I].Id.ToString()),
                M.Data[I].Handle,EffectiveHandle(Row->Handle,Row->AppliesHandlePenalty(M.A[I].ForwardRig)));
    }
    // Physical bounce windows apply to both frames without Turbo Lockdown.
    M.Gain(0);
    M.Live=3;
    const int J=M.Opponents(0)[0];
    auto Setup=[&](FMatch& G,bool Forward,double Gap,float Phase)
    {
        auto& H=G.A[0];
        auto& Q=G.A[J];
        H.ForwardRig=Forward;
        H.CrossAge=H.Lay=H.Extra=0;
        H.Committed=false;
        const V2 In=(G.Rim(0)-H.P).GetSafeNormal();
        Q.P=H.P+In*Gap;
        Q.Face=-In;
        Q.Velocity=H.Velocity={};
        Q.GuardState.Handler=G.Owner;
        Q.GuardState.RunTarget=-1;
        G.Dribbling=true;
        G.DribbleBeat.Phase=Phase;
    };
    const float Rate=CarryBounce::TravelRate(0.f);
    const float Early=.5f*DribbleRead::Rules().PlainWindowS*Rate, Late=(DribbleRead::Rules().PlainWindowS+.1f)*Rate;
    {
        FMatch G=M;
        Setup(G,true,.8,Early);
        TestTrue(TEXT("Locked-down forward is exposed just after the bounce"),G.IsLockedDown(J) && DribbleRead::PlainOpen(G,0,0) && G.Window(0,0));
        Setup(G,true,.8,Late);
        TestFalse(TEXT("Closed later in the bounce"),DribbleRead::PlainOpen(G,0,0));
        Setup(G,false,.8,Early);
        G.A[J].GuardState.Handler=-1;
        G.Data[0].Handle=40;
        TestTrue(TEXT("Ordinary guard bounce without lockdown"),G.Window(0,0));
        G.DribbleBeat.Phase=.15f*Rate;
        TestTrue(TEXT("Weak handle remains vulnerable"),G.Window(0,0));
        G.Data[0].Handle=95;
        TestFalse(TEXT("Elite handle recovers sooner"),G.Window(0,0));
        Setup(G,true,1.45,Early);
        TestFalse(TEXT("Beyond steal range is not exposed"),DribbleRead::PlainOpen(G,0,0));
        Setup(G,true,.8,Early);
        G.A[0].CrossAge=UE_SMALL_NUMBER;
        TestFalse(TEXT("A move ends plain exposure"),DribbleRead::PlainOpen(G,0,0));
    }
    {
        FMatch G=M;
        G.Data[0].Handle=40;
        G.Data[J].Steal=60;
        G.Ball=G.A[0].P;
        TestTrue(TEXT("Plain strip formula"),FMath::IsNearlyEqual(DribbleRead::PlainStripChance(G,0,J),.306f,.001f));
        G.Data[J].Steal=99;
        TestTrue(TEXT("Base strip chance caps before the ball-side bonus"),FMath::IsNearlyEqual(DribbleRead::PlainStripChance(G,0,J),.51f,.001f));
        G.Ball+=(G.A[J].P-G.A[0].P).GetSafeNormal()*.3;
        TestTrue(TEXT("Reaching on the exposed side earns a bonus"),FMath::IsNearlyEqual(DribbleRead::PlainStripChance(G,0,J),.67f,.001f));
    }
    {
        FMatch G=M;
        Setup(G,false,.8,Early);
        G.Selected=J;
        G.Human=G.TeamOf(J);
        G.Data[J].Steal=55;
        G.Data[0].Handle=55;
        G.Ball=G.A[0].P;
        const float Even=DribbleRead::PlainStripChance(G,0,J);
        G.Data[J].Steal=90;
        const float Strong=DribbleRead::PlainStripChance(G,0,J);
        G.Data[0].Handle=90;
        TestTrue(TEXT("Manual reach rewards hands and respects handle"),
            Strong>Even && DribbleRead::PlainStripChance(G,0,J)<Strong);
        G.Data[0].Handle=40;
        G.Z=.35f;
        G.A[J].Victim=0;
        int Wins=0;
        for (int Seed=1;Seed<=100;++Seed)
        {
            FMatch Trial=G;
            Trial.ReadRolls.Initialize(Seed);
            Trial.Steal(J);
            if (Trial.Owner==J && Trial.BoxScore[J].Steals==1) ++Wins;
            TestTrue(TEXT("Manual low pocket is secured or defended"),Trial.Phase==EPlay::Carry);
        }
        TestTrue(TEXT("Even a specialist can miss a clean pocket"),Wins>0 && Wins<100);
    }
    {
        // One roll per bounce: the second poke in the same bounce is an ordinary miss.
        FMatch G=M;
        Setup(G,true,.8,Early);
        G.A[0].PlainRolledAt=DribbleRead::BounceAt(G,0);
        auto& Q=G.A[J];
        Q.Victim=G.Owner;
        Q.Reach=0;
        G.Steal(J);
        TestTrue(TEXT("Only one poke roll per bounce"),G.Owner==0 && Q.Whiff>=G.T.Miss*.99f);
        TestTrue(TEXT("Miss has a second recovery period"),Q.Retreat>Q.Lock && Q.Lock==G.T.Miss);
        Q.Lock=Q.Whiff=0;
        FCommands Tap;
        Tap.Reach=true;
        G.Act(J,Tap,1.f/60);
        TestTrue(TEXT("Mashing during the foot recovery cannot start another reach"),!Q.Reach);
        Q.Retreat=0;
        G.Act(J,{},1.f/60);
        TestTrue(TEXT("An ignored tap does not queue"),!Q.Reach);
        G.Act(J,Tap,1.f/60);
        TestTrue(TEXT("A fresh press can reach after recovery"),Q.Reach>0);
    }
    return true;
}
CORE_TEST(FEarnedSpaceTest, "T3.Rules.EarnedSpace")
bool FEarnedSpaceTest::RunTest(const FString&)
{
    // Earned space (BASKETBALL_FIRST.md "Shot openness"): ShotOpenness::Earned on the bitten defender.
    FMatch M;
    M.Start(0,119,nullptr,180,false);
    M.Gain(0);
    M.Live=3;
    const auto& R=DribbleRead::Rules();
    const int J=M.Opponents(0)[0], K=M.Opponents(0)[1];
    auto& H=M.A[0];
    auto& Q=M.A[J];
    auto Place=[&](double Gap,bool Facing)
    {
        const V2 In=(M.Rim(0)-H.P).GetSafeNormal();
        Q.P=H.P+In*Gap;
        Q.Face=Facing ? -In : In;
        Q.Bite={};
    };
    TestEqual(TEXT("No window before a bite"),ShotOpenness::Earned(M,J).Scale,1.f);
    DribbleRead::Earn(M,J,false,1);
    auto E=ShotOpenness::Earned(M,J);
    TestTrue(TEXT("A bite scales his contest"),FMath::IsNearlyEqual(E.Scale,R.EarnBitesScale) &&
        FString(E.Source)==TEXT("bites") && FMath::IsNearlyEqual(E.Until,M.Live+R.EarnBitesS));
    TestEqual(TEXT("Only the defender who bit"),ShotOpenness::Earned(M,K).Scale,1.f);
    M.Live+=.3f;
    DribbleRead::Earn(M,J,true,1);
    E=ShotOpenness::Earned(M,J);
    TestTrue(TEXT("A new bite refreshes, never stacks"),FMath::IsNearlyEqual(E.Scale,R.EarnTerriblyScale) &&
        FString(E.Source)==TEXT("bites terribly") && FMath::IsNearlyEqual(E.Until,M.Live+R.EarnTerriblyS));
    // Back within EarnRecoverM and facing ends it early, after he has been away; it stays ended.
    Place(R.EarnRecoverM+.5,true);
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Still beaten while away"),ShotOpenness::Earned(M,J).Scale<1.f);
    Place(R.EarnRecoverM-.2,false);
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Close but not facing is not back"),ShotOpenness::Earned(M,J).Scale<1.f);
    Place(R.EarnRecoverM-.2,true);
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Back and facing ends it"),ShotOpenness::Earned(M,J).Scale,1.f);
    Place(R.EarnRecoverM+.5,true);
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Ended stays ended"),ShotOpenness::Earned(M,J).Scale,1.f);
    // Expiry at Until.
    DribbleRead::Earn(M,J,false,1);
    M.Live+=R.EarnBitesS+.01f;
    TestEqual(TEXT("Window ends at Until"),ShotOpenness::Earned(M,J).Scale,1.f);
    // Catch-fake sources: a jab, and a pump fake once he lunges.
    DribbleRead::Earn(M,J,false,2);
    TestEqual(TEXT("Jab label"),FString(ShotOpenness::Earned(M,J).Source),FString(TEXT("jab")));
    Q.Bite.Lunge=1;
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Pump label"),FString(ShotOpenness::Earned(M,J).Source),FString(TEXT("pump")));
    // A held-ball pump fake: a defender who leaves his feet bit it terribly.
    Q.EarnedBite={};
    Q.Bite={};
    H.Pose="PumpFake";
    H.PoseTime=.3f;
    Q.Air=.2f;
    DribbleRead::TrackEarned(M);
    E=ShotOpenness::Earned(M,J);
    TestTrue(TEXT("Jumping at a pump fake"),FString(E.Source)==TEXT("pump") && FMath::IsNearlyEqual(E.Scale,R.EarnTerriblyScale) &&
        FMath::IsNearlyEqual(E.Until,M.Live+R.EarnTerriblyS));
    const float PumpUntil=E.Until;
    M.Live+=.1f;
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Still airborne does not extend it"),FMath::IsNearlyEqual(ShotOpenness::Earned(M,J).Until,PumpUntil));
    Q.Air=0;
    H.Pose=NAME_None;
    H.PoseTime=0;
    // Screens: caught for the rest of the span, laid out terribly.
    auto& S=M.A[K];
    S.EarnedBite={};
    S.Bowl.ScreenId=M.Id;
    S.Bowl.ScreenLeft=.6f;
    S.Bowl.ScreenResult=EScreenResult::Caught;
    DribbleRead::TrackEarned(M);
    E=ShotOpenness::Earned(M,K);
    TestTrue(TEXT("Caught on a screen"),FString(E.Source)==TEXT("screen") && FMath::IsNearlyEqual(E.Scale,R.EarnBitesScale) &&
        FMath::IsNearlyEqual(E.Until,M.Live+.6f));
    S.EarnedBite={};
    S.Bowl.ScreenResult=EScreenResult::LaidOut;
    DribbleRead::TrackEarned(M);
    TestTrue(TEXT("Laid out on a screen"),FMath::IsNearlyEqual(ShotOpenness::Earned(M,K).Scale,R.EarnTerriblyScale));
    S.EarnedBite={};
    S.Bowl.ScreenResult=EScreenResult::Over;
    DribbleRead::TrackEarned(M);
    TestEqual(TEXT("Fighting over a screen earns nothing"),ShotOpenness::Earned(M,K).Scale,1.f);
    S.Bowl={};
    UE_LOG(LogTemp,Display,TEXT("EARNED SPACE bites=x%.2f/%.2fs terribly=x%.2f/%.2fs recover=%.2fm facingCos=%.2f"),
        R.EarnBitesScale,R.EarnBitesS,R.EarnTerriblyScale,R.EarnTerriblyS,R.EarnRecoverM,ShotOpenness::FacingCos);
    return true;
}

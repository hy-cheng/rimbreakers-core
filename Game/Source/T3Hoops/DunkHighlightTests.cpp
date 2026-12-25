#include "DunkHighlight.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Match.h"
#include "CourtCamera.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDunkHighlightTest,"T3.Camera.DunkHighlight",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDunkHighlightTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(0,119,nullptr,180,false,TEXT("Solstice"),3);
    M.Gain(0);
    FDunkHighlight Lens;
    TestTrue(TEXT("Local default on"),Lens.Enabled);
    Lens.PowerChance=0;
    Lens.LastStart=M.Live;
    const V2 Hoop=M.Rim(0);
    const int Mark=M.First(1)+2;
    auto ClearLane=[](FMatch& Game)
    {
        for (int J:Game.Opponents(Game.Owner)) Game.A[J].P=Game.Rim(1-Game.Team);
    };
    ClearLane(M);
    M.A[1].P=Hoop; // A teammate under the basket never counts as pressure.
    M.A[0].Finish=EFinish::Power;
    TestFalse(TEXT("Uncommitted attack"),Lens.Update(M,true,false));
    M.A[0].P=M.Rim(0)-V2(3.4,0);
    M.Launch(0,false,0);
    FDunkHighlight Open;
    Open.PowerChance=1;
    M.A[Mark].P=Hoop+V2(0,Open.NearbyOpponentM+.01);
    TestFalse(TEXT("Open power dunk ignores teammate and old guaranteed draw"),Open.Update(M,true,false));
    M.Elapsed=M.Duration-.01f;
    M.A[Mark].P=Hoop;
    TestFalse(TEXT("Arrival after takeoff cannot start a late non-poster"),Open.Update(M,true,false));
    M.Elapsed=0;
    M.A[Mark].P=M.A[0].P+V2(0,Lens.NearbyOpponentM);
    const auto Gameplay=M.Rand.GetCurrentSeed(), Draw=M.DunkRolls.GetCurrentSeed();
    TestTrue(TEXT("Scorer-side opponent triggers non-poster inside old cooldown"),
        Lens.Update(M,true,false) && !Lens.Poster && Lens.Sequence==0);
    TestEqual(TEXT("View does not sample simulation RNG"),M.Rand.GetCurrentSeed(),Gameplay);
    TestEqual(TEXT("View does not sample finish RNG"),M.DunkRolls.GetCurrentSeed(),Draw);
    ClearLane(M);
    TestTrue(TEXT("Committed pressure survives defender retreat"),Lens.Update(M,true,false));
    FDunkHighlight Help;
    TestFalse(TEXT("Open gather"),Help.Update(M,true,false));
    M.Elapsed=.01f;
    M.A[Mark].P=Hoop+V2(0,2.5);
    TestTrue(TEXT("Rim help arriving on approach counts"),Help.Update(M,true,false));
    for (EFinish Other:{EFinish::Lay,EFinish::Putback})
    {
        FDunkHighlight Ordinary;
        Ordinary.PowerChance=1;
        M.A[0].Finish=Other;
        TestFalse(TEXT("No ordinary lay or tip"),Ordinary.Update(M,true,false));
    }
    M.A[0].Finish=EFinish::Power;
    FDunkHighlight Off,Defense,Observer,Special;
    Off.Enabled=false;
    Defense.PowerChance=Observer.PowerChance=Special.PowerChance=1;
    TestFalse(TEXT("Unresolved local block"),Defense.Update(M,true,true));
    TestFalse(TEXT("No observer cut"),Observer.Update(M,false,false));
    M.Ultimate=true;
    TestFalse(TEXT("Respect authored shot"),Special.Update(M,true,false));
    M.Ultimate=false;
    M.PosterLocked=true;
    ++M.Posters;
    TestFalse(TEXT("Setting disables even poster"),Off.Update(M,true,true));
    Defense.LastStart=M.Live;
    TestTrue(TEXT("Contact lock wins over timer"),Defense.Update(M,true,true) && Defense.Poster);
    TestTrue(TEXT("No double cut on upgrade"),Lens.Update(M,true,false) && Lens.Poster && Lens.Sequence==0);
    M.PosterLocked=false;
    M.Restart(1,false,true);
    TestTrue(TEXT("Maintain slam while the scored ball drops"),Lens.Update(M,true,false) && Lens.Weight==1);
    TestTrue(TEXT("Return from the last clear lens, no inbound angle search"),Lens.HoldSlamPose);
    double Last=1;
    for (int K=0;K<38;++K)
    {
        M.ResetAge=K/60.f;
        M.Live=1.f+M.ResetAge;
        Lens.Update(M,true,false);
        if (!TestTrue(TEXT("Monotonic handoff"),Lens.Weight<=Last)) return false;
        TestEqual(TEXT("Keep the exit pose throughout the ease"),Lens.HoldSlamPose,Lens.Visible);
        Last=Lens.Weight;
    }
    TestFalse(TEXT("Back before live inbound"),Lens.Visible);
    M.Gain(0);
    M.A[0].P=M.Rim(0)-V2(3.4,0);
    M.A[0].Finish=EFinish::Power;
    M.Launch(0,false,2);
    TestTrue(TEXT("Second guarded finish inside 20 seconds"),Lens.Update(M,true,false));
    M.Phase=EPlay::Loose;
    TestFalse(TEXT("Block returns immediately"),Lens.Update(M,true,false));
    FDunkHighlight SkippedContact;
    M.Phase=EPlay::Dunk;
    TestFalse(TEXT("Keep defender in control before contact"),SkippedContact.Update(M,true,true));
    ++M.Posters;
    M.PosterDunker=M.Owner;
    M.Restart(1,false,true);
    TestTrue(TEXT("Lock and basket in one tick"),SkippedContact.Update(M,true,true) && SkippedContact.Poster);
    TestFalse(TEXT("Same-tick poster still checks its first sightline"),SkippedContact.HoldSlamPose);
    // Both directions, with no help, a helper on the rim, then a retreat.
    // Include direct catches and an authored lob that can still be intercepted.
    for (int Side:{0,1})
    for (int Kind=0;Kind<3;++Kind)
    {
        FMatch Game;
        Game.Start(Side,119,nullptr,180,false,TEXT("Solstice"),3);
        const int I=Game.First(Side);
        Game.Gain(I);
        const V2 Rim=Game.Rim(Side);
        Game.A[I].P=Rim-V2(Side ? -3.4 : 3.4,0);
        Game.A[I].Finish=Kind==0 ? EFinish::Auto : EFinish::Power;
        if (Kind==1) { Game.Oop=true; Game.Passer=I+1; }
        const int Take=Kind==2 ? PowerDunks::TrackFor("Dunk_B",3.4) : 0;
        Game.Launch(I,false,Take);
        if (Kind==2)
        {
            Game.Alley.Index=Take;
            Game.AlleyCaught=false;
        }
        if (!TestTrue(TEXT("Committed normal or lob fixture"),Game.Phase==EPlay::Dunk &&
            Game.OopFinish==(Kind==1) && Game.Alley.Valid()==(Kind==2))) return false;
        ClearLane(Game);
        FDunkHighlight Empty,Guarded,LocalDefense;
        TestFalse(TEXT("Open normal or lob stays in gameplay view"),Empty.Update(Game,true,false));
        Game.A[Game.First(1-Side)].P=Rim+V2(0,2.6);
        TestFalse(TEXT("Local defender keeps block input"),LocalDefense.Update(Game,true,true));
        if (Kind==2)
        {
            TestFalse(TEXT("Wait for successful lob catch"),Guarded.Update(Game,true,false));
            Game.AlleyCaught=true;
            Game.Elapsed=Game.DunkTrack()->Apex;
            ClearLane(Game);
            TestFalse(TEXT("Open lob stays wide on catch"),Empty.Update(Game,true,false));
        }
        TestTrue(TEXT("Defended normal or caught lob"),Guarded.Update(Game,true,false) && !Guarded.Poster);
        ClearLane(Game);
        Game.Ball=Rim;
        Game.Z=Game.T.RimHeight;
        Game.Basket();
        TestTrue(TEXT("Local defense sees the confirmed make"),LocalDefense.Update(Game,true,false));
        for (int Frame=0;Frame<90;++Frame)
        {
            if (!TestTrue(TEXT("Hold non-poster until grounded"),Guarded.Update(Game,true,false) &&
                Guarded.HoldSlamPose && Guarded.Weight==1)) return false;
            if (Game.A[I].Landing<=0) break;
            Game.Step(1.f/60,{});
        }
        TestTrue(TEXT("Scorer touched down"),Game.A[I].Landing<=0);
    }
    // Run the real score, landing, pickup and inbound for every power clip
    // and authored track, with and without a confirmed poster.
    constexpr float Dt=1.f/60;
    for (int K=0;K<PowerDunks::Count || PowerDunks::Timing(K);++K)
    for (bool Paired:{false,true})
    {
        FMatch Game;
        Game.Start(0,119,nullptr,180,false,TEXT("Solstice"),3);
        Game.Gain(0);
        auto& Scorer=Game.A[0];
        const auto* Track=PowerDunks::Timing(K);
        // The root alignment distance for C and G is beyond the 3v3 arc.
        // Use a legal takeoff in the clip band, independent of root alignment.
        Scorer.P=Game.Rim(0)-V2(Track ? Track->NearM : 3.4,0);
        Scorer.Finish=EFinish::Power;
        Game.Launch(0,false,K);
        if (!TestTrue(TEXT("Legal trio takeoff"),Game.Phase==EPlay::Dunk && Game.DunkIndex==K)) return false;
        ClearLane(Game);
        Game.Elapsed=Game.Duration-Dt;
        if (!Paired) Game.A[Game.First(1)].P=Game.Rim(0)+V2(0,2.5);
        if (Paired)
        {
            Game.PosterLocked=true;
            Game.PosterDefender=Game.First(1);
            Game.PosterDunker=0;
            ++Game.Posters;
        }
        FCourtCamera View;
        View.TeamSize=3;
        View.Advance(Game,0);
        auto& Close=View.Highlight;
        Close.PowerChance=0;
        Close.Yaw=Paired ? 54 : -54;
        const FString Take=PowerDunks::ClipName(K).ToString()+(Paired ? TEXT(" poster") : TEXT(" power"));
        if (!TestTrue(Take+TEXT(" selected"),Close.Update(Game,true,Paired) && Close.Poster==Paired)) return false;
        Game.Ball=Game.Rim(0);
        Game.Z=Game.T.RimHeight;
        Game.Basket();
        if (!TestTrue(Take+TEXT(" starts descent"),Scorer.Landing>0 && Game.Owner!=0)) return false;
        // Start at the ball so even the longest hang has to accommodate
        // the earliest legal pickup. The lens must never delay the pass.
        Game.A[Game.Owner].P=Game.Ball;
        bool Grounded=false, Restored=false;
        int EasingFrames=0;
        double Previous=1;
        for (int Frame=0;Frame<120;++Frame)
        {
            View.Advance(Game,Dt);
            const bool Active=Close.Update(Game,true,Paired);
            if (!Grounded)
            {
                if (!TestTrue(Take+TEXT(" full close-up through touchdown"),
                    Active && Close.HoldSlamPose && Close.Weight==1)) return false;
                Grounded=Scorer.Landing<=0;
            }
            else if (Active)
            {
                if (!TestTrue(Take+TEXT(" continuous return after landing"),
                    Close.HoldSlamPose && Close.Weight>0 && Close.Weight<Previous)) return false;
                ++EasingFrames;
            }
            else if (Game.Elapsed<Game.PickupS) Restored=true;
            Previous=Close.Weight;
            if (Game.Elapsed>=Game.PickupS) break;
            Game.Step(Dt,{});
        }
        if (!TestTrue(Take+TEXT(" eases before release"),
            Grounded && Restored && EasingFrames>=2 && !Close.Visible && Game.Elapsed>=Game.PickupS &&
            Close.TouchdownAge<0 && View.TurnDelta*Close.Yaw>0)) return false;
    }
    return true;
}
#endif

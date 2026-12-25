#include "ActionBanner.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Match.h"
#include "CompactHUD.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComicHoldTest,"T3.HUD.ComicHold",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FComicHoldTest::RunTest(const FString&)
{
    for (const auto Kind:{EActionBanner::Tipped,EActionBanner::Stolen,EActionBanner::Rejected})
    {
        FMatch Game;
        Game.Start(0,404,nullptr,180,false,FString(),3);
        Game.Gain(0);
        FActionBannerQueue Q;
        FCompactHUD::FScreenBubble Bubble;
        FActionBanner Event{Kind,3,0,9};
        Q.EndStep({},Event,Game.Id,9,20);
        Bubble.Show(0,20);
        float LastAlpha=1;
        for (int Frame=0;Frame<=120;++Frame)
        {
            const float Now=20+Frame/60.f;
            const auto Prior=Event;
            if (Frame==5) { Event.Started+=.01f; Bubble.Show(0,Now); }
            if (Frame==16) { Game.Gain(3); ++Game.Id; Event={}; }
            // Frozen sim, then a clock jump. Only HUD time determines exposure.
            const float Live=Frame<16 ? 9 : 12;
            Q.EndStep(Prior,Event,Game.Id,Live,Now);
            Q.Advance(Live,1.53f,Now);
            const float Alpha=Q.StopAlpha(Now);
            TestEqual(TEXT("Moving ball cannot switch docks"),Q.Dock(Frame%2 ? .1f : .9f,Frame%3!=0),.5f);
            TestTrue(TEXT("Solid hold then monotone fade"),Alpha==Bubble.Opacity(Now) &&
                (Frame<=111 ? FMath::IsNearlyEqual(Alpha,1.f) : Alpha<=LastAlpha) &&
                (Frame<120 ? Alpha>0 && Q.Active.Kind==Kind : !Alpha && Q.Active.Kind==EActionBanner::None));
            TestTrue(TEXT("No repeat pop"),Q.StopAt==20 && Bubble.Start==20);
            LastAlpha=Alpha;
        }
        Q.EndStep({},FActionBanner{Kind,3,0,13},Game.Id,13,22);
        Q.EndStep({},FActionBanner{EActionBanner::Stolen,4,-1,13},Game.Id,13,22.05f);
        TestTrue(TEXT("New defender replaces immediately"),Q.Active.Hero==4 && Q.StopAt==22.05f &&
            Q.StopAlpha(22.05f)==1 && Q.Pending.Kind==EActionBanner::None);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDefensiveComicsTest,"T3.HUD.DefensiveComics",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDefensiveComicsTest::RunTest(const FString&)
{
    FMatch Game;
    Game.Start(0,404,nullptr,180,false,FString(),3);
    Game.Gain(0);
    FActionBannerQueue Calls;
    const int D=Game.First(1);
    Game.Event(TEXT("POKE"),D);
    TestTrue(TEXT("An attempted reach alone does not score a steal"),Game.Action.Kind==EActionBanner::None);
    for (const TCHAR* Event:{TEXT("BLOCK!"),TEXT("PASS TIP"),TEXT("INTERCEPT"),TEXT("STEAL"),TEXT("RUSH STEAL"),TEXT("SWIPE")})
    {
        const auto Before=Game.Action;
        Game.Live+=.25f;
        const bool Block=FCString::Strcmp(Event,TEXT("BLOCK!"))==0;
        const bool Tip=FCString::Strcmp(Event,TEXT("PASS TIP"))==0;
        if (Block) Game.Action.Block(D,0,Game.Live);
        Game.Event(Event,D);
        Calls.EndStep(Before,Game.Action,Game.Id,Game.Live,Game.Live);
        const auto Expected=Block ? EActionBanner::Rejected : Tip ? EActionBanner::Tipped : EActionBanner::Stolen;
        TestTrue(Event,Calls.Active.Kind==Expected && Calls.Active.Hero==D &&
            Calls.Active.Started==Game.Live && Calls.Pending.Kind==EActionBanner::None);
        auto Single=Calls;
        Single.Advance(Game.Live+1.9f,1.53f,Game.Live+1.9f);
        TestTrue(TEXT("Readable hold and exit"),Single.Active.Kind==Expected);
        Single.Advance(Game.Live+2.f,1.53f,Game.Live+2.f);
        Single.EndStep(Game.Action,Game.Action,Game.Id,Game.Live+2.1f,Game.Live+2.1f);
        TestTrue(TEXT("No replay or lingering alert"),Single.Active.Kind==EActionBanner::None);
        FActionBannerQueue Special;
        Special.ResolvedAthlete=D;
        Special.EndStep(Before,Game.Action,Game.Id,Game.Live);
        TestTrue(TEXT("Only the payoff"),Special.Active.Kind==EActionBanner::Ultimate &&
            Special.Pending.Kind==EActionBanner::None && Special.Tail.Kind==EActionBanner::None);
    }
    TestEqual(TEXT("Tips do not count as steals"),int(Game.BoxScore[D].Steals),4);
    for (const TCHAR* Word:{TEXT("Rejected"),TEXT("Tipped"),TEXT("Stolen")})
        TestNotNull(Word,LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Hoops/Banners/%s.%s"),Word,Word)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FActionBannerTest,"T3.HUD.ActionBanners",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FActionBannerTest::RunTest(const FString&)
{
    FActionBannerQueue Screen;
    Screen.Receive({EActionBanner::LaidOut,1,4,2.f},7);
    TestTrue(TEXT("Hard screen credits the screener and names the defender"),
        Screen.Active.Kind==EActionBanner::LaidOut && Screen.Active.Hero==1 && Screen.Active.Other==4);
    FActionBanner Call;
    Call.Basket(0,2,false,false,1);
    TestTrue(TEXT("No banner for a regular two"),Call.Kind==EActionBanner::None);
    Call.Basket(1,2,true,false,2);
    TestTrue(TEXT("Dunk"),Call.Kind==EActionBanner::Slam && Call.Hero==1 && Call.Other==-1);
    Call.Poster(1,2,3);
    Call.Basket(1,2,true,true,3.5f);
    TestTrue(TEXT("Poster wins and the score does not restart it"),
        Call.Kind==EActionBanner::Poster && Call.Hero==1 && Call.Other==2 && Call.Started==3);
    Call.Block(3,0,4);
    TestTrue(TEXT("Block replaces poster with blocker on shooter"),
        Call.Kind==EActionBanner::Rejected && Call.Hero==3 && Call.Other==0);
    Call.Basket(2,3,false,false,5);
    TestTrue(TEXT("Made three clears previous opponent"),
        Call.Kind==EActionBanner::Three && Call.Hero==2 && Call.Other==-1);
    for (const auto Kind : {EActionBanner::Poster,EActionBanner::Slam,EActionBanner::Three})
    {
        FActionBannerQueue Queue;
        Queue.Ankle(2,0,7,10);
        Queue.Receive({Kind,3,Kind==EActionBanner::Poster ? 1 : -1,10.4f},7);
        Queue.Advance(11.52f,1.53f);
        TestTrue(TEXT("Handler and defender survive later score"),Queue.Active.Kind==EActionBanner::Ankles &&
                 Queue.Active.Hero==2 && Queue.Active.Other==0);
        Queue.Advance(11.54f,1.53f);
        TestTrue(TEXT("Score starts fresh after punch-out"),Queue.Active.Kind==Kind &&
                 Queue.Active.Hero==3 && Queue.Active.Started==11.54f && Queue.Pending.Kind==EActionBanner::None);
        Queue.Advance(11.56f,1.53f);
        TestEqual(TEXT("No repeated entrance"),Queue.Active.Started,11.54f);
    }
    FActionBannerQueue Queue;
    Queue.Ankle(0,3,9,5);
    Queue.Receive({EActionBanner::Slam,0,-1,5.2f},9);
    Queue.Receive({EActionBanner::Poster,0,3,5.3f},9);
    Queue.Receive({EActionBanner::Slam,0,-1,5.4f},9);
    Queue.Advance(7,1.53f);
    TestTrue(TEXT("Queued poster wins"),Queue.Active.Kind==EActionBanner::Poster && Queue.Active.Other==3);
    Queue.Ankle(0,2,10,8);
    Queue.Receive({EActionBanner::Three,2,-1,8.3f},11);
    TestTrue(TEXT("A new possession replaces immediately"),Queue.Active.Kind==EActionBanner::Three);
    Queue.Ankle(1,3,12,10);
    Queue.Receive({EActionBanner::Rejected,3,1,10.4f},12);
    TestTrue(TEXT("Block keeps normal priority"),Queue.Active.Kind==EActionBanner::Rejected);
    Queue.Ankle(1,3,13,11);
    Queue.Advance(14,2.33f);
    TestTrue(TEXT("Unfollowed ankle expires"),Queue.Active.Kind==EActionBanner::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateBannerTest,"T3.HUD.UltimateBanners",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FUltimateBannerTest::RunTest(const FString&)
{
    const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Hero roster"),Roster)) return false;
    for (FName Id : Roster->GetRowNames())
    {
        if (Roster->FindRow<FAthleteRow>(Id,TEXT("Banner"))->UltimateName.IsEmpty()) continue;
        FString Headline;
        TestTrue(Id.ToString()+TEXT(" has a headline"),
            GConfig->GetString(TEXT("UltimateBanners"),*Id.ToString(),Headline,GGameIni) && !Headline.IsEmpty());
        TestNotNull(Id.ToString()+TEXT(" has baked artwork"),
            LoadObject<UTexture2D>(nullptr,*FActionBanner::UltimateTexture(Id)));
    }
    for (const auto Kind : {EActionBanner::Poster,EActionBanner::Slam,EActionBanner::Three,
                            EActionBanner::Rejected,EActionBanner::None})
    {
        FActionBannerQueue Queue;
        const FActionBanner Ordinary{Kind,1,-1,4};
        Queue.EndStep({}, {},8,3);
        TestTrue(TEXT("No payoff on activation or cancellation"),Queue.Active.Kind==EActionBanner::None);
        Queue.ResolvedAthlete=0;
        Queue.EndStep({},Ordinary,8,4);
        TestTrue(TEXT("Payoff credits caller even when partner finishes or no normal banner fires"),
                 Queue.Active.Kind==EActionBanner::Ultimate && Queue.Active.Hero==0 &&
                 Queue.Pending.Kind==EActionBanner::None);
        Queue.EndStep(Ordinary,Ordinary,9,5);
        TestEqual(TEXT("No restart after inbound"),Queue.Active.Started,4.f);
        Queue.EndStep(Ordinary,{EActionBanner::Three,2,-1,6},9,6);
        TestTrue(TEXT("Next play is independent"),Queue.Active.Kind==EActionBanner::Three);
    }
    // Exercise the real resolution producers. The caller of Spotlight is not
    // the dunker. A counter credits only the defender, never the original call.
    const FName Lineup[]={"ishani_menon","dani_reyes","mina_takahashi","amara_okafor"};
    for (const bool Counter : {false,true})
    {
        FMatch Match;
        Match.Start(-1,119,Lineup,90);
        Match.Gain(0);
        Match.Live=2;
        FActionBannerQueue Queue;
        int Signals=0;
        Match.OnUltimateResolved.AddLambda([&](int32 Athlete){
            Queue.ResolvedAthlete=Athlete;
            ++Signals;
        });
        const int Possession=Match.Id;
        const auto Before=Match.Action;
        Match.Caller=0;
        Match.ReleaseUltimate();
        TestEqual(TEXT("No banner on launch"),Signals,0);
        TestEqual(TEXT("Partner receives lob"),Match.Owner,1);
        if (Counter) Match.ResolveStop(2);
        else Match.Basket();
        Queue.EndStep(Before,Match.Action,Possession,Match.Live);
        TestEqual(TEXT("Exactly one payoff"),Signals,1);
        TestTrue(TEXT("Only winning athlete gets the call"),Queue.Active.Kind==EActionBanner::Ultimate &&
                 Queue.Active.Hero==(Counter ? 2 : 0) && Queue.Pending.Kind==EActionBanner::None);
    }

    FActionBannerQueue Tala;
    Tala.Ankle(2,0,7,10);
    Tala.ResolvedAthlete=2;
    Tala.EndStep({}, {EActionBanner::Slam,2,-1,11},7,11);
    Tala.Advance(11.52f,1.53f);
    TestTrue(TEXT("Lights Out waits for punch-out"),Tala.Active.Kind==EActionBanner::Ankles &&
             Tala.Pending.Kind==EActionBanner::Ultimate);
    Tala.Advance(11.54f,1.53f);
    TestTrue(TEXT("Only the Ultimate follows"),Tala.Active.Kind==EActionBanner::Ultimate &&
             Tala.Active.Hero==2 && Tala.Active.Started==11.54f && Tala.Pending.Kind==EActionBanner::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHornBannerTest,"T3.HUD.BuzzerBeater",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FHornBannerTest::RunTest(const FString&)
{
    TestNotNull(TEXT("Horn artwork"),LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/Hoops/Banners/BuzzerBeater.BuzzerBeater")));
    FString Tag;
    TestTrue(TEXT("Horn tag from data"),GConfig->GetString(TEXT("ActionBanners"),TEXT("BuzzerTag"),Tag,GGameIni) && !Tag.IsEmpty());
    for (auto Kind : {EActionBanner::Slam,EActionBanner::Three,EActionBanner::None})
    {
        FActionBannerQueue Q;
        Q.HornShooter=3;
        Q.EndStep({},{Kind,3,-1,60},8,60);
        TestTrue(TEXT("Shooter replaces regular call including a plain two"),
            Q.Active.Kind==EActionBanner::Buzzer && Q.Active.Hero==3 && Q.Pending.Kind==EActionBanner::None);
        Q.Advance(62.12f,1.53f);
        TestTrue(TEXT("Results wait through the 1.8 second hold and exit"),Q.HasBuzzer());
        Q.Advance(62.14f,1.53f);
        TestFalse(TEXT("Results released"),Q.HasBuzzer());
    }
    for (bool Ankle : {false,true})
    {
        FActionBannerQueue Q;
        if (Ankle) Q.Ankle(0,2,8,59);
        Q.ResolvedAthlete=0;
        Q.HornShooter=1;
        Q.EndStep({},{EActionBanner::Slam,1,-1,60},8,60);
        if (Ankle)
        {
            TestTrue(TEXT("Protect earlier ankle breaker"),Q.Active.Kind==EActionBanner::Ankles && Q.HasBuzzer());
            Q.Advance(60.54f,1.53f);
        }
        TestTrue(TEXT("Caller first"),Q.Active.Kind==EActionBanner::Ultimate && Q.Active.Hero==0 && Q.HasBuzzer());
        const float Next=Q.Active.Started+1.54f;
        Q.Advance(Next,1.53f);
        TestTrue(TEXT("Finisher next with fresh entrance"),
            Q.Active.Kind==EActionBanner::Buzzer && Q.Active.Hero==1 && Q.Active.Started==Next);
        Q.Advance(Next+2.14f,1.53f);
        TestFalse(TEXT("No duplicate"),Q.HasBuzzer());
    }
    return true;
}
#endif

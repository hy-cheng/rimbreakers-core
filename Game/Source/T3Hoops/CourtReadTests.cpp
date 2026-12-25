#include "CardState.h"
#include "CourtRead.h"
#include "CompactHUD.h"
#include "PlayerRing.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoticeAllowListTest,"T3.HUD.NoticeAllowList",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNoticeAllowListTest::RunTest(const FString&)
{
    auto Label=[](const TCHAR* Event){return FCourtRead::Notice(Event,TEXT("NO FLY ZONE"),false);};
    for (const TCHAR* Event:{TEXT("BUCKET"),TEXT("SLAM"),TEXT("SPLASH"),TEXT("POSTER"),
        TEXT("BLOCK!"),TEXT("STEAL"),TEXT("LAID OUT!"),TEXT("ANKLE BREAK"),TEXT("ALLEY-OOP"),
        TEXT("HALFTIME"),TEXT("FINAL"),TEXT("OVERTIME"),TEXT("BUCKET  +2"),TEXT("SLAM  +2"),TEXT("SPLASH  +3")})
        TestEqual(Event,Label(Event),FString(Event));
    TestEqual(TEXT("Named Ultimate"),Label(TEXT("ULTIMATE")),FString(TEXT("NO FLY ZONE")));
    TestTrue(TEXT("Lob launch is not a score"),Label(TEXT("OOP")).IsEmpty());
    TestTrue(TEXT("Alley comic owns the score"),FCourtRead::Notice(TEXT("ALLEY-OOP"),{},true).IsEmpty());
    TestTrue(TEXT("No duplicate score strip"),FCourtRead::Notice(TEXT("SLAM  +2"),{},true).IsEmpty());
    for (const TCHAR* Event:{TEXT("TIPOFF"),TEXT("REBOUND"),TEXT("TAKEOFF"),TEXT("SCOOP"),
        TEXT("RECOVERY"),TEXT("REACH MISSED"),TEXT("CHEST"),TEXT("BOUNCE"),TEXT("LOB"),
        TEXT("OUT OF BOUNDS"),TEXT("THIRD RAIL!"),TEXT("INTERCEPT"),TEXT("SHOT CLOCK"),
        TEXT("SKILL"),TEXT("AFTERBURN"),TEXT("FUTURE LABEL"),TEXT("STEAL ATTEMPT"),TEXT("NOT A STEAL")})
        TestTrue(Event,Label(Event).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSwitchNameTest,"T3.HUD.SwitchNames",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSwitchNameTest::RunTest(const FString&)
{
    FPlayerRingTheme Theme;
    Theme.Load(TEXT("Solstice"));
    FCompactHUD Display;
    auto& P1=Display.Names[1];
    auto& P2=Display.Names[2];
    TestTrue(TEXT("Initial selection is silent"),!P1.Read(0,0,Theme) && !P2.Read(3,0,Theme));
    TestTrue(TEXT("Only switches start names"),P1.Read(1,1,Theme)==1 && !P2.Read(3,1,Theme));
    TestTrue(TEXT("Rapid switch replaces one slot without clearing another human"),
        P2.Read(4,1.1f,Theme)==1 && P1.Read(2,1.2f,Theme)==1 && P1.Athlete==2 && P2.Athlete==4);
    const float Fade=P1.Read(2,2.6f,Theme);
    TestTrue(TEXT("Fade ends at 1.5 seconds without restarting"),Fade>0 && Fade<1 &&
        !P1.Read(2,2.7f,Theme) && !P1.Read(2,3,Theme));
    TestTrue(TEXT("Disconnect clears, reconnect does not count as a switch"),
        !P2.Read(INDEX_NONE,1.3f,Theme) && !P2.Read(5,1.4f,Theme));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtReadTest,"T3.HUD.CourtRead",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCourtReadTest::RunTest(const FString&)
{
    FPlayerRingTheme Theme;
    Theme.Load(TEXT("Solstice"));
    TestTrue(TEXT("Fixed warm home and cool away"),Theme.TeamPalette(0).R>Theme.TeamPalette(0).B &&
        Theme.TeamPalette(1).B>Theme.TeamPalette(1).R);
    for (const TCHAR* Venue:{TEXT("StreetCourt"),TEXT("SakuraTemple"),TEXT("Solstice")})
    {
        Theme.Load(Venue);
        const auto Floor=FPlayerRingTheme::ESurface::Court;
        TestTrue(Venue,Theme.TeamPalette(0)==FColor(255,145,77) && Theme.TeamPalette(1)==FColor(87,183,255));
        TestTrue(TEXT("Quieter floor hues"),Theme.TeamPalette(0,Floor).R<Theme.TeamPalette(0).R &&
            Theme.TeamPalette(1,Floor).B<Theme.TeamPalette(1).B);
        TestTrue(TEXT("Circle and diamond remain distinct in monochrome"),
            Theme.SideSegments(0)>12 && Theme.SideSegments(1)==4);
        TestTrue(TEXT("Amber and empty are shared"),Theme.TurboInk(.12f)==FColor(246,168,55) &&
            Theme.TurboInk(0)==Theme.Empty);
        TestTrue(TEXT("Readable translucent rings and stronger control"),Theme.Alpha>=.55f && Theme.Alpha<=.60f &&
            Theme.Stroke>=22 && Theme.LocalAlpha>Theme.Alpha && Theme.LocalAlpha<1 && Theme.LocalStroke>Theme.Stroke);
        TestTrue(TEXT("Turbo stays inside the controlled stroke"),Theme.TurboRadius+Theme.TurboStroke/2<85-Theme.LocalStroke/2);
    }
    FPlayerRing Dial;
    auto& FX=Dial.Motion;
    FX.Read(Theme,1,false,0);
    TestTrue(TEXT("Idle full lime"),Theme.TurboInk(1)==Theme.Lime && FX.Shimmer==0 &&
        FX.Alpha>=.75f && FX.Alpha<=.85f);
    FX.Read(Theme,1,true,.1f);
    TestTrue(TEXT("Sprint shimmers"),FX.Shimmer>0);
    FX.Read(Theme,.12f,false,1);
    TestTrue(TEXT("Spend shimmers and only below threshold is amber"),FX.Shimmer>0 &&
        Theme.TurboInk(.12f)==Theme.Amber && Theme.TurboInk(Theme.TurboLow)==Theme.Lime);
    FX.Read(Theme,0,false,2);
    FX.Read(Theme,0,false,2+Theme.EmptySeconds*.5f);
    TestTrue(TEXT("Single gentle empty crest"),Theme.TurboInk(0)==Theme.Empty && FX.Shimmer==0 &&
        FX.Alpha>Theme.EmptyAlpha && FX.Alpha<Theme.TurboAlpha);
    FX.Read(Theme,0,false,2+Theme.EmptySeconds*2);
    TestTrue(TEXT("Holding empty stays calm"),FMath::IsNearlyEqual(FX.Alpha,Theme.EmptyAlpha) && FX.EmptyAt==2);
    FX.Read(Theme,.6f,false,6);
    TestTrue(TEXT("Refill does not shimmer"),FX.Shimmer==0 && FX.Alpha==Theme.TurboAlpha);
    FX.Read(Theme,0,false,7);
    TestEqual(TEXT("A second depletion re-arms the cue"),FX.EmptyAt,7.f);
    for (int Size:{2,3})
    {
        FMatch M;
        M.Start(-1,119,nullptr,180,false,FString(),Size);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=1;
        FCourtRead Read;
        Read.Started(0,Size,M.Id,M.Live);
        TestTrue(TEXT("Containment belongs to this carry"),Read.Recent(M));
        Read.Ended(0,Size,M.Live);
        M.Live+=.23f;
        TestFalse(TEXT("Ended call clears"),Read.Recent(M));
        Read.Started(0,Size,M.Id,M.Live);
        ++M.Id;
        TestFalse(TEXT("No old call on next possession"),Read.Recent(M));

        for (bool Super:{false,true})
        {
            const int I=M.PlayerCount()-1;
            FCardState::FTrack Track;
            Track.Read(M,I,Super);
            TestEqual(TEXT("Full team allocation"),Track.TeamLeft,M.TeamUsesLeft(I,Super));
            TestEqual(TEXT("Initial balance"),Track.Amount,M.Charge(I,Super));
            TestEqual(TEXT("Cost from the active track"),Track.Cost,M.ChargeCost(I,Super));
            if (Super)
            {
                TestTrue(TEXT("No finite Ultimate pips"),Track.Limit==0 && Track.Left==MAX_int32);
                continue;
            }
            M.Economy.Uses[M.First(1)][Super]=Track.Limit;
            Track.Read(M,I,Super);
            TestTrue(TEXT("Exhausted team has no pips or invitation"),
                !Track.TeamLeft && !Track.Left && !Track.Affordable && !Track.Fraction());
        }
        TArray<FBox2D> Slots;
        for (int I:M.Players())
        {
            const V2 At=FCourtRead::Edge({-80,520},{1600,900},345,55,Slots);
            TestTrue(TEXT("Edge badge stays in the gutter"),At.X==38 && At.Y>=345 && At.Y<=845);
            TestEqual(TEXT("Distinct slots for coincident projections"),Slots.Num(),I+1);
        }
    }
    return true;
}
#endif

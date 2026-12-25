#include "CourtControls.h"
#include "ControlsGuide.h"
#include "TrioFront.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtGlyphTest,"T3.Controls.Glyphs",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCourtGlyphTest::RunTest(const FString&)
{
    for (const TCHAR* Name:{TEXT("DualShock 4"),TEXT("DualSense Wireless Controller"),TEXT("DualSense Edge"),
        TEXT("WinDualShock"),TEXT("PS4_Controller"),TEXT("PS5-Controller"),
        TEXT("HID\\VID_054C&PID_05C4"),TEXT("vid_054c&pid_09cc"),TEXT("VID&0002054C_PID&0CE6"),TEXT("VID_054C&PID_0DF2")})
    {
        const auto PS=FCourtGlyphs::Identify(true,Name);
        TestTrue(Name,PS.IsSony());
        TestEqual(TEXT("Menu buttons"),PS.Prompt(TEXT("{A} {B} {X} {Y} BACK")),FString(TEXT("\u2715 \u25CB \u25A1 \u25B3 BACK")));
        TestEqual(TEXT("Power hint"),PS.Power(),FString(TEXT("R1")));
        TestFalse(TEXT("Keyboard takes priority"),FCourtGlyphs::Identify(false,Name).IsPad());
    }
    for (const TCHAR* Name:{TEXT(""),TEXT("XInputController"),TEXT("Xbox"),TEXT("Wireless Controller"),
        TEXT("VID_054C&PID_0001"),TEXT("VID_0001&PID_0CE6")})
        TestTrue(Name,FCourtGlyphs::Identify(true,Name).Family==ECourtFamily::Xbox);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtGuideTest,"T3.Controls.GuideSwitch",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCourtGuideTest::RunTest(const FString&)
{
    const auto& Layout=FCourtBindings::Get(3);
    const auto Xbox=FCourtGlyphs::Identify(true,TEXT("XInputController"));
    const auto Sony=FCourtGlyphs::Identify(true,TEXT("DualSense"));
    const auto Keys=FCourtGlyphs::Identify(false,TEXT("DualSense"));
    for (auto G:{Xbox,Sony,Keys,Sony,Xbox})
    {
        const FString Labels=Layout.Pass.Label(G)+Layout.Pick.Label(G)+Layout.Shoot.Label(G)+Layout.Jump.Label(G)+
            Layout.Screen.Label(G)+Layout.Ultimate.Label(G)+Layout.Modifier.Label(G)+Layout.Turbo.Label(G)+
            Layout.Move.Label(G)+Layout.Dribble.Label(G)+Layout.Pause.Label(G);
        TestEqual(TEXT("Guide follows device"),Labels,FString(G.IsSony() ? TEXT("\u2715\u25CB\u25A1\u25B3R1L1L2R2L3R3OPTIONS") :
            G.IsPad() ? TEXT("ABXYRBLBLTRTLSRSSTART") : TEXT("EFSPACEQTRCTRLSHIFTWASDARROWSP / ESC")));
        TestEqual(TEXT("PlayStation heading"),G.GuideTitle().Contains(TEXT("PLAYSTATION")),G.IsSony());
        TestEqual(TEXT("Power follows device"),G.Power(),FString(G.IsSony() ? TEXT("R1") : G.IsPad() ? TEXT("RB") : TEXT("[R]")));
        TestEqual(TEXT("Ultimate follows device"),Layout.Ultimate.Label(G),FString(G.IsSony() ? TEXT("L1") : G.IsPad() ? TEXT("LB") : TEXT("R")));
        TestTrue(TEXT("Draft confirm follows guide"),FTrioFront::Layout(3).Help(G,true,false).Contains(
                G.IsSony() ? TEXT("\u2715   COURT") : G.IsPad() ? TEXT("A   COURT") : TEXT("ENTER   COURT")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioControlsGuideTest,"T3.Controls.TrioGuide",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioControlsGuideTest::RunTest(const FString&)
{
    const auto& Map=FCourtBindings::Get(3);
    SigMoves::FSlots Slots;
    Slots.X=SigMoves::EMove::Shot;
    const FCourtGlyphs Xbox{ECourtFamily::Xbox};
    const FControlsGuide Guide(Map,Xbox,Slots);
    auto Pairs=[](const FControlsGuide::FColumn& Rows)
    {
        FString Result;
        for (const auto& Row:Rows)
        {
            if (!Result.IsEmpty()) Result+=TEXT("|");
            Result+=Row.Button+TEXT("=")+Row.Action;
        }
        return Result;
    };
    TestEqual(TEXT("Offense pairs"),Pairs(Guide.Offense),
        FString(TEXT("LS=MOVE|A=PASS|X=SHOOT / DUNK|B=DRIBBLE MOVE|RT=TURBO|RB=CALL SCREEN|LB=ULTIMATE|LT + FACE=SIGNATURE MOVE")));
    TestEqual(TEXT("Defense pairs"),Pairs(Guide.Defense),
        FString(TEXT("LS=MOVE|A=SWITCH PLAYER|X=STEAL|Y=BLOCK / REBOUND|RT=TURBO|LT=LOCKDOWN|LB=ULTIMATE")));
    for (auto Family:{ECourtFamily::Xbox,ECourtFamily::PlayStation,ECourtFamily::Keyboard})
    {
        const FCourtGlyphs Device{Family};
        const FControlsGuide Page(Map,Device,Slots);
        const FString All=Pairs(Page.Offense)+TEXT("|")+Pairs(Page.Defense)+TEXT("|")+Page.Pause.Button+TEXT("=")+Page.Pause.Action;
        for (const TCHAR* Hidden:{TEXT("RS="),TEXT("R3="),TEXT("ARROWS="),TEXT("POST"),TEXT("COSTS TURBO"),
            TEXT("AIMS THE PASS"),TEXT("UNUSED"),TEXT("SKILL"),TEXT("POWER")})
            TestFalse(Hidden,All.Contains(Hidden));
        TestEqual(TEXT("Pause binding"),Page.Pause.Button,Map.Pause.Label(Device));
        TestEqual(TEXT("Pause action"),Page.Pause.Action,FString(TEXT("PAUSE")));
        if (!TestEqual(TEXT("Offense fits eight rows"),Page.Offense.Num(),8) ||
            !TestEqual(TEXT("Defense fits seven rows"),Page.Defense.Num(),7)) return false;
        TestEqual(TEXT("Signature input"),Page.Offense.Last().Button,
            FString(Device.IsSony() ? TEXT("L2 + FACE") : Device.IsPad() ? TEXT("LT + FACE") : TEXT("CTRL + SPACE")));
        TestEqual(TEXT("Screen"),Page.Offense[5].Button,Map.Screen.Label(Device));
        TestEqual(TEXT("Defense Ultimate"),Page.Defense.Last().Button,Map.Ultimate.Label(Device));
        const FControlsGuide Empty(Map,Device,{});
        TestEqual(TEXT("No equipped move"),Empty.Offense.Num(),7);
    }
    auto Rebound=Map;
    Swap(Rebound.Screen.Pad,Rebound.Ultimate.Pad);
    Rebound.Modifier.Pad=FKey();
    const FControlsGuide Changed(Rebound,Xbox,Slots);
    TestEqual(TEXT("No unbound signature"),Changed.Offense.Num(),7);
    TestTrue(TEXT("Remapped shoulders"),Pairs(Changed.Offense).EndsWith(TEXT("LB=CALL SCREEN|RB=ULTIMATE")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioAdvancedGuideTest,"T3.Controls.AdvancedGuide",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTrioAdvancedGuideTest::RunTest(const FString&)
{
    FControlsPager Page;
    TestFalse(TEXT("Opens on Controls"),Page.Advanced);
    auto Press=[&](FKey Key){ Page.Direct([&](const FKey& K){return K==Key;}); };
    for (bool Pad:{false,true})
    {
        Press(Pad ? EKeys::Gamepad_DPad_Right : EKeys::Right);
        TestTrue(TEXT("Right opens Advanced"),Page.Advanced);
        Press(Pad ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Enter);
        TestTrue(TEXT("Confirm keeps page"),Page.Advanced);
        Press(Pad ? EKeys::Gamepad_DPad_Left : EKeys::Left);
        TestFalse(TEXT("Left returns to Controls"),Page.Advanced);
    }
    Page.Navigate(-1);
    Page.Navigate(0);
    TestTrue(TEXT("Lobby wraps once and holds"),Page.Advanced);
    Page.Navigate(1);
    TestFalse(TEXT("Lobby wraps back"),Page.Advanced);

    const auto& Map=FCourtBindings::Get(3);
    for (auto Family:{ECourtFamily::Xbox,ECourtFamily::PlayStation,ECourtFamily::Keyboard})
    {
        const FCourtGlyphs G{Family};
        const auto Tips=FControlsGuide::AdvancedTips(Map,G);
        const TCHAR* Titles[]={TEXT("ALLEY-OOP"),TEXT("POST OFFENSE"),TEXT("SIGNATURE MOVES"),
            TEXT("PUMP FAKE"),TEXT("PICK & ROLL"),TEXT("SHOT TIMING"),TEXT("POSTER DUNKS")};
        if (!TestEqual(TEXT("All mechanics"),Tips.Num(),int(UE_ARRAY_COUNT(Titles)))) return false;
        for (int I=0;I<Tips.Num();++I)
        {
            const auto& Line=Tips[I].Sentence;
            TestEqual(TEXT("Mechanic"),Tips[I].Title,FString(Titles[I]));
            TestTrue(Titles[I],Line.Len()<=96 && Line.EndsWith(TEXT(".")) &&
                Line.Find(TEXT("."))==Line.Len()-1 && !Line.Contains(TEXT("\n")) && !Line.Contains(TEXT("COST")));
        }
        const FString Shot=Map.Shoot.Label(G),Pass=Map.Pass.Label(G);
        TestEqual(TEXT("Lob binding"),Map.AlleyLabel(G),
            FString(G.IsSony() ? TEXT("R1 + \u2715") : G.IsPad() ? TEXT("RB + A") : TEXT("SHIFT + E")));
        TestTrue(TEXT("Lob"),Tips[0].Sentence.StartsWith(TEXT("Press ")+Map.AlleyLabel(G)));
        TestTrue(TEXT("Post"),Tips[1].Sentence.StartsWith(TEXT("Hold ")+Map.Jump.Label(G)) &&
            Tips[1].Sentence.Contains(Shot+TEXT(" to shoot or ")+Pass));
        TestTrue(TEXT("Signature"),Tips[2].Sentence.StartsWith(TEXT("Hold ")+Map.Modifier.Label(G)) &&
            Tips[2].Sentence.Contains(Pass+TEXT("/")+Shot+TEXT("/")+Map.Pick.Label(G)+TEXT("/")+Map.Jump.Label(G)));
        TestTrue(TEXT("Fake"),Tips[3].Sentence.StartsWith(TEXT("Tap ")+Shot));
        TestTrue(TEXT("Screen"),Tips[4].Sentence.StartsWith(TEXT("Press ")+Map.Screen.Label(G)));
        TestTrue(TEXT("Release"),Tips[5].Sentence.StartsWith(TEXT("Release ")+Shot));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLegacyCourtGuideTest,"T3.Controls.LegacyGuideSwitch",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FLegacyCourtGuideTest::RunTest(const FString&)
{
    for (auto Family:{ECourtFamily::Xbox,ECourtFamily::PlayStation,ECourtFamily::Keyboard})
    {
        const FCourtGlyphs G{Family};
        TestTrue(TEXT("Draft confirm follows guide"),FTrioFront::Layout(2).Help(G,true,false).Contains(
            G.IsSony() ? TEXT("\u2715   COURT") : G.IsPad() ? TEXT("A   COURT") : TEXT("ENTER   COURT")));
    }
    return true;
}
#endif

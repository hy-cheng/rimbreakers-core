#include "LoadingTips.h"
#include "HoopsData.h"
#include "CourtControls.h"
#include "CourtGlyphs.h"
#include "CourtGlyphDraw.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Styling/CoreStyle.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

FLoadingTips& FLoadingTips::For(UGameInstance* Session)
{
    // World travel replaces the HUD. The shuffle belongs to the game session.
    static TWeakObjectPtr<UGameInstance> Owner;
    static FLoadingTips Tips;
    if (Owner.Get()!=Session)
    {
        Owner=Session;
        Tips=FLoadingTips{};
    }
    return Tips;
}

void FLoadingTips::Next(int Count)
{
    TeamSize=Count;
    if (Deck.IsEmpty()) GConfig->GetArray(TEXT("LoadingTips"),TEXT("Tip"),Deck,GGameIni);
    if (Deck.IsEmpty()) return;
    int I=FMath::RandHelper(Deck.Num());
    if (Deck.Num()>1 && !DeckHeading.IsEmpty() && Deck[I].StartsWith(DeckHeading+TEXT("|")))
        I=(I+1)%Deck.Num();
    Deck[I].Split(TEXT("|"),&Heading,&Body);
    DeckHeading=Heading;
    if (TeamSize==3)
    {
        FString Override;
        if (GConfig->GetString(TEXT("TrioLoadingTips"),*Heading,Override,GGameIni))
            Override.Split(TEXT("|"),&Heading,&Body);
    }
    if (Body.Contains(TEXT("{")))
    {
        const auto* Roster=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
        if (Roster) Roster->ForeachRow<FAthleteRow>(TEXT("Loading tips"),[this](FName Id,const FAthleteRow& Hero)
        {
            Body.ReplaceInline(*(TEXT("{")+Id.ToString()+TEXT("}")),*HeroUI::DisplayName(Hero,false));
        });
    }
    Deck.RemoveAtSwap(I);
}

namespace
{
struct FTipWord
{
    FString Label;
    bool Button;
    float Width;
};
}

void FLoadingTips::Draw(UCanvas* Canvas,const FCourtGlyphs& Glyphs) const
{
    if (Body.IsEmpty()) return;
    const float Scale=Canvas->SizeX/1600.f;
    FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8.f,14.f*Scale));
    Font.FontObject=GEngine->GetLargeFont();
    const auto TipWhite=FLinearColor::FromSRGBColor(FColor(247,249,252));
    const auto TipGold=FLinearColor::FromSRGBColor(FColor(255,196,60));
    const auto Dark=FLinearColor::FromSRGBColor(FColor(11,17,28));
    TArray<FString> Words;
    Body.Replace(TEXT("`RT + A`"),TEXT("`ALLEY` + `A`")).Replace(TEXT("`LT + A`"),TEXT("`LT` + `A`")).Replace(TEXT("(`RS` flick)"),TEXT("`RS` flick"))
        .ParseIntoArrayWS(Words);
    TArray<FTipWord> Line;
    float Used=0;
    float Y=Canvas->SizeY*.69f;
    auto Flush=[&]()
    {
        float X=(Canvas->SizeX-Used)*.5f;
        for (const auto& Word:Line)
        {
            if (Word.Button)
            {
                FCanvasTileItem Keycap(FVector2D(X,Y-15*Scale),FVector2D(Word.Width,30*Scale),TipGold);
                Canvas->DrawItem(Keycap);
            }
            FCourtPromptItem Item(FVector2D(X+Word.Width*.5f,Y),FText::FromString(Word.Label),Font,Word.Button ? Dark : TipWhite);
            Item.bCentreX=Item.bCentreY=true;
            Item.Paint(Canvas);
            X+=Word.Width+7*Scale;
        }
        Y+=39*Scale;
        Line.Reset();
        Used=0;
    };
    for (FString& Word:Words)
    {
        const bool Button=Word.StartsWith(TEXT("`")) && Word.EndsWith(TEXT("`"));
        if (Button)
        {
            Word=Word.Mid(1,Word.Len()-2);
            FString Pair,Controller,Keyboard;
            const auto& Layout=FCourtBindings::Get(TeamSize);
            if (Word==TEXT("SCREEN")) Word=Layout.Screen.Label(Glyphs);
            else if (Word==TEXT("ULTIMATE")) Word=Layout.Ultimate.Label(Glyphs);
            else if (Word==TEXT("B")) Word=Layout.Pick.Label(Glyphs);
            else if (Word==TEXT("LT")) Word=Layout.Modifier.Label(Glyphs);
            else if (Word==TEXT("ALLEY")) Word=Layout.AlleyModifier().Label(Glyphs);
            else if (Word==TEXT("RT")) Word=Layout.Turbo.Label(Glyphs);
            else if (GConfig->GetString(TEXT("TipGlyphs"),*Word,Pair,GGameIni) && Pair.Split(TEXT("|"),&Controller,&Keyboard))
                Word=Glyphs.IsPad() ? Glyphs.Key(Controller) : Keyboard;
        }
        FCourtPromptItem Item(FVector2D::ZeroVector,FText::FromString(Word),Font,TipWhite);
        const float Width=Item.GetTextSize(1).X+(Button ? 18*Scale : 0);
        if (Used+Width>1100*Scale && !Line.IsEmpty()) Flush();
        Used+=Width+(Line.IsEmpty() ? 0 : 7*Scale);
        Line.Add(FTipWord{Word,Button,Width});
    }
    if (!Line.IsEmpty()) Flush();
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTipDeckTest,"T3.HUD.LoadingTips",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTipDeckTest::RunTest(const FString&)
{
    FLoadingTips Tips;
    TSet<FString> Seen;
    for (int I=0; I<30; ++I)
    {
        Tips.Next(3);
        Seen.Add(Tips.Heading);
        TestFalse(TEXT("Bumper prompts resolve by action"),Tips.Body.Contains(TEXT("`RB`")) || Tips.Body.Contains(TEXT("`LB`")));
        if (Tips.Heading==TEXT("CALL A SCREEN"))
            TestTrue(TEXT("Screen uses the live binding"),Tips.Body.Contains(TEXT("`SCREEN`")));
        if (Tips.Heading==TEXT("READY ON THE FRAME"))
            TestTrue(TEXT("Ultimate uses the live binding"),Tips.Body.Contains(TEXT("`ULTIMATE`")));
        TestFalse(TEXT("All tip hero names resolved"),Tips.Body.Contains(TEXT("{")));
        TestFalse(TEXT("Description present"),Tips.Body.IsEmpty());
    }
    TestTrue(TEXT("Screen replaces retired skill"),Seen.Contains(TEXT("CALL A SCREEN")));
    TestEqual(TEXT("Unique tips per shuffle"),Seen.Num(),30);
    const FString Last=Tips.Heading;
    Tips.Next(3);
    TestTrue(TEXT("New shuffle does not repeat the last tip"),Tips.Heading!=Last);
    return true;
}
#endif

#include "CircuitScreen.h"
#include "CourtGlyphs.h"
#include "CircuitData.h"
#include "FrontAudio.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Images/SImage.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

static UCircuitSession* CircuitSession(UObject* Context)
{
    return Context->GetWorld()->GetSubsystem<UCircuitSession>();
}

void UCircuitScreen::Open(UObject* Context)
{
    auto* Session=CircuitSession(Context);
    if(Session->Screen) return;
    if(!Session->Save)
    {
        Session->Save=UCircuitSave::Read();
        auto& SavedRun=Session->Save->Run;
        if(SavedRun.Page=="Playing" || SavedRun.Page=="Map")
        {
            SavedRun.Back=SavedRun.Page=="Playing"?"Scout":"Map";
            SavedRun.Page="Continue";
        }
    }
    auto* PC=UGameplayStatics::GetPlayerController(Context,0);
    auto* View=CreateWidget<UCircuitScreen>(PC,StaticClass());
    Session->Screen=View;
    View->Profile=Session->Save;
    auto& R=View->Profile->Run;
    if(R.Page=="Playing") R.Page="Scout";
    View->SetIsFocusable(true);
    View->AddToViewport(100);
    View->Refresh();
    PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(View->TakeWidget()));
    View->SetUserFocus(PC);
}

TSharedRef<SWidget> UCircuitScreen::RebuildWidget()
{
    const auto Gold=FLinearColor(1,.65f,.015f);
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
    .BorderBackgroundColor(FLinearColor(.004f,.009f,.024f)).Padding(32)
    [
        SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
        [
            SNew(SBox).WidthOverride(1240)
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(0,12)
                [ SAssignNew(HeadingText,STextBlock).ColorAndOpacity(Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold",36)) ]
                +SVerticalBox::Slot().AutoHeight().Padding(0,12)
                [ SAssignNew(DetailText,STextBlock).WrapTextAt(1220).ColorAndOpacity(FLinearColor(.55f,.78f,1)).Font(FCoreStyle::GetDefaultFontStyle("Regular",17)) ]
                +SVerticalBox::Slot().AutoHeight()
                [ SAssignNew(HeroStrip,SHorizontalBox) ]
                +SVerticalBox::Slot().AutoHeight().Padding(0,18)
                [ SAssignNew(ListText,STextBlock).WrapTextAt(1220).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Bold",19)) ]
                +SVerticalBox::Slot().AutoHeight().Padding(0,12)
                [ SNew(STextBlock).Text_Lambda([Owner=TWeakObjectPtr<APlayerController>(GetOwningPlayer())] {
                    return FText::FromString(FCourtGlyphs::ForDevice(0,Owner.Get()).Prompt(TEXT("UP / DOWN    Choose          ENTER / {A}    Confirm")));
                }).ColorAndOpacity(Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold",14)) ]
            ]
        ]
    ];
}

void UCircuitScreen::ReleaseSlateResources(bool Children)
{
    Super::ReleaseSlateResources(Children);
    HeadingText.Reset(); DetailText.Reset(); ListText.Reset(); HeroStrip.Reset();
}

void UCircuitScreen::Refresh()
{
    Choices.Build(*Profile);
    HeadingText->SetText(FText::FromString(Choices.Heading));
    DetailText->SetText(FText::FromString((SaveFailed?TEXT("SAVE FAILED   Confirm to retry\n"):TEXT(""))+Choices.Detail));
    FString Lines;
    int Count=Choices.Labels.Num();
    Selected=FMath::Clamp(Selected,0,FMath::Max(0,Count-1));
    int First=FMath::Clamp(Selected-2,0,FMath::Max(0,Count-6));
    // The Circuit uses text profiles. Keep a labelled badge beside each visible hero.
    HeroStrip->ClearChildren();
    const auto& Run=Profile->Run;
    TArray<FString> Ids;
    if (Run.Page=="Draft")
    {
        const int Start=Run.Roster.IsEmpty() ? 0 : 3;
        for (int I=Start;I<Start+3 && Run.Deal.IsValidIndex(I);++I) Ids.Add(Run.Deal[I]);
    }
    else if (Run.Page=="Collection")
    {
        // The first entry is the Hub action.
        for (int I=FMath::Max(First,1);I<FMath::Min(Count,First+6);++I)
            if (Profile->Owned.IsValidIndex(I-1)) Ids.Add(Profile->Owned[I-1]);
    }
    else if (Run.Page=="Tryout") Ids=Run.Offers;
    else if (Run.Page=="Scout" || Run.Page=="Continue" || Run.Page=="Loadout" || Run.Page=="Tier")
    {
        Ids=Run.Roster;
        if (Run.Page=="Scout") Ids.Append(Run.Current().Rivals);
    }
    for (const FString& Id:Ids)
    {
        const auto& Entry=Circuit::Row(Id);
        if (Entry.Get("group")!="athletes" || Entry.Athlete.RowName.IsNone()) continue;
        const auto& Hero=Entry.Live();
        if (!Hero.StarBadge) continue;
        auto Icon=MakeShared<FSlateBrush>();
        Icon->SetResourceObject(Hero.StarBadge.Get());
        Icon->DrawAs=ESlateBrushDrawType::Image;
        HeroStrip->AddSlot().AutoWidth().VAlign(VAlign_Center)
        [ SNew(SBox).WidthOverride(48).HeightOverride(48)
          [ SNew(SImage).Image_Lambda([Icon]() -> const FSlateBrush* { return &Icon.Get(); }) ] ];
        HeroStrip->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,18,0)
        [ SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",14))
          .Text(FText::FromString(HeroUI::DisplayName(Hero)+TEXT("\n")+Hero.StarArchetype.ToString())) ];
    }
    for(int I=First;I<FMath::Min(Count,First+6);++I)
        Lines+=(I==Selected?TEXT("   >>   "):TEXT("          "))+Choices.Labels[I]+TEXT("\n\n");
    ListText->SetText(FText::FromString(Lines+FString::Printf(TEXT("%d / %d"),Selected+1,Count)));
}

FReply UCircuitScreen::NativeOnKeyDown(const FGeometry&,const FKeyEvent& E)
{
    auto K=E.GetKey();
    int Count=Choices.Labels.Num();
    int Delta=int(K==EKeys::Down || K==EKeys::S || K==EKeys::Gamepad_DPad_Down)-int(K==EKeys::Up || K==EKeys::W || K==EKeys::Gamepad_DPad_Up);
    if(Delta && Count && !SaveFailed) {Selected=(Selected+Delta+Count)%Count; FrontAudio::Play(this,FrontAudio::ECue::Move); Refresh();}
    if(!E.IsRepeat() && (K==EKeys::Enter || K==EKeys::Gamepad_FaceButton_Bottom)) Activate();
    return FReply::Handled();
}

void UCircuitScreen::Activate()
{
    auto& R=Profile->Run;
    if(!SaveFailed)
    {
        if(!Choices.Actions.IsValidIndex(Selected)) return;
        const FString Before=R.Page;
        Choices.Actions[Selected]();
        using ECue=FrontAudio::ECue;
        const bool Deal=R.Page=="Draft" && (Before!="Draft" || R.Roster.IsEmpty());
        FrontAudio::Play(this,Deal?ECue::Shuffle:R.Page=="Playing"?ECue::Travel:Before=="Draft"?ECue::Draw:
            Before=="Packs" && R.Page=="Packs"?ECue::Tear:Before=="Loadout"?ECue::Equip:ECue::Select);
        if(Before=="Packs" && R.Page=="Packs")
        {
            // One reveal chord for the highest rarity shown on this page.
            ECue HighestCue=ECue::Common;
            for(const auto& Reveal:Profile->Reveals)
            {
                if(Reveal.StartsWith(TEXT("Legendary"))) {HighestCue=ECue::Legendary; break;}
                if(Reveal.StartsWith(TEXT("Epic"))) HighestCue=ECue::Epic;
                else if(Reveal.StartsWith(TEXT("Rare")) && HighestCue==ECue::Common) HighestCue=ECue::Rare;
            }
            FrontAudio::Play(this,HighestCue);
        }
        if(R.Page=="Title")
        {
            if(Before=="Run Over" || Before=="Hub") R=FCircuitRun{};
            else R.Page=Before;
            bTitlePending=true;
        }
        if(R.Page!=Before || Selected>=Choices.Labels.Num()-1) Selected=0;
    }
    SaveFailed=!Profile->Write();
    if(SaveFailed) { DetailText->SetText(FText::FromString(TEXT("SAVE FAILED   Confirm to retry"))); return; }
    if(bTitlePending || R.Page=="Playing")
    {
        FString Path=Circuit::Row("solstice_arena").Get("map"), Options;
        if(!bTitlePending)
        {
            auto Node=R.Current();
            Path=Circuit::Row(Node.Court).Get("map");
            Options=TEXT("Circuit?Side=0?Draft=")+R.Roster[0]+","+R.Roster[1]+","+Node.Rivals[0]+","+Node.Rivals[1];
        }
        GetOwningPlayer()->SetInputMode(FInputModeGameOnly());
        RemoveFromParent();
        UGameplayStatics::OpenLevel(this,FName(*Path),true,Options);
        return;
    }
    Refresh();
}

void FCircuitBridge::Attach(UObject* Context,FMatch& M)
{
    if(!Context->GetWorld()->URL.HasOption(TEXT("Circuit"))) return;
    auto* Session=CircuitSession(Context);
    Session->Save=UCircuitSave::Read();
    if(Session->Save->Run.Page!="Playing") { UCircuitScreen::Open(Context); return; }
    Session->Match.Start(M,Session->Save->Run,false);
    Session->Active=true;
}

void FCircuitBridge::Step(UObject* Context,FMatch& M,float Dt,FCommands Input)
{
    auto* Session=CircuitSession(Context);
    if(!Session || !Session->Active) { M.Step(Dt,Input); return; }
    Session->Match.Step(M,Dt,Input);
    if(M.Phase==EPlay::Final)
    {
        Session->Save->Finish(M.Score[0],M.Score[1]);
        Session->Active=false;
        bool Saved=Session->Save->Write();
        UCircuitScreen::Open(Context);
        Session->Screen->SaveFailed=!Saved;
        Session->Screen->Refresh();
    }
}

bool FCircuitBridge::Intercept(UObject* Context,FMatch& M)
{
    auto* Session=CircuitSession(Context);
    return Session && Session->Screen!=nullptr;
}

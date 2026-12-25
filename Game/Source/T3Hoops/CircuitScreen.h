#pragma once
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "CircuitChoices.h"
#include "CircuitMatch.h"
#include "CircuitScreen.generated.h"

UCLASS()
class UCircuitScreen final : public UUserWidget
{
    GENERATED_BODY()
public:
    static void Open(UObject* Context);
    void Refresh();
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry&,const FKeyEvent&) override;
    virtual void ReleaseSlateResources(bool Children) override;

    UPROPERTY() TObjectPtr<UCircuitSave> Profile;
    FCircuitChoices Choices;
    int Selected=0;
    TSharedPtr<class STextBlock> HeadingText,DetailText,ListText;
    TSharedPtr<class SHorizontalBox> HeroStrip;
    bool SaveFailed=false, bTitlePending=false;
    void Activate();
};

UCLASS()
class UCircuitSession : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    UPROPERTY() TObjectPtr<UCircuitSave> Save;
    UPROPERTY() TObjectPtr<UCircuitScreen> Screen;
    FCircuitMatch Match;
    bool Active=false;
};

struct FCircuitBridge
{
    static void Attach(UObject* Context,FMatch& M);
    static void Step(UObject* Context,FMatch& M,float Dt,FCommands Input);
    static bool Intercept(UObject* Context,FMatch& M);
};


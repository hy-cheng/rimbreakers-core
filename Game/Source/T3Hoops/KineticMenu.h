#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CourtGlyphs.h"
#include "KineticMenu.generated.h"

// Presentation only. The HUD owns navigation and consumes each input once.
UCLASS()
class UKineticMenu final : public UUserWidget
{
    GENERATED_BODY()
public:
    enum class EPanel { Home, Quit, Pause, More, Settings };
    EPanel Panel=EPanel::Home;
    int Focus=0;
    static constexpr int SettingCount=9;
    FString SettingsRows[SettingCount];
    int SettingsFirst=0;
    ECourtFamily Family=ECourtFamily::Keyboard;
    bool Exhibition=false, Watch=false, ContinueWatch=false, Behind=false;
private:
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Artwork;
    UPROPERTY(Transient) FSlateBrush Background;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual int32 NativePaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,
        FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
};

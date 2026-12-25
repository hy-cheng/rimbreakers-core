#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleReveal.generated.h"

// A transparent UMG layer above the replaceable, aspect-filled title background.
UCLASS()
class UTitleReveal final : public UUserWidget
{
    GENERATED_BODY()
public:
    void Prepare();
    void PlayWalk();
    void StopWalk();
    float WalkTime(float Elapsed);
    UPROPERTY() TObjectPtr<class UMediaTexture> Walk;
    UPROPERTY() TObjectPtr<class UMediaPlayer> Player;
    UPROPERTY() TObjectPtr<class UFileMediaSource> Source;
    float PlaybackStart=-1, LastFrame=0;
    void Seek(float Time);
    float WidthFraction=.46f, CenterY=.212f, PromptX=.73f, PromptY=.875f;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual int32 NativePaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,
                              FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
private:
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Sheets;
    UPROPERTY() TObjectPtr<UTexture2D> Prompt;
    int32 Sprite=0;
    float Opacity=0;
};

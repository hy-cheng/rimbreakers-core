#pragma once
#include "CoreMinimal.h"

struct FLoadingTips
{
    static FLoadingTips& For(class UGameInstance* Session);
    void Next(int Count);
    int TeamSize=0;
    void Draw(class UCanvas* Canvas,const struct FCourtGlyphs& Glyphs) const;

    TArray<FString> Deck;
    FString Heading, Body, DeckHeading;
};

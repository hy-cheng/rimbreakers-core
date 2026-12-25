#include "CourtGlyphDraw.h"
#include "Engine/Canvas.h"

void FCourtPromptItem::Paint(UCanvas* Canvas)
{
    struct FMark { TCHAR Shape; double Offset; };
    TArray<FMark,TInlineAllocator<6>> Marks;
    const FString Raw=Text.ToString();
    FString Run;
    int Start=0;
    for (int I=0;I<Raw.Len();++I)
    {
        const TCHAR Shape=Raw[I];
        if (!FCString::Strchr(TEXT("\u2715\u25CB\u25A1\u25B3"),Shape)) continue;
        Run.AppendChars(*Raw+Start,I-Start);
        Text=FText::FromString(Run+TEXT("  "));
        Marks.Add({Shape,GetTextSize(1).X});
        Run+=TEXT("    ");
        Start=I+1;
    }
    if (Marks.IsEmpty()) { Canvas->DrawItem(*this); return; }
    Text=FText::FromString(Run+Raw.Mid(Start));
    const FVector2D Size=GetTextSize(1);
    const FVector2D Origin=Position+FVector2D(bCentreX ? -Size.X*.5 : 0,bCentreY ? 0 : Size.Y*.5);
    Canvas->DrawItem(*this);
    const double R=Size.Y*.31;
    for (const FMark& Mark:Marks)
    {
        const FVector2D At=Origin+FVector2D(Mark.Offset,0);
        auto Stroke=[&](FVector2D A,FVector2D B)
        {
            FCanvasLineItem StrokeItem(At+A*R,At+B*R);
            StrokeItem.SetColor(Color);
            StrokeItem.LineThickness=FMath::Max(1.f,float(R*.25));
            Canvas->DrawItem(StrokeItem);
        };
        switch (Mark.Shape)
        {
        case L'\u2715':
            Stroke({-.84,-.84},{.84,.84}); Stroke({-.84,.84},{.84,-.84});
            break;
        case L'\u25A1':
            Stroke({-.86,-.86},{.86,-.86}); Stroke({.86,-.86},{.86,.86});
            Stroke({.86,.86},{-.86,.86}); Stroke({-.86,.86},{-.86,-.86});
            break;
        case L'\u25B3':
            Stroke({0,-1},{1,.8}); Stroke({1,.8},{-1,.8}); Stroke({-1,.8},{0,-1});
            break;
        default:
            for (int I=0;I<20;++I)
                Stroke(FVector2D(1,0).GetRotated(18*I),FVector2D(1,0).GetRotated(18*(I+1)));
        }
    }
}

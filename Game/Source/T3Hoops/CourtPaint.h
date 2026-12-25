#pragma once
#include "Match.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "TextureResource.h"
#include "Styling/CoreStyle.h"

namespace CourtPaint
{
using FPath=TArray<V2>;
inline FPath RoundPath(V2 A,V2 Size,double R)
{
    FPath P;
    R=FMath::Min(R,FMath::Min(Size.X,Size.Y)*.5);
    P.Add(A+V2(Size.X/2,0));
    for (int K=0;K<4;++K)
    {
        V2 Center=A+V2(K<2 ? Size.X-R : R,K==1 || K==2 ? Size.Y-R : R);
        for (int J=0;J<=8;++J)
            P.Add(Center+V2(0,-R).GetRotated(K*90+J*11.25));
    }
    P.Add(P[0]+V2::ZeroVector);
    return P;
}

struct FCompactPaint
{
    UCanvas* Canvas;
    float S;
    TArray<FCanvasUVTri> Batch;
    explicit FCompactPaint(UCanvas* In):Canvas(In),S(In->SizeX/1920.f) {}
    void Tri(V2 A,V2 B,V2 C,FLinearColor Color)
    {
        auto& T=Batch.AddDefaulted_GetRef();
        T.V0_Pos=A*S; T.V1_Pos=B*S; T.V2_Pos=C*S;
        T.V0_UV=T.V1_UV=T.V2_UV=V2::ZeroVector;
        T.V0_Color=T.V1_Color=T.V2_Color=Color;
    }
    void Flush(UTexture2D* Image=nullptr)
    {
        if (!Batch.Num()) return;
        FCanvasTriangleItem Item(Batch,Image ? Image->GetResource() : GWhiteTexture);
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
        Batch.Reset();
    }
    void Fill(const FPath& P,FColor Color,float Alpha=1)
    {
        const auto Ink=FLinearColor(Color).CopyWithNewOpacity(Alpha);
        for (int I=2;I<P.Num();++I) Tri(P[0],P[I-1],P[I],Ink);
    }
    void Line(const FPath& P,FColor Color,float Width,float Alpha=1,double Fraction=1)
    {
        if (Fraction<=0) return;
        double Left=0;
        for (int I=1;I<P.Num();++I) Left+=V2::Distance(P[I-1],P[I])*Fraction;
        const auto Ink=FLinearColor(Color).CopyWithNewOpacity(Alpha);
        for (int I=1;I<P.Num() && Left>0;++I)
        {
            const V2 A=P[I-1],D=P[I]-A;
            const double Len=D.Size();
            if (Len<.001) continue;
            const V2 B=A+D*FMath::Min(1.,Left/Len),N=V2(-D.Y,D.X)*(.5*Width/Len);
            Tri(A-N,A+N,B-N,Ink);
            Tri(B-N,A+N,B+N,Ink);
            Left-=Len;
        }
    }
    void Label(FString Word,V2 At,float Height,FColor Ink,float Alpha=1)
    {
        auto Font=FCoreStyle::GetDefaultFontStyle("Bold",Height*S*.72f);
        Font.FontObject=GEngine->GetLargeFont();
        FCanvasTextItem Item(At*S,FText::FromString(Word),Font,FLinearColor(Ink).CopyWithNewOpacity(Alpha));
        Item.bCentreX=Item.bCentreY=true;
        Item.EnableShadow(FLinearColor(0,0,0,Alpha*.75f),V2(1,2)*S);
        Canvas->DrawItem(Item);
    }
};
}

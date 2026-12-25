#pragma once
#include "CoreMinimal.h"

// Match-local, copied by value into predictions. Only committed starts
// advance the clock. A paired poster is part of its originating finish.
struct FFinishHistory
{
    struct FUse { FName Clip; int Number; };
    TArray<FUse> Uses;
    int Number=0;

    double Scale(FName Clip,bool Poster=false) const
    {
        for (const FUse& Use:Uses)
            if (Use.Clip==Clip)
            {
                const int Age=Number-Use.Number+(Poster ? 0 : 1);
                return Age<=1 ? .3 : Age==2 ? .6 : 1.;
            }
        return 1.3;
    }

    void Record(FName Clip,bool Poster=false)
    {
        if (!Poster) ++Number;
        for (FUse& Use:Uses)
            if (Use.Clip==Clip)
            {
                Use.Number=Number;
                return;
            }
        Uses.Add(FUse{Clip,Number});
    }

    // Callers supply only legal positive weights. Neither an empty pool
    // nor a preview changes the history. The stream belongs to the caller.
    template<typename NameAt>
    int Pick(double* Weights,int Size,FRandomStream& Stream,NameAt Name,bool Poster=false) const
    {
        double Total=0;
        int Last=INDEX_NONE;
        for (int I=0;I<Size;++I)
        {
            if (Weights[I]<=0) continue;
            Weights[I]*=Scale(Name(I),Poster);
            Total+=Weights[I];
            Last=I;
        }
        if (Last==INDEX_NONE) return INDEX_NONE;
        double Roll=Stream.FRand()*Total;
        for (int I=0;I<=Last;++I)
            if (Weights[I]>0 && (Roll-=Weights[I])<0) return I;
        return Last;
    }
};

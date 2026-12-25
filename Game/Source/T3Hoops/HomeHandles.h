#pragma once
#include "Match.h"

struct FHomeHandles
{
    FRandomStream Random;
    TSharedPtr<FMatch> Scene;
    CarryBounce::FBeat Beat;
    TArray<int32> Bag;
    int32 Visits=0, Previous=INDEX_NONE;
    float Age=0;
    FTransform Camera;
    float Lens=0, NearCm=-1;
    FName Choose(bool Left,bool& Exit,uint8& Study)
    {
        static const TCHAR* Families[]={TEXT("Quick"),TEXT("Between"),TEXT("Behind"),
            TEXT("Hesitation_Drop"),TEXT("InAndOut"),TEXT("DoubleCross"),TEXT("PushCross")};
        constexpr int32 Base=UE_ARRAY_COUNT(Families);
        // Mix three distinct stationary studies into each bag.
        if (Bag.IsEmpty())
        {
            for (int32 J=0;J<Base;++J) Bag.Add(J);
            while (Bag.Num()<Base+3) Bag.AddUnique(Base+Random.RandRange(0,int32(UE_ARRAY_COUNT(CarryStudy::Ids))-1));
        }
        int32 Slot=Random.RandRange(0,Bag.Num()-1);
        for (int J=0;J<Bag.Num() && Bag[Slot]==Previous;++J) Slot=(Slot+1)%Bag.Num();
        const int32 Take=Bag[Slot];
        Bag.RemoveAtSwap(Slot);
        Previous=Take;
        Study=Take>=Base ? CarryStudy::Ids[Take-Base] : 0;
        Exit=Study ? (Left!=CarryStudy::OppositeSupport(Study)) :
            (Take==0 || Take==1 || Take==2 || Take==6) ? !Left : Left;
        return Study ? CarryStudy::Clip(Study,Exit) :
            FName(*FString::Printf(TEXT("OB_%s_%s"),Families[Take],Exit?TEXT("L"):TEXT("R")));
    }
};

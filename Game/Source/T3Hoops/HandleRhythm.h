#pragma once
#include "CarryBounce.h"
#include "CarryStudy.h"

namespace HandleRhythm
{
// Beats relative to first floor impact, source frames at 30 Hz. Interior
// keys preserve the release and catch and take time out of planted holds.
struct FKey { float Beat, Frame; };
struct FTake
{
    const TCHAR* Family;
    int32 Count;
    FKey Keys[9];
    // Single source clips have no generated hand or repeat suffix.
    bool Single=false;
    bool ReturnCross=false;
    float TransferBeat() const { return Single ? 0.f : FMath::FloorToFloat(Last()); }
    float First() const { return Keys[0].Beat; }
    float Last() const { return Keys[Count-1].Beat; }
    float Beats() const { return Last()-First(); }
    // Each whole beat is bracketed by its release and catch keys.
    // Follow the authored helper in flight, then project the center
    // onto the rendered sphere at the evaluated palm during possession.
    float Contact(float Beat) const
    {
        for (int32 J=1;J+1<Count;++J)
        {
            const float Hit=Keys[J].Beat;
            if (Hit!=FMath::RoundToFloat(Hit)) continue;
            if (Beat>=Keys[J-1].Beat && Beat<=Hit)
                return 1.f-FMath::SmoothStep(Keys[J-1].Beat,Hit,Beat);
            if (Beat>Hit && Beat<=Keys[J+1].Beat)
                return FMath::SmoothStep(Hit,Keys[J+1].Beat,Beat);
        }
        return 1.f;
    }
    FVector Attach(const FVector& Center,const FVector& Palm,float Beat,float Edge) const
    {
        FVector Offset=Center-Palm;
        Offset.Z=FMath::Min(Offset.Z,-CarryBounce::RadiusCm*.5);
        const FVector Target=Palm+Offset.GetSafeNormal()*CarryBounce::RadiusCm;
        return FMath::Lerp(Center,Target,Contact(Beat)*FMath::SmoothStep(0.f,.045f,Edge));
    }
    // Chain links already sample the first few frames of their destination.
    float EntryBeat(float Frame) const
    {
        for (int32 J=1;J<Count;++J)
        {
            const auto& A=Keys[J-1];
            const auto& B=Keys[J];
            if (Frame<=B.Frame)
                return FMath::Lerp(A.Beat,B.Beat,FMath::Clamp((Frame-A.Frame)/(B.Frame-A.Frame),0.f,1.f));
        }
        return Last();
    }
    float Sample(float At) const
    {
        for (int32 J=1;J<Count;++J)
        {
            const auto& A=Keys[J-1];
            const auto& B=Keys[J];
            if (At<=B.Beat)
                return FMath::Lerp(A.Frame,B.Frame,FMath::Clamp((At-A.Beat)/(B.Beat-A.Beat),0.f,1.f))/30;
        }
        return Keys[Count-1].Frame/30;
    }
};
inline constexpr FTake Takes[]={
    {TEXT("Quick"),9,{{-.27f,0},{-.17f,4},{0,8},{.23f,14},{.48f,21},{.79f,30},{1,34},{1.21f,39},{1.32f,45}}},
    {TEXT("Between"),5,{{-.24f,0},{-.12f,4},{0,6},{.12f,8},{.24f,12}}},
    {TEXT("Behind"),5,{{-.24f,0},{-.12f,4},{0,6},{.12f,8},{.24f,12}}},
    {TEXT("Step_Back"),5,{{-.24f,0},{-.12f,4},{0,6},{.12f,8},{.24f,12}}},
    {TEXT("Spin"),6,{{-.36f,0},{-.17f,6},{0,10},{.23f,15},{.65f,25},{.78f,30}}},
    {TEXT("Hesitation"),7,{{-.84f,0},{-.55f,11},{-.42f,19},{-.18f,30},{0,34},{.19f,38},{.24f,40}}},
    {TEXT("InAndOut"),5,{{-.24f,0},{-.12f,4},{0,6},{.12f,8},{.24f,12}}},
    {TEXT("PushCross"),5,{{-.24f,0},{-.12f,4},{0,6},{.12f,8},{.24f,12}}},
    // Traced drop variant (KAKA #22): same beats and markers as Hesitation.
    {TEXT("Hesitation_Drop"),7,{{-.84f,0},{-.55f,11},{-.42f,19},{-.18f,30},{0,34},{.19f,38},{.24f,40}}},
    // Lights Out dribble only. The baked lows are 24 and 41. Left
    // receives at 31 and releases at 38. Exit on the rise, before drive.
    {TEXT("UL_Tala_Shammgod"),9,{{-.58f,0},{-.46f,4},{-.25f,15},{0,24},{.36f,31},{.61f,35},{.79f,38},{1,41},{1.11f,43}},true},
    // Solo demonstration F108-147, returned to the starting hand. Floor contacts
    // are exactly one cycle apart, with half a beat on each side.
    {TEXT("DoubleCross"),9,{{-.5f,0},{-.20f,8},{0,13},{.21f,18},{.50f,25},{.80f,36},{1,41},{1.20f,46},{1.50f,54}},false,true},
    // Carry studies share release, low and catch keys. The actor still
    // traverses the selected gameplay profile, including any chain windows.
    {TEXT("Carry02"),5,{{-.5f,0},{-.22f,10},{0,18},{.22f,26},{.5f,36}}},
};
inline int32 Find(FName Clip)
{
    if (Clip.IsNone()) return INDEX_NONE;
    static const TMap<FName,int32> Lookup=[] {
        TMap<FName,int32> Result;
        for (int32 J=0;J<UE_ARRAY_COUNT(Takes);++J)
            if (Takes[J].Single) Result.Add(FName(Takes[J].Family),J);
            else for (const TCHAR* End : {TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
                if (!Takes[J].ReturnCross || FCString::Strlen(End)==2)
                    Result.Add(FName(*(FString(TEXT("OB_"))+Takes[J].Family+End)),J);
        for (uint8 Id:CarryStudy::Ids)
            for (bool Left:{false,true})
                Result.Add(CarryStudy::Clip(Id,Left),UE_ARRAY_COUNT(Takes)-1);
        return Result;
    }();
    const int32* Found=Lookup.Find(Clip);
    return Found ? *Found : INDEX_NONE;
}

// Presentation only. A branch, shot, loss or new owner cancels the take.
// A short accent may finish over ordinary carry, never delaying input.
struct FClock
{
    FName Clip;
    int32 Row=INDEX_NONE;
    float At=0, Hz=0, LastAge=0, Lead=0, StartBeat=0, Incoming=0;
    bool EntryLeft=false, ExitLeft=false;
    bool Linked=false;
    uint8 Study=0;
    bool Studied() const { return Study && Row==UE_ARRAY_COUNT(Takes)-1; }
    bool Valid() const { return Row!=INDEX_NONE; }
    bool Playing() const { return Valid() && At>=-Lead && At<Takes[Row].Last(); }
    float SourceBeat() const { return At<0 && Lead>0 ? -At*StartBeat/Lead : At; }
    // Phase is continuous at input. Fit only the remaining fraction of
    // the incoming cycle to the first contact. All full cycles keep Hz.
    float Phase() const
    {
        return At<0 && Lead>0 ? 1.f+At*Incoming/Lead : FMath::Frac(At);
    }
    float Seconds() const { return Takes[Row].Sample(SourceBeat()); }
    bool DoubleCross() const { return Valid() && Takes[Row].ReturnCross; }
    bool Left() const
    {
        if (DoubleCross()) return EntryLeft != (At>=0 && At<1);
        return At<Takes[Row].TransferBeat() ? EntryLeft : ExitLeft;
    }

    void Tick(FName Name,float Age,float CurrentPhase,float Rate,float Dt,bool InLeft,bool OutLeft,float TimeScale=1.f)
    {
        if (Name!=Clip || Age<LastAge)
        {
            Clip=Name;
            Row=Find(Name);
            Hz=Rate;
            EntryLeft=InLeft;
            ExitLeft=OutLeft;
            Incoming=1.f-CurrentPhase;
            if (Valid())
            {
                StartBeat=Linked ? FMath::Min(0.f,Takes[Row].EntryBeat(Age*30/TimeScale)) : Takes[Row].First();
                // Never queue behind a carry. Keep the upcoming impact
                // if it leaves room for the catch before gameplay resolves.
                // Otherwise compress only the incoming partial cycle, or
                // lengthen a very short release to avoid a one-frame cut.
                const auto& Profile=Takes[Row];
                const float Budget=(Profile.Sample(Profile.Last())*TimeScale-Age)*Hz-Profile.Last();
                const float MinLead=-StartBeat*.58f;
                const float MaxLead=FMath::Max(MinLead,FMath::Min(-StartBeat*1.8f,Budget));
                Lead=(Profile.ReturnCross || Studied()) ? -StartBeat : FMath::Clamp(Incoming,MinLead,MaxLead);
                At=-Lead;
            }
        }
        Linked=false;
        LastAge=Age;
        At+=Dt*Hz;
    }
};
}

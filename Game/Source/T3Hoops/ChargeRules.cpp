#include "ChargeRules.h"
#if WITH_EDITOR
#include "Json.h"
#include "Misc/FileHelper.h"

bool FChargeRules::Import()
{
    FString Text;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir()/TEXT("../design/CHARGE.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root) || !Root) return false;

    const TSharedPtr<FJsonObject> *Sig=nullptr, *Ult=nullptr, *Awards=nullptr;
    auto Number=[](const auto& Obj,const TCHAR* Key,int32& Out)
    {
        double N;
        if (!Obj->TryGetNumberField(Key,N) || !(N>0 && N<=MAX_int32) || int32(N)!=N) return false;
        Out=int32(N);
        return true;
    };
    // A deadline in whole seconds; 0 turns it off (3v3 first-use guarantee, off since 19 Dec).
    auto Seconds=[](const auto& Obj,const TCHAR* Key,int32& Out)
    {
        double N;
        if (!Obj->TryGetNumberField(Key,N) || !(N>=0 && N<=MAX_int32) || int32(N)!=N) return false;
        Out=int32(N);
        return true;
    };
    auto Policy=[](const auto& Obj,const TCHAR* Key,int Expected=0)
    {
        double N;
        return Obj->TryGetNumberField(Key,N) && N==Expected;
    };
    auto Flag=[&](const TCHAR* Key,bool Expected=false)
    {
        bool B;
        return Root->TryGetBoolField(Key,B) && B==Expected;
    };
    // Reject unsupported policies at bake time instead of silently ignoring them.
    const TSharedPtr<FJsonObject>* Formats=nullptr;
    if (!Root->TryGetObjectField(TEXT("ultimate"),Ult) ||
        !(*Ult)->TryGetObjectField(TEXT("formatScale"),Formats) ||
        !(*Formats)->TryGetNumberField(TEXT("2"),PairScale) ||
        !(*Formats)->TryGetNumberField(TEXT("3"),TrioScale) ||
        !FMath::IsFinite(PairScale) || !FMath::IsFinite(TrioScale) ||
        PairScale<=0 || TrioScale<=0) return false;
    double Window;
    if (!Root->TryGetNumberField(TEXT("assistWindowS"),Window) || Window<=0) return false;
    // Refills may scale by a fraction (r13: 1.5). Require an exact float so the Python charge audit agrees.
    double Refill;
    if (!(*Ult)->TryGetNumberField(TEXT("refillMultiplier"),Refill) || !FMath::IsFinite(Refill) || Refill<=0 ||
        double(float(Refill))!=Refill) return false;
    RefillMultiplier=float(Refill);
    // Defensive availability (19 Dec): a fraction in (0, 1]; 1 leaves defensive kits unchanged.
    if (!Root->TryGetNumberField(TEXT("defenseAvailability"),DefenseAvailability) ||
        !FMath::IsFinite(DefenseAvailability) || DefenseAvailability<=0 || DefenseAvailability>1) return false;
    // Defensive skill POWER cost divisor (r15), separate from the Ultimate refill rate.
    if (!Root->TryGetNumberField(TEXT("defenseSkillAvailability"),DefenseSkillAvailability) ||
        !FMath::IsFinite(DefenseSkillAvailability) || DefenseSkillAvailability<=0 || DefenseSkillAvailability>1) return false;
    AssistWindowS=float(Window);
    return Policy(Root,TEXT("schema"),1) && Policy(Root,TEXT("start")) &&
        Root->TryGetObjectField(TEXT("signature"),Sig) && Number(*Sig,TEXT("cost"),Signature.Cost) &&
        Number(*Sig,TEXT("segments"),PowerSegments) && PowerSegments<=MAX_int32/Signature.Cost &&
        (*Sig)->TryGetNumberField(TEXT("awardScale"),PowerScale) && PowerScale>0 && PowerScale<=1 &&
        Policy(*Sig,TEXT("maxPerAthletePerGame")) && Policy(*Sig,TEXT("maxPerTeamPerGame")) &&
        Policy(*Sig,TEXT("turboCost")) && Policy(*Sig,TEXT("maxPerAthletePerPossession"),1) &&
        Number(*Ult,TEXT("cost"),Ultimate.Cost) &&
        Policy(*Ult,TEXT("maxPerAthletePerGame")) && Policy(*Ult,TEXT("maxPerTeamPerGame")) &&
        Number(*Ult,TEXT("screenAssist"),ScreenAssist) &&
        Number(*Ult,TEXT("support2v2"),SupportPair) && Number(*Ult,TEXT("support3v3"),SupportTrio) &&
        Number(*Ult,TEXT("firstTrioMultiplier"),FirstTrioMultiplier) &&
        Seconds(*Ult,TEXT("firstTrioByS"),FirstTrioByS) &&
        Number(*Ult,TEXT("trioPlay"),TrioPlay) &&
        Number(*Ult,TEXT("trioPlayStartS"),TrioPlayStartS) &&
        Number(*Ult,TEXT("trioPlayRefillMin"),TrioPlayRefillMin) &&
        Root->TryGetObjectField(TEXT("awards"),Awards) &&
        Number(*Awards,TEXT("make"),Make) && Number(*Awards,TEXT("assist"),Assist) &&
        Number(*Awards,TEXT("stop"),Stop) && Number(*Awards,TEXT("defensiveBoard"),DefensiveBoard) &&
        Number(*Awards,TEXT("offensiveBoard"),OffensiveBoard) && Number(*Awards,TEXT("contest"),Contest) &&
        Policy(*Awards,TEXT("shared")) && Policy(*Awards,TEXT("perfect")) &&
        Policy(*Awards,TEXT("forcedStumble")) && Policy(*Awards,TEXT("idlePerS")) &&
        Flag(TEXT("highestDefensiveAwardPerMiss"),true) && Flag(TEXT("bankOverflow")) &&
        Flag(TEXT("awardSpecialActions")) && Flag(TEXT("resetAtHalftime")) && Flag(TEXT("resetAtOvertime"));
}
#endif

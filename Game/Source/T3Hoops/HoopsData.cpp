#include "HoopsData.h"
#include "RulesBake.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Serialization/JsonSerializer.h"
#include "Materials/Material.h"


#include "Materials/MaterialExpressionVectorParameter.h"
#include "UObject/SavePackage.h"
#include "AIImport.inl"
#include "Match.h"

// Bake the authored curve into the rules table so headless matches use the
// same locked-root movement as the renderer, without loading animation assets.
static bool ImportMoveTiming(FCourtRules& Rules,const FJsonObject& Config)
{
    FString Json;
    TSharedPtr<FJsonObject> Clips;
    if (!FFileHelper::LoadFileToString(Json,*(FPaths::ProjectDir() /
        TEXT("../ArtSource/Animations/OffenseBasics_v2/Guard/clips.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Clips)) return false;
    auto& SpinRules=Rules.Spin;
    TSharedPtr<FJsonObject> Gesture;
    FString GestureJson;
    if (!FFileHelper::LoadFileToString(GestureJson,*(FPaths::ProjectDir()/TEXT("../design/SPIN_GESTURE.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(GestureJson),Gesture)) return false;
    SpinRules.ArcDeg=Gesture->GetNumberField(TEXT("ArcDeg"));
    SpinRules.MaxS=Gesture->GetNumberField(TEXT("MaxS"));
    SpinRules.FlickBufferS=Gesture->GetNumberField(TEXT("FlickBufferS"));
    SpinRules.ArrowGapS=Gesture->GetNumberField(TEXT("ArrowGapS"));
    SpinRules.Neutral=Gesture->GetNumberField(TEXT("Neutral"));
    SpinRules.StraightDeg=Gesture->GetNumberField(TEXT("StraightDeg"));
    SpinRules.ReverseToleranceDeg=Gesture->GetNumberField(TEXT("ReverseToleranceDeg"));
    SpinRules.MaxStepDeg=Gesture->GetNumberField(TEXT("MaxStepDeg"));
    SpinRules.MarkCorrectionDeg=Gesture->GetNumberField(TEXT("MarkCorrectionDeg"));
    if (SpinRules.ArcDeg<=SpinRules.StraightDeg || SpinRules.ArcDeg>360 || SpinRules.MaxS<=SpinRules.FlickBufferS ||
        SpinRules.FlickBufferS<=0 || SpinRules.ArrowGapS<=0 || SpinRules.Neutral>=Rules.InputMin ||
        SpinRules.MaxStepDeg>=180 || SpinRules.MaxStepDeg<90) return false;
    SpinRules.Clockwise.SetNum(2);
    SpinRules.Counter.SetNum(2);
    const auto& Profiles=Config.GetObjectField(TEXT("MoveTiming"));
    for (const auto& Entry : Profiles->Values)
    {
        const FString Move(Entry.Key.ToView());
        const auto& Data=Entry.Value->AsObject();
        FMoveTiming Profile;
        const bool Lay=Data->HasField(TEXT("LayTime"));
        if (Lay)
        {
            Profile.LayTime=Data->GetNumberField(TEXT("LayTime"));
            Profile.LaneOpenS=Data->GetNumberField(TEXT("LaneOpenS"));
            Profile.ClipDurationS=Data->GetNumberField(TEXT("ClipDurationS"));
            if (Profile.LaneOpenS<=0 || Profile.LaneOpenS>=Profile.LayTime) return false;
        }
        else
        {
            Profile.DurationS=Data->GetNumberField(TEXT("DurationS"));
            // Gather is already included in the authored duration and root samples.
            Data->TryGetNumberField(TEXT("GatherS"),Profile.GatherS);
            Profile.BreakResolveS=Data->GetNumberField(TEXT("BreakResolveS"));
            const auto& First=Data->GetArrayField(TEXT("FirstExposureS"));
            const auto& Repeat=Data->GetArrayField(TEXT("RepeatExposureS"));
            if (First.Num()!=2 || Repeat.Num()!=2 || Profile.DurationS<=0) return false;
            Profile.FirstExposureSStart=First[0]->AsNumber();
            Profile.FirstExposureSEnd=First[1]->AsNumber();
            Profile.RepeatExposureSStart=Repeat[0]->AsNumber();
            Profile.RepeatExposureSEnd=Repeat[1]->AsNumber();
        }
        for (const TCHAR* Suffix : {TEXT(""),TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
        {
            if (Lay!=(*Suffix==0)) continue;
            const FString Name=TEXT("OB_")+Move+Suffix;
            const auto& Clip=Clips->GetObjectField(Name);
            const auto& Marks=Clip->GetObjectField(TEXT("markers"));
            const auto& Track=Clip->GetArrayField(TEXT("root_cm"));
            const int Last=Marks->GetIntegerField(Lay ? TEXT("release") : TEXT("resolve"));
            if (Last<=0 || !Track.IsValidIndex(Last)) return false;
            auto& Out=Rules.MoveTiming.Add(FName(*Name),Profile);
            Out.bSwitchesHand=Marks->HasField(TEXT("hand_to_hand"));
            if (Lay) Out.ReleaseS=Profile.ClipDurationS*Last/Marks->GetNumberField(TEXT("ready"));
            else if (Profile.GatherS>0)
            {
                Out.SetupBounceS=Profile.DurationS*Marks->GetNumberField(TEXT("pound_bounce"))/Last;
                if (Out.SetupBounceS<=0 || Out.SetupBounceS>=Profile.GatherS ||
                    Profile.GatherS>=Profile.FirstExposureSStart) return false;
            }
            auto Point=[&](int Index)
            {
                const auto& V=Track[Index]->AsArray();
                return FVector2D(V[0]->AsNumber(),V[1]->AsNumber());
            };
            const FVector2D End=Point(Last)-Point(0);
            if (End.IsNearlyZero()) return false;
            FString Turn;
            if (Clip->TryGetStringField(TEXT("spin_direction"),Turn))
            {
                if (Turn!=TEXT("CW") && Turn!=TEXT("CCW")) return false;
                auto& Pair=Turn==TEXT("CW") ? Rules.Spin.Clockwise : Rules.Spin.Counter;
                Pair[Name.EndsWith(TEXT("_Repeat")) ? 1 : 0]=FName(*Name);
                Out.SpinExitM=-End*.01; // FBX left/back cm to court right/forward metres.
            }
            for (int K=0;K<=Last;++K)
            {
                const FVector2D Delta=Point(K)-Point(0);
                Out.Root.Add(FVector2D(End|Delta,End^Delta)/End.SizeSquared());
            }
        }
    }
    if (Rules.Spin.Clockwise.Contains(NAME_None) || Rules.Spin.Counter.Contains(NAME_None)) return false;
    TSharedPtr<FJsonObject> Risk,Branches,ForwardBranches;
    auto Read=[&](const TCHAR* File,TSharedPtr<FJsonObject>& Object)
    {
        return FFileHelper::LoadFileToString(Json,*(FPaths::ProjectDir()/File)) &&
               FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Object);
    };
    if (!Read(TEXT("../design/HANDLE_RISK.json"),Risk) ||
        !Read(TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/Guard/branches.json"),Branches) ||
        !Read(TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/Forward/branches.json"),ForwardBranches))
        return false;
    TSharedPtr<FJsonObject> Reads,Reactions;
    if (!Read(TEXT("../design/DEFENDER_REACT.json"),Reads) ||
        !Read(TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/DefenderReact/profiles.json"),Reactions)) return false;
    auto& R=Rules.DefenderReads;
    R.HandleMargin=Reads->GetNumberField(TEXT("HandleMargin"));
    R.AnkleBreakerPct=Reads->GetNumberField(TEXT("AnkleBreakerPct"));
    R.FakeSideSpeedMps=Reads->GetNumberField(TEXT("FakeSideSpeedMps"));
    R.LateralDotMin=Reads->GetNumberField(TEXT("LateralDotMin"));
    const double Hz=Reactions->GetNumberField(TEXT("FPS"));
    if (Hz<=0) return false;
    for (const auto& Entry : Reactions->GetObjectField(TEXT("Visual"))->Values)
    {
        const auto& Data=Entry.Value->AsObject();
        auto& Take=R.Visual.Add(FName(Entry.Key.ToView()));
        Take.Clip=FName(*Data->GetStringField(TEXT("Clip")));
        for (const auto& Cue : Data->GetObjectField(TEXT("Markers"))->Values)
            Take.Cues.Add(FName(Cue.Key.ToView()),Cue.Value->AsNumber()/Hz);
    }
    for (const auto& Entry : Reactions->GetObjectField(TEXT("Clips"))->Values)
    {
        auto& D=R.Profiles.Add(FName(Entry.Key.ToView()));
        const auto& Data=Entry.Value->AsObject();
        D.WrongPlantS=Data->GetObjectField(TEXT("Markers"))->GetNumberField(TEXT("wrong_plant"))/Hz;
        D.RecoverStart=Data->GetNumberField(TEXT("RecoverStart"));
        D.RecoverEnd=Data->GetNumberField(TEXT("RecoverEnd"));
        for (const auto& Point : Data->GetArrayField(TEXT("RootM")))
        {
            const auto& V=Point->AsArray();
            if (V.Num()!=3) return false;
            D.Root.Add(FVector(V[0]->AsNumber(),V[1]->AsNumber(),V[2]->AsNumber()));
        }
        if (D.WrongPlantS<=0 || D.RecoverStart<=D.WrongPlantS || D.RecoverEnd<=D.RecoverStart ||
            D.Root.Num()!=1+FMath::RoundToInt(D.RecoverEnd*Hz)) return false;
    }
    auto PairClips=[&](const TCHAR* Key,TArray<FName>& Names)
    {
        for (const auto& Item : Reads->GetArrayField(Key))
        {
            const FName Name(*Item->AsString());
            if (!R.Profiles.Contains(Name)) return false;
            Names.Add(Name);
        }
        return Names.Num()==2;
    };
    if (!PairClips(TEXT("Beaten"),R.Beaten) || !PairClips(TEXT("TotallyBit"),R.TotallyBit) ||
        !PairClips(TEXT("Euro"),R.Euro) || R.AnkleBreakerPct<0 || R.AnkleBreakerPct>100) return false;
    Rules.HandleMoveTimeScale=Config.GetNumberField(TEXT("HandleMoveTimeScale"));
    TSharedPtr<FJsonObject> Tune,Meta,Guard,Forward;
    if (Rules.HandleMoveTimeScale<=0 || !Read(TEXT("../design/STEP_BACK.json"),Tune) ||
        !Read(TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/StepBack/profiles.json"),Meta) ||
        !Read(TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/StepBack/Guard/shots.json"),Guard) ||
        !Read(TEXT("../ArtSource/Animations/OffenseBasics_v2/TimingV2/StepBack/Forward/shots.json"),Forward)) return false;
    Rules.StepStickMinimum=Tune->GetNumberField(TEXT("StickMinimum"));
    Rules.StepAwayDot=Tune->GetNumberField(TEXT("AwayDot"));
    Rules.StepSideDeadZone=Tune->GetNumberField(TEXT("SideDeadZone"));
    Rules.StaggeredSpeedMps=Tune->GetNumberField(TEXT("StaggeredSpeedMps"));
    for (const auto& Id : Tune->GetArrayField(TEXT("LeftHanded"))) Rules.LeftHanded.Add(FName(*Id->AsString()));
    const float FPS=Meta->GetNumberField(TEXT("FPS"));
    auto Local=[](const auto& V){ return FVector(-V[0]->AsNumber(),-V[1]->AsNumber(),V[2]->AsNumber())*.01; };
    int Variants=0;
    for (const auto& Entry : Meta->GetObjectField(TEXT("Clips"))->Values)
    {
        const FString Name(Entry.Key.ToView());
        const auto& D=Entry.Value->AsObject();
        const auto& G=Guard->GetObjectField(Name);
        const auto& F=Forward->GetObjectField(Name);
        auto& Out=Rules.StepBacks.Add(FName(*Name));
        Out.Clip=FName(*Name);
        Out.LeftPush=D->GetStringField(TEXT("PushFoot"))==TEXT("l");
        Out.Staggered=D->GetStringField(TEXT("Landing"))==TEXT("one_two");
        Variants|=1<<(2*int(Out.Staggered)+int(Out.LeftPush));
        Out.HopStartS=D->GetNumberField(TEXT("HopStartS"));
        Out.LandS=D->GetNumberField(TEXT("LandS"));
        Out.ShotReleaseS=D->GetNumberField(TEXT("ShotReleaseS"));
        Out.DurationS=D->GetNumberField(TEXT("DurationS"));
        Out.ContactS=G->GetObjectField(TEXT("markers"))->GetNumberField(TEXT("contact"))/FPS;
        Out.HopDistanceM=D->GetNumberField(TEXT("HopDistanceM"));
        const auto& Delta=D->GetArrayField(TEXT("HopDisplacementM"));
        Out.HopDisplacementM=FVector2D(Delta[0]->AsNumber(),Delta[1]->AsNumber());
        Out.GuardSocket=Local(G->GetArrayField(TEXT("release_cm")))-FVector(Out.HopDisplacementM,0);
        Out.ForwardSocket=Local(F->GetArrayField(TEXT("release_cm")))-FVector(Out.HopDisplacementM,0);
        for (const auto& Point : G->GetArrayField(TEXT("root_cm"))) Out.Root.Add(Local(Point->AsArray()));
        if (Out.Root.Num()!=FMath::RoundToInt(Out.DurationS*FPS)+1 || Out.HopDistanceM<=0 ||
            !(Out.HopStartS<Out.LandS && Out.LandS<Out.ShotReleaseS && Out.ShotReleaseS<Out.ContactS &&
              Out.ContactS<=Out.DurationS)) return false;
    }
    if (Variants!=15) return false;
    Rules.FumbleGravity=Risk->GetNumberField(TEXT("GravityMps2"));
    Rules.FumbleFreeS=Risk->GetNumberField(TEXT("FreeFlightS"));
    for (const auto& Item : Risk->GetArrayField(TEXT("Bands")))
    {
        const auto& B=Item->AsObject();
        FHandleBand Band;
        Band.From=B->GetIntegerField(TEXT("From"));
        Band.Through=B->GetIntegerField(TEXT("Through"));
        Band.StartPct=B->GetNumberField(TEXT("StartPct"));
        Band.EndPct=B->GetNumberField(TEXT("EndPct"));
        // Bands are contiguous: the next starts one past the last, or on it (a shared curve knot).
        if (Band.From>=Band.Through || (!Rules.HandleBands.IsEmpty() && Rules.HandleBands.Last().Through+1!=Band.From &&
            Rules.HandleBands.Last().Through!=Band.From) ||
            Band.StartPct<0 || Band.StartPct>100 || Band.EndPct<0 || Band.EndPct>100) return false;
        Rules.HandleBands.Add(Band);
    }

    // Older 12-frame variants use their existing bounce, catch and ready cues.
    // Keep the legacy variants on their original paths and linear travel.
    for (const auto& Item : Risk->GetArrayField(TEXT("LegacyHandles")))
        for (const TCHAR* Suffix : {TEXT("_L"),TEXT("_R"),TEXT("_L_Repeat"),TEXT("_R_Repeat")})
        {
            const FName Name(*(TEXT("OB_")+Item->AsString()+Suffix));
            if (Rules.MoveTiming.Contains(Name)) continue;
            auto& Legacy=Rules.MoveTiming.Add(Name);
            Legacy.DurationS=Rules.DurationS;
            Legacy.BreakResolveS=Rules.BreakResolveS;
            Legacy.FirstExposureSStart=Rules.FirstExposureSStart;
            Legacy.FirstExposureSEnd=Rules.FirstExposureSEnd;
            Legacy.RepeatExposureSStart=Rules.RepeatExposureSStart;
            Legacy.RepeatExposureSEnd=Rules.RepeatExposureSEnd;
        }
    // Both binds share branch times. Root samples and release sockets can differ.
    for (const auto& Entry : Branches->Values)
    {
        const FString Name(Entry.Key.ToView());
        const auto& Take=Entry.Value->AsObject();
        const auto& Other=ForwardBranches->GetObjectField(Name);
        auto& Branch=Rules.HandleBranches.Add(FName(*Name));
        const FString From=Take->GetStringField(TEXT("source"));
        Branch.Source=FName(*From);
        const auto* Profile=Rules.MoveTiming.Find(Branch.Source);
        if (!Profile) return false;
        const auto& Marks=Clips->GetObjectField(From)->GetObjectField(TEXT("markers"));
        const float Rate=Marks->GetNumberField(TEXT("ready"))/
            (Profile->ReleaseS>0 ? Profile->ClipDurationS : Profile->DurationS);
        const int End=Take->GetIntegerField(TEXT("end"));
        if (End<=0 || Other->GetIntegerField(TEXT("end"))!=End) return false;
        Branch.DurationS=End/Rate;
        if (Take->GetStringField(TEXT("group"))==TEXT("Chain"))
        {
            Branch.Destination=FName(*Take->GetStringField(TEXT("destination")));
            Branch.ResumeS=Take->GetNumberField(TEXT("destination_frame"))/Rate;
            if (!Rules.MoveTiming.Contains(Branch.Destination)) return false;
        }
        auto LoadRoot=[End](const FJsonObject& Bind,TArray<FVector2D>& Track)
        {
            for (const auto& Sample : Bind.GetArrayField(TEXT("root_cm")))
            {
                const auto& XYZ=Sample->AsArray();
                if (XYZ.Num()!=3) return false;
                Track.Add(FVector2D(-XYZ[0]->AsNumber(),-XYZ[1]->AsNumber())*.01);
            }
            return Track.Num()==End+1;
        };
        if (!LoadRoot(*Take,Branch.GuardRoot) || !LoadRoot(*Other,Branch.ForwardRoot)) return false;
    }
    for (auto& Pair : Rules.MoveTiming)
    {
        auto& Out=Pair.Value;
        FString Source=Pair.Key.ToString();
        Source.RemoveFromEnd(TEXT("_Repeat"));
        const auto& Marks=Clips->GetObjectField(Source)->GetObjectField(TEXT("markers"));
        const bool Lay=Out.ReleaseS>0;
        const float Rate=Marks->GetNumberField(TEXT("ready"))/(Lay ? Out.ClipDurationS : Out.DurationS);
        FString Key=Source.RightChop(3);
        if (!Lay) Key.LeftChopInline(2);
        if (Out.Root.IsEmpty())
        {
            Out.FumbleS=Marks->GetNumberField(TEXT("bounce"))/Rate;
            Out.ChainCancelStartS=Marks->GetNumberField(TEXT("catch"))/Rate;
            Out.ChainCancelEndS=Marks->GetNumberField(TEXT("ready"))/Rate;
            Key=Risk->GetStringField(TEXT("LegacyExitSource"));
            Source=TEXT("OB_")+Key+Source.Right(2);
        }
        else
        {
            const auto& D=Profiles->GetObjectField(Key);
            Out.FumbleS=D->GetNumberField(TEXT("FumbleS"));
            const auto& Window=D->GetArrayField(TEXT("ChainCancelS"));
            if (Window.Num()!=2) return false;
            Out.ChainCancelStartS=Window[0]->AsNumber();
            Out.ChainCancelEndS=Window[1]->AsNumber();
        }
        if (Marks->HasField(TEXT("sell"))) Out.SellS=Marks->GetNumberField(TEXT("sell"))/Rate;
        Out.BiteAtS=Out.FumbleS+Reads->GetObjectField(TEXT("BiteOffsetS"))->GetNumberField(Key);
        const float Span=Lay ? Out.LayTime : Out.DurationS;
        if (Out.FumbleS<=0 || Out.FumbleS>Span || Out.ChainCancelStartS<=0 ||
            Out.ChainCancelStartS>=Out.ChainCancelEndS || Out.ChainCancelEndS>Span+UE_KINDA_SMALL_NUMBER) return false;
        const auto& Exit=Profiles->GetObjectField(Key)->GetObjectField(TEXT("FumbleExit"));
        Out.BounceRestitution=Exit->GetNumberField(TEXT("Restitution"));
        Out.BallRadiusM=Exit->GetNumberField(TEXT("RadiusM"));
        for (const auto& Branch : Branches->Values)
        {
            const auto& Take=Branch.Value->AsObject();
            if (Take->GetStringField(TEXT("group"))!=TEXT("Fumble") || Take->GetStringField(TEXT("source"))!=Source) continue;
            Out.FumbleClip=FName(Branch.Key.ToView());
            Out.FumbleDurationS=Rules.HandleBranches.FindChecked(Out.FumbleClip).DurationS;
            const auto& Spawn=Take->GetArrayField(TEXT("spawn_cm"));
            const auto& Other=ForwardBranches->GetObjectField(Out.FumbleClip.ToString())->GetArrayField(TEXT("spawn_cm"));
            const auto& Speed=Take->GetArrayField(TEXT("velocity_mps"));
            if (Spawn.Num()!=3 || Other.Num()!=3 || Speed.Num()!=3) return false;
            Out.FumbleSpawn=FVector(-Spawn[0]->AsNumber(),-Spawn[1]->AsNumber(),Spawn[2]->AsNumber())*.01;
            Out.ForwardSpawn=FVector(-Other[0]->AsNumber(),-Other[1]->AsNumber(),Other[2]->AsNumber())*.01;
            Out.ExitMps=FVector(-Speed[0]->AsNumber(),-Speed[1]->AsNumber(),Speed[2]->AsNumber());
            Rules.FumbleClips.Add(Out.FumbleClip);
            break;
        }
        if (Out.FumbleClip.IsNone() || Out.FumbleDurationS<=0) return false;
    }
    return !Rules.MoveTiming.IsEmpty() && !Rules.HandleBands.IsEmpty();
}

template <class T> static T *Asset(FString Name)
{
    auto *P = CreatePackage(*(TEXT("/Game/Hoops/") + Name));
    P->FullyLoad();
    return NewObject<T>(P, *Name, RF_Public | RF_Standalone);
}
static bool SaveHoops(UObject *Obj)
{
    FAssetRegistryModule::AssetCreated(Obj);
    Obj->MarkPackageDirty();
    auto *P = Obj->GetOutermost();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(
        P, Obj,
        *FPackageName::LongPackageNameToFilename(P->GetName(), FPackageName::GetAssetPackageExtension()),
        Args);
}
template <class T> static T *Node(UMaterial *M, int X, int Y)
{
    auto *E = NewObject<T>(M);
    E->MaterialExpressionEditorX = X;
    E->MaterialExpressionEditorY = Y;
    M->GetExpressionCollection().AddExpression(E);
    return E;
}
// 19 Dec (director): each of the six star archetypes leads with its signature rating(s).
static bool StarArchetypeFits(const FAthleteRow& D)
{
    const FName Star=D.StarArchetype;
    if (Star=="Highflyer") return D.Finish>=80;
    if (Star=="Scorer") return D.Finish>=80 && D.Handle>=60;
    if (Star=="Sharpshooter") return D.Range>=80;
    if (Star=="Playmaker") return D.Handle>=80;
    if (Star=="Lockdown") return D.Steal>=80;
    if (Star=="Rim Protector") return D.Block>=80 && D.Power>=75;
    return false;
}
// The -Tables bake, shared with T3.Rules.BakedTableParity so the shipped tables
// are compared against exactly what a re-bake from the authored sources writes.
TArray<FString> BakeRoster(UDataTable& Roster, const FString& Json)
{
    Roster.RowStruct = FAthleteRow::StaticStruct();
    Roster.bIgnoreMissingFields = true;
    auto Problems=Roster.CreateTableFromJSONString(Json);
    // Authored counter lists use card copy. Resolve once for gameplay and parity checks.
    TMap<FString,FString> Primaries;
    for (FName Key:Roster.GetRowNames())
    {
        const auto& Row=*Roster.FindRow<FAthleteRow>(Key,TEXT("Ability keys"));
        if (Key=="james")
        {
            if (!Row.bIsBoss || Row.Id!=Key || Row.Version!=2 || Row.DisplayName!="JAMES" || Row.Archetype!="Offense" ||
                Row.StarArchetype!="Highflyer" || Row.JerseyNumber!="23" || Row.Playstyle!="Playstyle: The GOAT." ||
                Row.Power!=95 || Row.Pace!=95 || Row.Finish!=95 || Row.Handle!=75 || Row.Range!=75 || Row.Steal!=75 || Row.Block!=75 ||
                !Row.UltimatePrimary.IsEmpty() || !Row.UltimateName.IsEmpty() || !Row.UltimateClip.IsNone() || Row.UltimateCost)
                Problems.Add(TEXT("Invalid James roster profile"));
            continue;
        }
        if (Primaries.Contains(Row.UltimateName) || Row.SignatureClip.IsNone() || Row.UltimateClip.IsNone())
            Problems.Add(TEXT("Ambiguous ability or missing animation key: ")+Key.ToString());
        Primaries.Add(Row.UltimateName,Row.UltimatePrimary);
    }
    for (FName Key:Roster.GetRowNames())
    {
        auto& Row=*Roster.FindRow<FAthleteRow>(Key,TEXT("Counter list"));
        auto StarArt=[&Row](const TCHAR* Prefix)
        {
            // Lockdown retains the original padlock packages.
            const FString Suffix=Row.StarArchetype=="Lockdown" ? FString(TEXT("Stopper")) :
                Row.StarArchetype.ToString().Replace(TEXT(" "),TEXT(""));
            const FString Name=FString(Prefix)+Suffix;
            return LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/Hoops/Stars/")+Name+TEXT(".")+Name));
        };
        Row.StarBadge=StarArt(TEXT("Badge_"));
        Row.StarFloor=StarArt(TEXT("Floor_"));
        if (Row.StarArchetype.IsNone() || !Row.StarBadge || !Row.StarFloor)
            Problems.Add(TEXT("Missing star artwork for ")+Key.ToString());
        TArray<FString> Answers;
        Row.UltimateAnswers.ParseIntoArray(Answers,TEXT("|"));
        for (FString& Answer:Answers)
        {
            if (const FString* Primary=Primaries.Find(Answer)) Answer=*Primary;
            else Problems.Add(TEXT("Unknown Ultimate answer: ")+Answer);
        }
        Row.UltimateAnswers=FString::Join(Answers,TEXT("|"));
    }
    return Problems;
}
int32 BakeCourtRules(FCourtRules& Rules, const UDataTable& Roster)
{
    if (!Rules.Specials.Import())
    {
        UE_LOG(LogTemp,Error,TEXT("Invalid design/CHARGE.json or unsupported charge policy"));
        return 3;
    }
    FString Json;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Json,
                                       *(FPaths::ProjectDir() / TEXT("../design/ROUND3_TUNING.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root))
        return 3;
    auto Assign = [&](FString Name, double Value) {
        auto *Field = FindFProperty<FFloatProperty>(FCourtRules::StaticStruct(), FName(Name));
        if (!Field)
            return false;
        Field->SetPropertyValue_InContainer(&Rules, Value);
        return true;
    };
    for (auto &Entry : Root->GetObjectField(TEXT("Crossover"))->Values)
    {
        FString Key(Entry.Key.ToView());
        if (Entry.Value->Type == EJson::Array)
        {
            auto &Pair = Entry.Value->AsArray();
            if (Pair.Num() != 2 || !Assign(Key + "Start", Pair[0]->AsNumber()) ||
                !Assign(Key + "End", Pair[1]->AsNumber()))
                return 3;
        }
        else if (!Assign(Key, Entry.Value->AsNumber()))
            return 3;
    }
    if (Rules.DurationS<=0 || Rules.BreakResolveS<=0 || !ImportMoveTiming(Rules,*Root))
    {
        UE_LOG(LogTemp,Error,TEXT("Invalid crossover or MoveTiming data"));
        return 3;
    }
    if (!FTrioMotion::ReadProfiles(Rules,Rules.Trio))
    {
        UE_LOG(LogTemp,Error,TEXT("Invalid Trio TimingV2 profiles or missing locked rig"));
        return 3;
    }
    if (!ImportPolicy(Rules, Roster))
    {
        UE_LOG(LogTemp, Error, TEXT("Invalid AI_TUNING or mismatch against live rules"));
        return 4;
    }
    UE_LOG(LogTemp, Display, TEXT("Imported AI schema %d"), Rules.Schema);
    return 0;
}
#endif
UHoopsAssetsCommandlet::UHoopsAssetsCommandlet()
{
    IsClient = false;
    IsServer = false;
    LogToConsole = true;
    IsEditor = true;
}
#if WITH_EDITOR
bool UHoopsAssetsCommandlet::BakeRosterOnly()
{
    return NewObject<UHoopsAssetsCommandlet>()->Main(TEXT("RosterOnly"))==0;
}
#endif

int32 UHoopsAssetsCommandlet::Main(const FString &Params)
{
#if WITH_EDITOR
    if(Params.Contains(TEXT("Scout")))
    {
        TArray<FString> Games;
        FString Fixture=FPaths::ProjectDir()/TEXT("Build/Round6/Fixtures.txt");
        FParse::Value(FCommandLine::Get(),TEXT("-ScoutFile="),Fixture);
        // Zero runs unpaced. Positive multipliers change wall-clock pacing only.
        int32 Speed=0;
        FParse::Value(FCommandLine::Get(),TEXT("-ScoutSpeed="),Speed);
        if(Speed<0) return 1;
        if(!FFileHelper::LoadFileToStringArray(Games,*Fixture) || Games.IsEmpty()) return 1;
        for(auto& Game:Games)
        {
            TArray<FString> Fields;
            const bool Trio=Game.StartsWith(TEXT("v3,"));
            if (Trio) Game.Mid(3).ParseIntoArray(Fields,TEXT(","),false);
            else Game.ParseIntoArrayWS(Fields);
            const int Count=Trio ? 6 : 4;
            if (Fields.Num()!=Count+1 && Fields.Num()!=Count+2) return 1;
            FName Team[FMatch::MaxPlayers];
            for (int I=0;I<Count;++I) Team[I]=FName(Fields[I+1]);
            if (Trio && !FMatch::ValidTriplets(Team)) return 1;
            FMatch M;
            UE_LOG(LogTemp,Display,TEXT("AI FIXTURE %s"),*Game);
            int32 Seconds=60;
            FParse::Value(FCommandLine::Get(),TEXT("-matchlength="),Seconds);
            if(Fields.Num()==Count+2) Seconds=FCString::Atoi(*Fields.Last());
            if(Seconds<1 || Seconds>3600) return 1;
            M.Start(-1,FCString::Atoi(*Fields[0]),Team,Seconds,true,FString(),Count/2);
            M.ConfigureQuickMatch();
            M.Harness=true;
            const double StartTime=FPlatformTime::Seconds();
            for(int Frame=0;Frame<Seconds*200 && M.Phase!=EPlay::Final;++Frame)
            {
                M.Step(1.f/60,{});
                if(Speed>0)
                {
                    const double Wait=StartTime+(Frame+1)/(60.0*Speed)-FPlatformTime::Seconds();
                    if(Wait>0) FPlatformProcess::SleepNoStats(static_cast<float>(Wait));
                }
            }
            M.Audit.Summary(M);
        }
        return 0;
    }
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *(FPaths::ProjectDir() / TEXT("../design/ABILITIES_V2.json"))))
        return 1;
    auto *R = Asset<UDataTable>("DT_AbilitiesV2");
    auto Problems = BakeRoster(*R, Json);
    for (auto &Err : Problems)
        UE_LOG(LogTemp, Error, TEXT("%s"), *Err);
    if (Problems.Num() || R->GetRowMap().Num() != 26 || !R->GetRowMap().Contains("james"))
        return 2;
    TMap<FName,FString> Expected = {
        {TEXT("val_kovacs"),TEXT("PartnerMonsterDunk")},
        {TEXT("camille_laurent"),TEXT("ApexThree")},
        {TEXT("dani_reyes"),TEXT("UpAndUnder")},
        {TEXT("ji_yeon_park"),TEXT("PivotSpinDunk")},
        {TEXT("amara_okafor"),TEXT("RimCatch")},
        {TEXT("mina_takahashi"),TEXT("FacingSnatch")},
        {TEXT("soraia_vance"),TEXT("LaneCutOutlet")},
        {TEXT("freya_lindqvist"),TEXT("GateSwat")},
        {TEXT("sina_taufa"),TEXT("VerticalMonsterDunk")},
        {TEXT("ishani_menon"),TEXT("BlindGlassLob")},
        {TEXT("luana_ferraz"),TEXT("DoubleSpinFade")},
        {TEXT("tala_dizon"),TEXT("ShammgodDunk")},
        {TEXT("defne_aksoy"),TEXT("BlackoutPin")},
        {TEXT("nadege_pierre_louis"),TEXT("ChasePin")},
        {TEXT("saran_batbayar"),TEXT("CageStrip")},
        {TEXT("nour_el_sayed"),TEXT("SplitLaser")},
        {TEXT("kai"),TEXT("BlindGlassLob")},
        {TEXT("malik"),TEXT("RimCatch")},
        {TEXT("dante"),TEXT("DoubleSpinFade")},
        {TEXT("rio"),TEXT("PartnerMonsterDunk")},
        {TEXT("bo"),TEXT("CageStrip")},
        {TEXT("kenzo"),TEXT("LaneCutOutlet")},
        {TEXT("ari"),TEXT("DoubleSpinFade")},
        {TEXT("teo"),TEXT("GateSwat")},
        {TEXT("zane"),TEXT("VerticalMonsterDunk")},
    };
    for (FName Key : R->GetRowNames())
    {
        auto& D=*R->FindRow<FAthleteRow>(Key,TEXT("Schema"));
        if (Key=="james") continue; // Exact exception checked by BakeRoster.
        if (D.Version!=2 || Expected.FindRef(Key)!=D.UltimatePrimary || D.UltimatePrimary.IsEmpty() ||
            D.UltimateBudget<=0 || D.Tier3SignatureValue<=0 ||
            D.UltimateTellS!=(D.UltimatePoints ? .75f : 0.f) ||
            (D.UltimatePoints && (D.UltimateFlightS<=0 || D.UltimatePokeStartS!=.3f || D.UltimatePokeEndS!=.55f))) return 2;
        const auto& U=D.UltimateTiming;
        if (D.UltimatePrimary=="UpAndUnder" &&
            !(U.FakeStart>=0 && U.FakeStart<U.FakePeak && U.FakePeak<U.HalfSpinStart && U.HalfSpinStart<U.PivotPlant && U.PivotPlant<U.HalfSpinEnd && U.HalfSpinEnd<=U.StepThrough &&
              D.UltimateBreakHoop && U.FakePeak>=D.UltimateTellS && U.ReactionLand>0 &&
              D.UltimateRadiusM>=D.UltimateRangeM && D.UltimateMinM<D.UltimateMaxM)) return 2;
        if (D.UltimatePrimary=="PivotSpinDunk" &&
            !(U.PivotPlant>=0 && U.PivotPlant<U.SpinStart && U.SpinStart<U.SpinEnd && U.SpinEnd<U.Takeoff &&
              U.Takeoff<U.Apex && U.Apex<U.RimContact && U.RimContact==D.UltimateFlightS &&
              U.RimContact<U.RimHangEnd && U.RimHangEnd<U.Land && U.StartDistanceM>0 &&
              D.UltimateMinM<D.UltimateMaxM)) return 2;
    }
    int Attackers = 0;
    TSet<FString> Lines;
    for (FName Key : R->GetRowNames())
    {
        const auto &D = *R->FindRow<FAthleteRow>(Key, TEXT("Validate"));
        int Sum = 0, Low = 100;
        FString Line;
        for (int V : {D.Pace, D.Handle, D.Finish, D.Range, D.Steal, D.Block, D.Power})
        {
            // 19 Dec (director): the six-archetype pass spreads ratings to 26-94.
            if (V < 25 || V > 95)
                return 2;
            Low = FMath::Min(Low, V);
            Sum += V;
            Line += FString::FromInt(V);
        }
        Lines.Add(Line);
        if (Key=="james") { ++Attackers; continue; }
        if (!D.ReplacesMove.Contains(TEXT(":")) || Key != D.Id || Sum != D.RatingBudget() || Low > 45 ||
            D.SignatureUsesPerPossession != 1 || D.UltimateCost != 100 || D.SignatureCost != 30 ||
            !StarArchetypeFits(D))
            return 2;
        if (D.Archetype == "Offense")
        {
            ++Attackers;
        }
        else if (D.Archetype != "Defense")
            return 2;
    }
    if (Lines.Num() != 26 || Attackers != 14 )
        return 2;
    if (Params==TEXT("RosterOnly")) return SaveHoops(R) ? 0 : 3;
    auto *T = Asset<UDataTable>("DT_Rules");
    T->RowStruct = FCourtRules::StaticStruct();
    FCourtRules Rules;
    if (const int32 Failed = BakeCourtRules(Rules, *R))
        return Failed;
    T->AddRow("QuickMatch", Rules);
    if (!SaveHoops(R) || !SaveHoops(T))
        return 3;
    if (Params.Contains(TEXT("TablesOnly")))
        return 0;
    auto *Paint = Asset<UMaterial>("M_Paint");
    Paint->SetMaterialUsage(MATUSAGE_SkeletalMesh);
    Paint->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
    auto *Color = Node<UMaterialExpressionVectorParameter>(Paint, -400, 0);
    Color->ParameterName = "Ink";
    Color->DefaultValue = FLinearColor::White;
    Paint->GetEditorOnlyData()->EmissiveColor.Connect(0, Color);
    Paint->GetEditorOnlyData()->Specular.UseConstant = true;
    Paint->GetEditorOnlyData()->Specular.Constant = 0;
    Paint->PostEditChange();
    if (!SaveHoops(Paint))
        return 4;
    return 0;
#else
    return 1;
#endif
}


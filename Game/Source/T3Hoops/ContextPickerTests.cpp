#include "ContextPicker.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// Gameplay 9 (r13): the shared B / LT+B / AI context picker (ContextPicker.h, DRIBBLE_FEEL.md
// "AI ball handler"). 3v3: handler in slot 0, defenders in slots 3-5.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContextPickerTest,"T3.Rules.ContextPicker",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FContextPickerTest::RunTest(const FString&)
{
    using namespace SigMoves;
    FMatch Base;
    Base.Start(-1,119,nullptr,180,false,FString(),3);
    Base.Gain(0);
    Base.Live=5;
    Base.Data[0].Handle=Base.T.Drive.EliteHandle;
    const V2 Hoop=Base.Rim(0);

    // Spot: location and situation first, with a hard perimeter veto inside 3 m.
    {
        FSpotRead S;
        S.RimM=2.5f; S.Speed=7; S.Transition=S.DefenderAhead=S.OnHip=true;
        TestTrue(TEXT("Inside 3 m is never perimeter, whatever the speed or transition"),SpotOf(S)==ESpot::Rim);
        S={}; S.RimM=3.6f; S.Stationary=true; S.BackToBasket=true;
        TestTrue(TEXT("Stationary back to the basket at 3.6 m is the post"),SpotOf(S)==ESpot::Post);
        S.BackToBasket=false; S.Mismatch=true;
        TestTrue(TEXT("A mismatch posts too"),SpotOf(S)==ESpot::Post);
        S={}; S.RimM=4.2f; S.Speed=6; S.PostCatch=true; S.Mismatch=true;
        TestTrue(TEXT("A post catch feeding a big within 4.5 m"),SpotOf(S)==ESpot::Post);
        S={}; S.RimM=4.2f; S.Speed=6; S.Mismatch=true;
        TestTrue(TEXT("Moving without a post catch is not the post"),SpotOf(S)!=ESpot::Post);
        S={}; S.RimM=9; S.Transition=S.DefenderAhead=true;
        TestTrue(TEXT("Transition with a defender ahead"),SpotOf(S)==ESpot::Transition);
        S={}; S.RimM=6; S.OnHip=true;
        TestTrue(TEXT("Defender on the hip is a drive"),SpotOf(S)==ESpot::Drive);
        S={}; S.RimM=7;
        TestTrue(TEXT("Set defender outside is the perimeter"),SpotOf(S)==ESpot::Perimeter);
    }

    auto Read=[&](ESpot Spot,float Speed)
    {
        FSpotRead S;
        S.Spot=Spot; S.Speed=Speed; S.Gap=1.5f; S.Mark=3;
        S.RimM=Spot==ESpot::Rim ? 2 : Spot==ESpot::Post ? 3.5f : 7;
        return S;
    };
    auto Has=[](const TArray<FOption>& Options,EFamily F,ETake T=ETake::Auto)
    {
        return Options.ContainsByPredicate([&](const FOption& O){ return O.Family==F && (F!=EFamily::Dribble || O.Take==T); });
    };
    const ETake Perimeter[]={ETake::Quick,ETake::Between,ETake::Behind,ETake::Hesitation,ETake::Back,ETake::DoubleCross,
        ETake::InAndOut,ETake::PushCross,ETake::Sig};
    {
        const auto Rim=Valid(Base,0,Read(ESpot::Rim,.5f));
        for (ETake T : Perimeter) TestFalse(*FString::Printf(TEXT("No perimeter dribble at the rim (%s)"),TakeName(T)),Has(Rim,EFamily::Dribble,T));
        for (EFamily F : {EFamily::PostUp,EFamily::PowerDribble,EFamily::DropStep,EFamily::PumpFake,EFamily::Hook})
            TestTrue(*FString::Printf(TEXT("Rim offers %s"),FamilyName(F)),Has(Rim,F));
        TestTrue(TEXT("Rim offers the baseline spin"),Has(Rim,EFamily::Dribble,ETake::Spin));
        TestFalse(TEXT("Fadeaway is post only"),Has(Rim,EFamily::Fadeaway));

        const auto Post=Valid(Base,0,Read(ESpot::Post,.5f));
        for (ETake T : Perimeter) TestFalse(*FString::Printf(TEXT("No perimeter dribble in the post (%s)"),TakeName(T)),Has(Post,EFamily::Dribble,T));
        for (EFamily F : {EFamily::PostUp,EFamily::PowerDribble,EFamily::DropStep,EFamily::PumpFake,EFamily::UpAndUnder,EFamily::Hook,EFamily::Fadeaway})
            TestTrue(*FString::Printf(TEXT("Post offers %s"),FamilyName(F)),Has(Post,F));
        TestTrue(TEXT("Post offers the spin"),Has(Post,EFamily::Dribble,ETake::Spin));

        FMatch Below=Base;
        Below.Data[0].Handle=Base.T.Drive.EliteHandle-1;
        const auto Basic=Valid(Below,0,Read(ESpot::Perimeter,.5f));
        TestFalse(TEXT("Between requires elite handle"),Has(Basic,EFamily::Dribble,ETake::Between));
        TestTrue(TEXT("Quick remains available"),Has(Basic,EFamily::Dribble,ETake::Quick));
        const auto Out=Valid(Base,0,Read(ESpot::Perimeter,.5f));
        for (ETake T : {ETake::Quick,ETake::Hesitation,ETake::Between,ETake::Behind,ETake::Back,ETake::DoubleCross})
            TestTrue(*FString::Printf(TEXT("Perimeter offers %s"),TakeName(T)),Has(Out,EFamily::Dribble,T));
        TestTrue(TEXT("Perimeter offers the jab"),Has(Out,EFamily::Jab));
        TestFalse(TEXT("InAndOut is Sig only"),Has(Out,EFamily::Dribble,ETake::InAndOut));
        for (EFamily F : {EFamily::PostUp,EFamily::DropStep,EFamily::Hook,EFamily::Fadeaway})
            TestFalse(*FString::Printf(TEXT("No post move on the perimeter (%s)"),FamilyName(F)),Has(Out,F));

        const auto Drive=Valid(Base,0,Read(ESpot::Drive,6));
        TestTrue(TEXT("Drive: spin, euro, hesitation, finish"),Has(Drive,EFamily::Dribble,ETake::Spin) && Has(Drive,EFamily::Euro) &&
            Has(Drive,EFamily::Dribble,ETake::Hesitation) && Has(Drive,EFamily::Finish));
        TestFalse(TEXT("Drive never stops into a slow crossover"),Has(Drive,EFamily::Dribble,ETake::Quick) || Has(Drive,EFamily::Dribble,ETake::Between));
        const auto Break=Valid(Base,0,Read(ESpot::Transition,6));
        TestTrue(TEXT("Transition: speed moves"),Has(Break,EFamily::Dribble,ETake::Hesitation) && Has(Break,EFamily::Dribble,ETake::Quick));
        TestFalse(TEXT("Transition: no standing moves"),Has(Break,EFamily::Dribble,ETake::Back) || Has(Break,EFamily::Jab) ||
            Has(Break,EFamily::Dribble,ETake::Between));
    }
    // Ratings weight the choice: a stronger Power raises the post-up.
    {
        FMatch Strong=Base, Weak=Base;
        Strong.Data[0].Power=90; Weak.Data[0].Power=40;
        auto Weight=[&](const FMatch& M)
        {
            for (const auto& O : Valid(M,0,Read(ESpot::Post,.5f))) if (O.Family==EFamily::PostUp) return O.Weight;
            return 0.f;
        };
        TestTrue(TEXT("Power raises the post-up weight"),Weight(Strong)>Weight(Weak));
    }
    // Apply: a dribble presses B with its take; Sig holds LT; a post family leaves B alone.
    {
        FCommands C;
        Apply({EFamily::Dribble,ETake::Sig,1},C);
        TestTrue(TEXT("Sig is B + LT with Take Sig"),C.Pick && C.SigHeld && C.Take==ETake::Sig && C.ContextFamily==EFamily::Dribble);
        C={};
        Apply({EFamily::PumpFake,ETake::Auto,1},C);
        TestTrue(TEXT("A pump fake is a family, not B"),!C.Pick && C.Take==ETake::Auto && C.ContextFamily==EFamily::PumpFake);
    }
    // Variety: never back to back while another fits, and no option above MaxShare.
    {
        FMatch M=Base;
        FRandomStream Rolls(7);
        const FSpotRead S=Read(ESpot::Perimeter,.5f);
        int Last=-1, Repeats=0, Made=0;
        for (int K=0;K<300;++K)
        {
            const auto O=Choose(M,0,S,Rolls,[](const FOption&){ return true; });
            if (!TestTrue(TEXT("A perimeter choice exists"),O.IsSet())) break;
            FCommands C;
            Apply(*O,C);
            const int Key=FMoveLedger::Key(C.ContextFamily,C.Take);
            Repeats+=Key==Last;
            Last=Key;
            Commit(M,0,C,S);
            ++Made;
        }
        const auto& L=M.A[0].MoveLedger;
        int Most=0;
        for (int K=0;K<FMoveLedger::Keys;++K) Most=FMath::Max(Most,int(L.Count[K]));
        TestEqual(TEXT("Ledger counts every commit"),int(L.Total),Made);
        TestEqual(TEXT("No back-to-back repeat"),Repeats,0);
        TestTrue(*FString::Printf(TEXT("Most-used option at or under 35%% (%d of %d)"),Most,Made),Most<=.35f*Made+1);
        const auto Only=Choose(M,0,S,Rolls,[](const FOption& O){ return O.Family==EFamily::Jab; });
        TestTrue(TEXT("Feasible veto narrows to the only fitting option, even a repeat"),Only.IsSet() && Only->Family==EFamily::Jab);
        TestFalse(TEXT("Nothing feasible is unset"),Choose(M,0,S,Rolls,[](const FOption&){ return false; }).IsSet());
    }
    // Contact.cpp honours an AI seat's C.Take with its own flick, and arms the AI double crossover.
    for (ETake T : {ETake::Between,ETake::Hesitation,ETake::Behind,ETake::DoubleCross})
    {
        FMatch M=Base;
        M.Basics=true;
        M.Cpu[0]=true;
        M.Data[0].ReplacesMove={}; // No kit replaces the crossover slot in this fixture.
        auto& P=M.A[0];
        P.P=Hoop-V2(7,0);
        P.Face=V2(1,0);
        P.LastCross=-100;
        M.A[3].P=P.P+V2(1.5,0);
        M.A[3].Face=V2(-1,0);
        FCommands C;
        Apply({EFamily::Dribble,T,1},C);
        C.Flick=V2(0,1);
        M.Act(0,C,1.f/60);
        const FString Clip=P.MoveClip.ToString();
        const FString Want=FString(TEXT("OB_"))+TakeName(T)+TEXT("_");
        TestTrue(*FString::Printf(TEXT("AI take %s plays %s"),TakeName(T),*Clip),Clip.StartsWith(Want));
        if (T==ETake::DoubleCross)
            TestEqual(TEXT("AI double crossover arms the stick return"),int(P.StickCross),1);
        else
            TestEqual(TEXT("Other AI takes are not stick crossovers"),int(P.StickCross),0);
    }
    return true;
}
#endif

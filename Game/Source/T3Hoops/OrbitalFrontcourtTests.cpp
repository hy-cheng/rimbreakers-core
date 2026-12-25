#include "Match.h"
#include "CardState.h"
#include "HoopsData.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// 19 Dec (director, 3v3): Camille's Orbital Three has no post-catch timer, and the made-basket inbound wait
// comes first. 20 Dec (director, 3v3): it starts near or behind the 3pt line in the frontcourt: no more than
// FMatch::OrbitalInsideM (1.0 m) inside the arc or the corner line. Mid-range and the paint refuse it ("too
// close", hint "BACK OUT TO THE 3PT LINE"); the backcourt still says "backcourt". One shared check (CanUltimate
// via UltimateLaunchSpot and FMatch::OrbitalRange) for the press, card, AI and AUTO. Both test courts.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOrbitalFrontcourtTest,"T3.Ultimates.OrbitalFrontcourt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FOrbitalFrontcourtTest::RunTest(const FString&)
{
    TestEqual(TEXT("Threshold: 1.0 m inside the line"),FMatch::OrbitalInsideM,1.0);
    const FName Lineup[]={"camille_laurent","val_kovacs","luana_ferraz","amara_okafor","mina_takahashi","soraia_vance"};
    for (const TCHAR* Court:{TEXT(""),TEXT("Court_Scale85_Test")})
    {
    FMatch M;
    M.Start(0,119,Lineup,180,false,FString(Court),3);
    M.ConfigureQuickMatch();
    M.Gain(0);
    M.Live=M.ControlAt=M.Takeaway=2;
    M.Grace=0;
    M.MadePossession=M.MadeBackcourt=false;
    M.Selected=0;
    const auto& D=M.Data[0];
    if (!TestEqual(TEXT("Orbital Three kit"),D.UltimatePrimary,FString(TEXT("ApexThree")))) return false;
    const FString On=FString(*Court ? Court : TEXT("Empty arena"))+TEXT(" ");
    const V2 Hoop=M.Rim(M.Team), Axis(FMath::Sign(Hoop.X),0);
    for (int J:M.Players())
    {
        M.A[J].Cancel();
        M.A[J].Velocity={};
    }
    // Defenders out of the way at the far end; no counter decides these reads.
    for (int J:M.Opponents(0)) M.A[J].P=-Hoop+V2(0,(J-4)*2.);
    auto Put=[&](V2 At)
    {
        auto& H=M.A[0];
        H.P=M.Ball=At;
        H.Face=(Hoop-At).GetSafeNormal();
        // Long after her catch: the old 2.5 s window is gone in 3v3.
        H.Caught=D.UltimateCatchS+10.f;
        H.Meter=M.ChargeCost(0,true);
    };
    const double Line=M.ThreeLine();
    // The corner line where the court has one, else the arc itself.
    const double Corner=M.CornerThreeM>0 ? M.CornerThreeM : Line;
    const V2 Wing=V2(-Axis.X,0).GetRotated(40.);
    struct FSpot { const TCHAR* Name; V2 At; };
    const FSpot Legal[]={
        {TEXT("deep logo, just past half court"),Axis*.3},
        {TEXT("top of the key, 2 m behind the line"),Hoop-Axis*(Line+2.)},
        {TEXT("wing three"),Hoop+Wing*(Line+.5)},
        {TEXT("on the line"),Hoop-Axis*Line},
        {TEXT("top, 0.9 m inside the line"),Hoop-Axis*(Line-.9)},
        {TEXT("wing, 0.9 m inside the line"),Hoop+Wing*(Line-.9)},
        {TEXT("left corner, 0.9 m inside"),Hoop-Axis*.5+V2(0,Corner-.9)},
        {TEXT("right corner, 0.9 m inside"),Hoop-Axis*.5-V2(0,Corner-.9)}};
    for (const auto& Spot:Legal)
    {
        Put(Spot.At);
        const FString Label=On+Spot.Name+TEXT(": ");
        TestTrue(Label+TEXT("near or behind the line"),M.InFrontcourt(Spot.At) && M.OrbitalRange(Spot.At));
        TestTrue(Label+TEXT("legal (")+M.UltimateBlocker(0,{})+TEXT(")"),M.CanUltimate(0,{}));
        TestEqual(Label+TEXT("no reason"),M.UltimateBlocker(0,{}),FString());
        TestTrue(Label+TEXT("ready card and press gate"),FCardState(M,0).CanFire && M.CanFireUltimate(0,{}));
        FMatch Fire=M;
        TestTrue(Label+TEXT("commit"),Fire.Commit(0,{}) && Fire.Caller==0);
    }
    struct FRefused { const TCHAR* Name; V2 At; const TCHAR* Reason; const TCHAR* Hint; };
    const FRefused Refused[]={
        {TEXT("top, 1.1 m inside the line"),Hoop-Axis*(Line-1.1),TEXT("too close"),TEXT("BACK OUT TO THE 3PT LINE")},
        {TEXT("wing, 1.2 m inside the line"),Hoop+Wing*(Line-1.2),TEXT("too close"),TEXT("BACK OUT TO THE 3PT LINE")},
        {TEXT("left corner, 1.2 m inside"),Hoop-Axis*.5+V2(0,Corner-1.2),TEXT("too close"),TEXT("BACK OUT TO THE 3PT LINE")},
        {TEXT("mid-range"),Hoop-Axis*4.,TEXT("too close"),TEXT("BACK OUT TO THE 3PT LINE")},
        {TEXT("elbow"),Hoop-Axis*4.2+V2(0,1.8),TEXT("too close"),TEXT("BACK OUT TO THE 3PT LINE")},
        {TEXT("under the rim"),Hoop-Axis*1.2,TEXT("too close"),TEXT("BACK OUT TO THE 3PT LINE")},
        {TEXT("just behind half court"),-Axis*.3,TEXT("backcourt"),TEXT("CROSS HALF COURT")},
        {TEXT("backcourt wing"),-Hoop*.5+V2(0,4.),TEXT("backcourt"),TEXT("CROSS HALF COURT")},
        {TEXT("own baseline"),-Hoop+Axis*1.5,TEXT("backcourt"),TEXT("CROSS HALF COURT")}};
    for (const auto& Spot:Refused)
    {
        Put(Spot.At);
        const FString Label=On+Spot.Name+TEXT(": ");
        TestFalse(Label+TEXT("out of range"),M.OrbitalRange(Spot.At));
        TestFalse(Label+TEXT("illegal"),M.CanUltimate(0,{}));
        TestEqual(Label+TEXT("reason"),M.UltimateBlocker(0,{}),FString(Spot.Reason));
        TestFalse(Label+TEXT("ready card agrees"),FCardState(M,0).CanFire);
        TestEqual(Label+TEXT("HUD hint"),M.UltHint(0),FString(Spot.Hint));
        FMatch Try=M;
        TestFalse(Label+TEXT("commit refused"),Try.Commit(0,{}));
        TestTrue(Label+TEXT("charge kept"),Try.CanAfford(0,true) && !Try.Ultimate);
    }
    // After a make: the inbound wait still comes first, then the backcourt, then she fires across half court.
    {
        FMatch Made=M;
        Made.MadePossession=Made.MadeBackcourt=true;
        Made.ControlAt=Made.Live;
        Made.A[0].P=Made.Ball=-Hoop*.5;
        TestEqual(On+TEXT("Made basket: inbound wait first"),Made.UltimateBlocker(0,{}),FString(TEXT("after the inbound")));
        TestFalse(On+TEXT("Made basket: illegal"),Made.CanUltimate(0,{}));
        Made.Live=Made.ControlAt+3.f;
        TestFalse(On+TEXT("Made basket: wait over"),Made.WaitingForInbound(0));
        TestEqual(On+TEXT("Made basket: still the backcourt"),Made.UltimateBlocker(0,{}),FString(TEXT("backcourt")));
        Made.Live=Made.ControlAt+1.f;
        Made.A[0].P=Made.Ball=Axis*.3;
        TestTrue(On+TEXT("Made basket: legal once across half court"),Made.CanUltimate(0,{}));
    }
    }
    return true;
}

// 19 Dec (director): Ultimate cards describe the play, never promise it. No Ultimate description says "guaranteed".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUltimateCopyWordingTest,"T3.Ultimates.CopyWording",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUltimateCopyWordingTest::RunTest(const FString&)
{
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2"));
    if (!TestNotNull(TEXT("Roster"),Table)) return false;
    TArray<FAthleteRow*> Rows;
    Table->GetAllRows(TEXT("Ultimate copy"),Rows);
    int PublicHeroes=0;
    for (const auto* Row:Rows)
    {
        const auto& C=Row->UltimateCopy;
        // JAMES is a guest with no Ultimate and no Ultimate copy; the 25 public heroes all have both.
        if (Row->Id==FName("james"))
        {
            TestTrue(TEXT("JAMES has no Ultimate copy"),Row->UltimateName.IsEmpty() &&
                C.ShortDesc.IsEmpty() && C.LongDesc.IsEmpty() && C.UseWhen.IsEmpty());
            continue;
        }
        ++PublicHeroes;
        const FString Key=Row->Id.ToString()+TEXT(" ")+Row->UltimateName+TEXT(" ");
        TestFalse(Key+TEXT("ShortDesc"),C.ShortDesc.Contains(TEXT("guaranteed"),ESearchCase::IgnoreCase));
        TestFalse(Key+TEXT("LongDesc"),C.LongDesc.Contains(TEXT("guaranteed"),ESearchCase::IgnoreCase));
        TestFalse(Key+TEXT("UseWhen"),C.UseWhen.Contains(TEXT("guaranteed"),ESearchCase::IgnoreCase));
        TestTrue(Key+TEXT("has copy"),!C.ShortDesc.IsEmpty() && !C.LongDesc.IsEmpty() && !C.UseWhen.IsEmpty());
    }
    TestEqual(TEXT("All 25 public Ultimates"),PublicHeroes,25);
    // 20 Dec (director, 3v3): every scoring Ultimate card names its rough range (FMatch::PressAnywhere).
    int Ranged=0;
    for (const auto* Row:Rows)
    {
        if (Row->UltimatePoints<=0) continue;
        ++Ranged;
        // Orbital Three (20 Dec): near or behind the 3pt line; Ricochet and Air Mail: the offensive half.
        const bool Orbital=Row->UltimatePrimary=="ApexThree";
        const bool Half=!Orbital && FMatch::HalfCourtUltimate(Row->UltimatePrimary);
        const FString Key=Row->Id.ToString()+TEXT(" ");
        if (Row->MidrangeFade())
        {
            const FString Band=FString::Printf(TEXT("%.1f to %.1f m"),Row->UltimateMinM,Row->UltimateMaxM);
            TestTrue(Key+TEXT("LongDesc names the fade range"),Row->UltimateCopy.LongDesc.Contains(Band));
            TestTrue(Key+TEXT("UseWhen names the fade range"),Row->UltimateCopy.UseWhen.Contains(Band));
        }
        else
        {
            TestTrue(Key+TEXT("LongDesc names the range"),Row->UltimateCopy.LongDesc.StartsWith(
                Orbital ? TEXT("Range: Near or behind the 3pt line.") : Half ? TEXT("Range: Offensive half.") :
                TEXT("Range: Inside the 3pt arc."),ESearchCase::CaseSensitive));
            TestTrue(Key+TEXT("UseWhen names the range"),Row->UltimateCopy.UseWhen.Contains(
                Orbital ? TEXT("3pt line") : Half ? TEXT("offensive half") : TEXT("3pt arc")));
        }
        TestTrue(Key+TEXT("UseWhen fits the card"),Row->UltimateCopy.UseWhen.Len()<=40);
        TestTrue(Key+TEXT("LongDesc fits the card"),Row->UltimateCopy.LongDesc.Len()<=220);
    }
    TestEqual(TEXT("Fourteen scoring Ultimates"),Ranged,14);
    const auto* Camille=Table->FindRow<FAthleteRow>(FName(TEXT("camille_laurent")),TEXT("Orbital copy"),false);
    if (TestNotNull(TEXT("Camille"),Camille))
        TestTrue(TEXT("Orbital Three says near the 3pt line"),Camille->UltimateCopy.UseWhen.Contains(TEXT("3pt line")) &&
            !Camille->UltimateCopy.UseWhen.Contains(TEXT("offensive half")) &&
            Camille->UltimateTrigger.Contains(TEXT("3pt line")));
    return true;
}
#endif

#include "Match.h"
#include "CardState.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

// 19 Dec (director): RB skills and the team POWER bar are retired in 3v3. Even with a full bar and full
// Turbo, no route pays or runs a skill: Ready/CanAfford(I,false), CanSpendPower, Signature(), SpendSpecial,
// a person's RB edge through Step, or the AI. Awards fill Ultimate meters only. Ultimates are unchanged.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillsRetiredTest,"T3.Specials.SkillsRetired",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSkillsRetiredTest::RunTest(const FString&)
{
    const FName Names[]={"val_kovacs","ishani_menon","tala_dizon","amara_okafor","mina_takahashi","saran_batbayar"};
    FMatch M;
    M.Start(0,119,Names,180,false,FString(),3);
    M.ConfigureQuickMatch();
    if (!TestTrue(TEXT("Earned 3v3 economy"),M.EarnedSpecials() && M.TeamSize==3)) return false;
    TestFalse(TEXT("RB skills off by default"),M.RBSkills);
    const auto& R=M.ChargeRules();
    const int Cap=R.Signature.Cost*R.PowerSegments;
    M.Gain(0);
    M.Live=M.ControlAt=M.Takeaway=5;
    M.Grace=0;
    M.Selected=0;
    // Funded: a full POWER bar on both sides and full Turbo for everyone.
    auto Fund=[&]()
    {
        M.Economy.Power[0]=M.Economy.Power[1]=Cap;
        for (int I:M.Players()) M.A[I].Fuel=M.T.MaxTurbo;
    };
    Fund();
    for (int I:M.Players())
    {
        const FString Name=M.Data[I].Id.ToString();
        TestFalse(Name+TEXT(" not Ready"),M.Ready(I));
        TestFalse(Name+TEXT(" cannot afford a skill"),M.CanAfford(I,false));
        TestFalse(Name+TEXT(" cannot spend POWER"),M.CanSpendPower(I));
        TestFalse(Name+TEXT(" card shows no skill"),FCardState(M,I).Skill);
        FCommands C;
        C.Special=true;
        C.Move={0,1};
        TestFalse(Name+TEXT(" direct skill call does nothing"),M.Signature(I,C,1.f/60));
        TestFalse(Name+TEXT(" skill probe does nothing"),M.Signature(I,C,1.f/60,true));
    }
    M.SpendSpecial(0,false);
    M.SpendSpecial(3,false);
    TestTrue(TEXT("Direct spend takes no POWER"),M.Economy.Power[0]==Cap && M.Economy.Power[1]==Cap);
    TestTrue(TEXT("Direct spend marks no skill used"),M.A[0].Used!=M.Id && M.A[3].Used!=M.Id);

    // A person's RB edge through Step: no skill, no spend, no "NO POWER" refusal.
    int Denied=0;
    M.UI_InputDenied.AddLambda([&Denied](int32,int32){ ++Denied; });
    Fund();
    const int Grants=M.SpecialGrants[0];
    FCommands Press;
    Press.Special=true;
    Press.SpecialUp=false;
    M.Step(1.f/60,Press);
    Press.Special=false;
    Press.SpecialUp=true;
    M.Step(1.f/60,Press);
    TestEqual(TEXT("RB edge grants nothing"),M.SpecialGrants[0],Grants);
    TestEqual(TEXT("RB edge is not refused either: it is no longer an input"),Denied,0);
    TestTrue(TEXT("RB edge leaves POWER"),M.Economy.Power[0]==Cap && M.Economy.Power[1]==Cap);

    // AI on both sides with funded bars: a second of play spends nothing.
    Fund();
    for (int Frame=0;Frame<60 && M.LivePlay();++Frame) M.Step(1.f/60,{});
    TestTrue(TEXT("AI spends no POWER"),M.Economy.Power[0]==Cap && M.Economy.Power[1]==Cap);
    for (int I:M.Players()) TestTrue(M.Data[I].Id.ToString()+TEXT(" used no skill"),M.A[I].Used!=M.Id);

    // Awards no longer accrue POWER; they still fill the Ultimate meter.
    FMatch E;
    E.Start(0,119,Names,180,false,FString(),3);
    E.ConfigureQuickMatch();
    E.Gain(0);
    E.Live=20;
    E.A[1].Meter=0;
    E.Earn(1,FMatch::Assist);
    E.Earn(3,FMatch::Stop);
    TestTrue(TEXT("No POWER from awards"),E.TeamPower(0)==0 && E.TeamPower(1)==0);
    TestTrue(TEXT("Ultimate meter still fills"),E.A[1].Meter>0);
    return true;
}
#endif

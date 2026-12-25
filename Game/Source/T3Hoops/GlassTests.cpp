#include "Match.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlassSealTest, "T3.Glass.FrameSeal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGlassSealTest::RunTest(const FString&)
{
    FMatch M;
    M.Start(-1,119,nullptr,180,false,FString(),3);
    M.Phase=EPlay::Shot;
    M.Team=0;
    M.Owner=1;
    M.Passives=true;
    M.ReboundSpot=M.Rim(0);
    for (int I:M.Players()) M.A[I].P=V2(0,0);
    auto& Inside=M.A[0];
    auto& Outside=M.A[3];
    Inside.Brace=true;
    M.Data[0].Power=35;
    M.Data[3].Power=95;
    auto CheckSeal=[&](FString Label,bool Forward,bool RivalForward,bool Anchor,bool Bedrock,int Bonus)
    {
        M.ClearGlass();
        Inside.P=M.ReboundSpot+V2(.643,0);
        Outside.P=M.ReboundSpot+V2(.943,0);
        Inside.ForwardRig=Forward;
        Outside.ForwardRig=RivalForward;
        M.Data[0].ReplacesMove=Anchor ? TEXT("Seal:Anchor") : TEXT("");
        M.Data[0].Id=Bedrock ? TEXT("amara_okafor") : TEXT("val_kovacs");
        Inside.Stationary=Bedrock ? .5f : 0.f;
        const float Half=Anchor ? .04f : .06f;
        M.Glass(Half);
        const float Base=Inside.Rank;
        TestTrue(Label+TEXT(" requires the hold"),Base>0 && !Inside.Sealed);
        M.Glass(Half);
        TestTrue(Label+TEXT(" bonus at threshold"),Inside.Sealed && FMath::IsNearlyEqual(Inside.Rank-Base,float(Bonus),.0001f));
        M.Glass(.11f);
        TestTrue(Label+TEXT(" break restores exact rank"),!Inside.Sealed && Inside.Seal==0 && Inside.Rank==Base);
    };
    CheckSeal(TEXT("Forward vs guard"),true,false,false,false,26);
    CheckSeal(TEXT("Forward vs forward"),true,true,false,false,20);
    CheckSeal(TEXT("Guard vs forward"),false,true,false,false,20);
    CheckSeal(TEXT("Guard vs guard"),false,false,false,false,20);
    CheckSeal(TEXT("Anchor"),true,false,true,false,30);
    CheckSeal(TEXT("Planted Bedrock"),true,false,false,true,32);

    M.ClearGlass();
    Inside.Stationary=0;
    Inside.P=M.ReboundSpot+V2(1.2,0);
    Outside.P=M.ReboundSpot+V2(1.5,0);
    M.Glass(.12f);
    TestTrue(TEXT("1.2 m still eligible"),Inside.Sealed && Inside.Rank>0);
    Inside.P=M.ReboundSpot+V2(1.201,0);
    M.Glass(.01f);
    TestTrue(TEXT("Beyond 1.2 m loses eligibility"),!Inside.Sealed && Inside.Rank<0);
    return true;
}
#endif

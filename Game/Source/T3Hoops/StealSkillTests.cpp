#include "StealSkills.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStealSkillTest,"T3.Defense.StealSkills",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStealSkillTest::RunTest(const FString&)
{
    FName Names[]={"val_kovacs","ji_yeon_park","dani_reyes","mina_takahashi","soraia_vance","sina_taufa"};
    for (int Side:{0,1})
    {
        if (Side) for (int I=0;I<3;++I) Swap(Names[I],Names[I+3]);
        for (int Lane:{0,1})
        {
            FMatch Base;
            Base.Start(-1,119,Names,180,false,FString(),3);
            Base.ConfigureQuickMatch();
            const int H=Base.First(Side),D=Base.First(1-Side)+Lane;
            Base.Gain(H);
            Base.Live=5;
            const V2 In=Base.Rim(Side).GetSafeNormal();
            for (int I:Base.Players())
                Base.A[I].P=Base.A[I].Prev={double(I),5};
            Base.Data[D].Steal=Base.Data[H].Handle;
            Base.A[H].P=Base.A[H].Prev=-In*3;
            Base.A[D].P=Base.A[D].Prev=Lane ? V2::ZeroVector : -In*1.4;
            Base.A[D].Face=-In;
            // The RB steal skills (Rush/Slide) retired 19 Dec with team POWER; their timed trial went with them.
            if (Lane)
            {
                TestFalse(TEXT("RB skill retired"),Base.Signature(D,FCommands{},1.f/60));
                continue;
            }
            {
                TestFalse(TEXT("Late arrival beyond reach"),Base.CanPoke(D,Base.A[H].P,0,true));
                Base.Phase=EPlay::Tell;
                Base.Elapsed=Base.Data[H].UltimatePokeStartS;
                Base.A[H].Face=In;
                Base.Ball=Base.A[H].P+In*.8;
                Base.A[D].P=Base.A[H].P+In*1.1;
                TestFalse(TEXT("Long tell poke"),Base.CanPoke(D,Base.A[H].P));
                Base.A[D].P=Base.A[H].P+In*.9;
                TestTrue(TEXT("Close tell poke"),Base.CanPoke(D,Base.A[H].P));
                Base.ManualUltimate=true;
                Base.Caller=H;
                TestFalse(TEXT("Ordinary reach cannot cancel a manual Ultimate"),Base.CanPoke(D,Base.A[H].P));
                Base.ManualUltimate=false;
                Base.A[D].Face=In;
                Base.A[D].P=Base.A[H].P-In*.75;
                TestFalse(TEXT("No reach through a tell from behind"),Base.CanPoke(D,Base.A[H].P));
                TestFalse(TEXT("Forecast respects the same pocket"),Base.CanPoke(D,Base.A[H].P,1.f/60));

                Base.Phase=EPlay::Carry;
                Base.Dribbling=false;
                auto& Handler=Base.A[H];
                auto& Guard=Base.A[D];
                Handler.Caught=.06f;
                Handler.Exposed=.25f;
                Guard.P=Handler.P-In*1.25;
                Base.Ball=Handler.P+In*.38;
                TestFalse(TEXT("A reachable back is not a reachable catch"),Base.CanPoke(D,Handler.P));
                Guard.P=Handler.P+In*.9;
                Guard.Face=-In;
                TestTrue(TEXT("Catch is exposed on the ball side"),Base.CanPoke(D,Handler.P));
                Handler.MoveClip="OB_Quick_L";
                Handler.CrossAge=Base.MoveTiming(Handler.MoveClip).FirstExposureSStart+.001f;
                Handler.GuardState.Burst=true;
                Handler.Exposed=0;
                Guard.Victim=H;
                Base.Ball=Handler.P-In*.75;
                TestFalse(TEXT("A paid drive still requires contact"),Base.CanPoke(D,Handler.P));
                Base.Ball=Handler.P+In*.38;
                Base.Z=1;
                TestTrue(TEXT("A close defender can challenge the live move"),Base.CanPoke(D,Handler.P));
                Base.Data[H].Handle=99;
                Base.Data[D].Steal=40;
                Base.Steal(D);
                TestTrue(TEXT("A paid move keeps the handle check"),Base.Owner==H && Guard.Whiff>0);
            }
        }
    }
    return true;
}
#endif

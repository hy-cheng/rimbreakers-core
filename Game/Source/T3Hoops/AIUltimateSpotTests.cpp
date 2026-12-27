#include "roster/roster.h"
#include "AIUltimateSpot.h"
#include "fixture.h"

CORE_TEST(FAIUltimateSpotTest, "T3.Policy.Three.UltimateSpot")
bool FAIUltimateSpotTest::RunTest(const FString &)
{
    using namespace HoopsAI;
    for (const TCHAR *Court : {TEXT(""), TEXT("Court_Scale85_Test")})
    for (int Side : {0,1})
    {
        const FName Draft[] = {"tala_dizon","ishani_menon","val_kovacs",
                               "amara_okafor","mina_takahashi","soraia_vance"};
        FName Lineup[6];
        for (int J=0; J<6; ++J) Lineup[(J+3*Side)%6] = Draft[J];
        FMatch M;
        M.Start(-1,119,Lineup,180,true,FString(Court),3);
        RimRoster::Deal(M);
        M.ConfigureQuickMatch();
        const int H = M.First(Side);
        M.Gain(H);
        const V2 Hoop = M.Rim(Side);
        for (const V2 From : {Hoop-Unit(Hoop)*9., Hoop+V2(0,7), Hoop-V2(0,7)})
        {
            for (int I=H; I<H+3; ++I)
            {
                const V2 At = UltimatePocket(M,I,From);
                M.A[I].P = At;
                TestTrue(TEXT("Outside setup becomes a legal launch spot"),
                    M.UltimateLaunchSpot(I) && M.UltimateNear(I,Gap(At,Hoop)) &&
                    M.InsideDunkArc(At) && M.Bound(At)==At);
            }
        }
        const V2 Catch = InsideArcTarget(M,Hoop+V2(0,8),M.T.Decision.ArrivalM);
        TestTrue(TEXT("Lob runner clears the corner line"),M.InsideDunkArc(Catch));

        const FMatch::FShotSetup Setup{};
        auto Card=*RimRoster::Card(M,H,"luana_ferraz");
        using A=FUltimateActivation;
        Card.UltimateActivation={A::EPossession::Offense,A::ERole::Ballhandler,A::EZone::InsideArc,2.5f,8.f};
        if (!TestTrue(TEXT("Equip shot setup"),RimRoster::Equip(M,H,&Card,&Setup))) return false;
        for (V2 Ray : {-Unit(Hoop), V2(0,1), V2(0,-1)})
        {
            const double Limit=Ray.Y && M.CornerThreeM>0 ? M.CornerThreeM : M.ThreeLine();
            M.A[H].P=Hoop+Ray*(Limit-.02);
            TestTrue(TEXT("Shot setup just inside"),M.UltimateLaunchSpot(H));
            M.A[H].P=Hoop+Ray*(Limit+.02);
            TestFalse(TEXT("Shot setup outside"),M.UltimateLaunchSpot(H));
            M.A[H].P=UltimatePocket(M,H,M.A[H].P);
            TestTrue(TEXT("AI finds inside setup"),M.UltimateLaunchSpot(H));
        }
    }
    return true;
}

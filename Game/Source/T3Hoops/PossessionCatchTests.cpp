#include "CourtControls.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrioPossessionCatch,"T3.Trio.Controls.PossessionCatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTrioPossessionCatch::RunTest(const FString&)
{
    constexpr float Dt=1.f/60;
    enum class ESource { Board, Steal, Pick, Loose, Inbound };
    for (int Side:{0,1})
    for (auto Source:{ESource::Board,ESource::Steal,ESource::Pick,ESource::Loose,ESource::Inbound})
    for (bool Behind:{false,true})
    {
        FMatch M;
        M.Start(Side,119,nullptr,180,false,FString(),3);
        const int I=M.First(Side);
        M.Gain(M.First(1-Side));
        M.Live=4;
        const double Sign=Side ? 1. : -1.;
        const V2 Out=(Source==ESource::Board || Source==ESource::Inbound) ? V2(Sign,0) : V2(0,Sign);
        const V2 Along(-Out.Y,Out.X);
        FCameraBasis View;
        View.Yaw=Behind ? (Side ? 0. : -180.) : -90.;
        FCourtInput Device;
        FCommands Held;
        Held.Move=Out.GetRotated(-View.Yaw-90.);
        auto Before=Held;
        Device.Decode(M,I,Before,Dt,false,View);
        if (Source==ESource::Inbound)
        {
            M.NextReceiver=I;
            M.Restart(Side,true);
        }
        else if (Source==ESource::Board || Source==ESource::Loose)
        {
            M.Phase=EPlay::Loose;
            M.RimHit=Source==ESource::Board;
        }
        else M.Phase=Source==ESource::Pick ? EPlay::Pass : EPlay::Carry;
        for (int J:M.Players()) M.A[J].P={0.,double(J)-3.};
        auto& P=M.A[I];
        const V2 Start=M.Bound(Out*100.)-Out*.005;
        P.P=P.Prev=Start;
        P.Velocity=Out*5.+Along;
        if (Source==ESource::Board) M.Secure(I);
        else M.Gain(I);
        TestTrue(TEXT("Ownership changes without carrying outward momentum"),
            M.ProtectCatch(I) && M.Selected==I && P.P==Start &&
            FMath::Abs(P.Velocity|Out)<.001 && (P.Velocity|Along)>.9);
        M.MoveBy(I,Out*.2+Along*.04,.25);
        TestTrue(TEXT("Catch step slides along line"),P.P.Equals(Start+Along*.04,1.e-5));
        for (int N=1;N<=39;++N)
        {
            M.Live=4.f+N*Dt;
            if (Behind) View.Yaw+=6.;
            auto C=Held;
            Device.Decode(M,I,C,Dt,false,View);
            if (!TestTrue(TEXT("Held heading follows visible court"),C.Move.Equals(View.World(Held.Move),.0001))) return false;
            C.Move=Out;
            M.Act(I,C,Dt);
            if (!TestTrue(TEXT("Outward hold stays on court through 650 ms"),
                M.ProtectCatch(I) && P.P==M.Bound(P.P) && M.Owner==I && M.Team==Side &&
                (P.Velocity|Out)<.001)) return false;
        }
        M.Live=4.651f;
        TestFalse(TEXT("Protection expires"),M.ProtectCatch(I));
        for (int N=0;N<20 && M.Phase==EPlay::Carry;++N)
        {
            FCommands Walk;
            Walk.Move=Out;
            M.Act(I,Walk,Dt);
        }
        TestTrue(TEXT("Walking out after grace gives opponents the inbound"),
            M.Phase==EPlay::Inbound && M.Team==1-Side);
    }
    FMatch Pass;
    Pass.Start(0,119,nullptr,180,false,FString(),3);
    Pass.Gain(0);
    Pass.Phase=EPlay::Pass;
    Pass.Gain(1);
    TestFalse(TEXT("Same-side pass cannot renew boundary protection"),Pass.ProtectCatch(1));
    return true;
}
#endif

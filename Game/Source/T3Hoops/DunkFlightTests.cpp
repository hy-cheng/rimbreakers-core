#include "DunkFlight.h"
#include "TakeoffRipple.h"
#include "StealPulse.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDunkFlightTest,"T3.Rules.DunkFlight",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDunkFlightTest::RunTest(const FString&)
{
    int Cases=0;
    auto Verify=[&](const FMatch& M)
    {
        ++Cases;
        const auto Flight=DunkFlight::Path(M);
        const double Span=Flight.Contact-Flight.Takeoff;
        if (!TestTrue(TEXT("Positive flight"),Span>0)) return;
        const auto Hoop=M.Rim(M.Team);
        const V2 Plant=Hoop-Hoop.GetSafeNormal()*Flight.Distance;
        const double A=Flight.Vertex();
        const double Apex=Flight.Marker>Flight.Takeoff ? Flight.Marker : Flight.Takeoff+Span*A;
        const double Original=Flight.Rim+(DunkFlight::BoardTopM-.15-Flight.Rim)*(1.-.78*FMath::Exp(-Flight.Distance/2.7));
        TestTrue(TEXT("One foot higher at the apex"),FMath::Abs(Flight.Top()-Original-.3048)<.0001);
        TestTrue(TEXT("Takeoff stays grounded"),FMath::Abs(Flight.Lift(Flight.Takeoff))<.0001);
        TestTrue(TEXT("Vertex at marked apex"),FMath::Abs(Flight.Height(Apex)-Flight.Top())<.0001);
        TestTrue(TEXT("Contact at rim"),Flight.Point(Plant,Hoop,Flight.Contact).Equals(FVector(Hoop,M.T.RimHeight),.0001));
        double Prev=-1;
        for (int J=0;J<=240;++J)
        {
            const double T=Flight.Takeoff+Span*J/240.;
            const auto P=Flight.Point(Plant,Hoop,T);
            const double X=Flight.Progress(T);
            const double Z=Flight.Top()-(Flight.Top()-Flight.Start)*FMath::Square((X-A)/A);
            if (!(X>=Prev && P.Z<=DunkFlight::DunkCeilingM && FMath::Abs(Z-P.Z)<.0001 &&
                FMath::Abs(P.X)<=FMath::Abs(Hoop.X)+.0001))
            {
                AddError(FString::Printf(TEXT("Invalid parabola case %d frame %d"),Cases,J));
                break;
            }
            Prev=X;
            if (J>0 && J<240)
            {
                constexpr double H=.00001;
                const FVector Left=P-Flight.Point(Plant,Hoop,T-H);
                const FVector Right=Flight.Point(Plant,Hoop,T+H)-P;
                if ((Left-Right).Size()/H>.1) { AddError(TEXT("Flight velocity kink")); break; }
            }
        }
    };
    FMatch Base;
    Base.Start(-1,119,nullptr,180,true,FString(),3);
    Base.ConfigureQuickMatch();
    Base.Gain(0);
    for (int K=-1; K<PowerDunks::Count || PowerDunks::Timing(K); ++K)
    for (bool Rig : {false,true})
    {
        auto M=Base;
        auto& H=M.A[0];
        H.ForwardRig=Rig;
        const auto* Track=PowerDunks::Timing(K);
        H.P=M.Rim(0)-V2(Track ? FMath::Min(Track->RimM,5.85) : 2.5,0);
        H.Finish=K<0 ? EFinish::Lay : EFinish::Power;
        M.Launch(0,false,K);
        Verify(M);
        for (int J=0;J<=240;++J)
        {
            const float U=J/240.f;
            M.Elapsed=U*M.Duration;
            const auto Ball=M.Arc(M.Origin,M.Goal,U,true,false,false);
            if (!(Ball.Z<=DunkFlight::DunkCeilingM && FMath::Abs(Ball.X)<=FMath::Abs(M.Goal.X)+.398 &&
                M.Height(0)+M.T.Hand<=DunkFlight::DunkCeilingM+.001))
            {
                AddError(FString::Printf(TEXT("Gameplay flight exceeds dunk envelope clip %d frame %d"),K,J));
                break;
            }
        }
        M.Elapsed=0;
        M.PosterLocked=true;
        Verify(M);
        if (Track)
        {
            M.PosterLocked=false;
            M.Alley.Index=K;
            M.Alley.Apex=Track->Apex;
            M.Alley.Reaction=.1f;
            M.Alley.BurstEnd=H.P+V2(.7,0);
            Verify(M);
            TestTrue(TEXT("Oop uses burst plant"),FMath::Abs(DunkFlight::Path(M).Distance-(V2::Distance(H.P,M.Rim(0))-.7))<.001);
        }
    }
    {
        auto M=Base;
        for (auto& P:M.A) { P.Cancel(); P.Fuel=M.T.MaxTurbo; }
        M.A[0].P=M.Rim(0)-V2(4.8,3);
        M.A[1].P=M.Rim(0)-V2(4.2,0);
        M.Data[1].Finish=85; // Keep the open-lob receiver eligible across roster changes.
        for (int J:M.Opponents(0)) M.A[J].P=M.Rim(0)-V2(1,4);
        const auto Plan=M.SolveAlleyOop(0,{},1);
        if (!TestTrue(TEXT("Open lob"),Plan.Valid())) return false;
        M.LaunchAlleyOop(0,1,Plan);
        TestTrue(TEXT("Forecast meets gameplay catch"),Plan.Catch.Equals(M.Alley.Catch,.0001));
        TestTrue(TEXT("Fixed rim feed keeps its grip"),Plan.RimFeed() && DunkFlight::Path(M).RimFeed &&
            FMath::Abs(M.Alley.Catch.Z-3.26)<.0001);
        for (int J=0;J<=240;++J)
        {
            const float U=J/240.f;
            const auto Lob=Plan.At(Plan.Apex*U,M.AlleyRules.GravityMps2);
            const auto Relay=DunkFlight::Relay(Plan.Release,Plan.Catch,U);
            if (Lob.Z>DunkFlight::BoardTopM || Relay.Z>DunkFlight::BoardTopM)
            {
                AddError(TEXT("Relay or lob overshoots"));
                break;
            }
        }
    }
    for (const FName Id : {FName("ji_yeon_park"),FName("val_kovacs"),FName("dani_reyes"),
        FName("sina_taufa"),FName("tala_dizon"),FName("ishani_menon"),FName("nour_el_sayed")})
    {
        FMatch M;
        const FName Names[]={Id,"freya_lindqvist","camille_laurent","mina_takahashi","amara_okafor","soraia_vance"};
        M.Start(-1,119,Names,180,true,FString(),3);
        M.ConfigureQuickMatch();
        M.Gain(0);
        M.Live=M.ControlAt=M.Takeaway=2;
        M.A[0].Meter=M.ChargeCost(0,true);
        auto& H=M.A[0];
        const auto Rim=M.Rim(0);
        // 3v3 arc cap (19 Dec): every Ultimate launch spot is inside the arc; Air Mail throws from the frontcourt.
        H.P=Id=="nour_el_sayed" ? V2(2,0) : Rim-V2(Id=="tala_dizon" ? 5.95 : Id=="ishani_menon" ? 5.5 : 5.85,0);
        H.Face=V2(1,0);
        H.Caught=0;
        M.Ball=H.P;
        M.A[1].P=Rim-V2(2,0);
        M.A[2].P=Rim-V2(3,1);
        M.A[3].P=H.P+V2(.9,.6);
        M.A[4].P=H.P+V2(.9,-.6);
        M.A[5].P=Rim-V2(2,2);
        if (!TestTrue(Id.ToString(),M.Commit(0,H.Face))) continue;
        if (M.LegendaryFrozen()) M.Step(M.LegendaryDurationS,{});
        M.Travel(M.Duration);
        if (!TestTrue(TEXT("Ultimate launches"),M.Phase==EPlay::Dunk)) continue;
        Verify(M);
        TestEqual(TEXT("No canvas ghost"),M.After,0.f);
        const float Plant=float(DunkFlight::Path(M).Takeoff);
        M.Elapsed=Plant-.01f;
        TestTrue(TEXT("No gather ripple"),TakeoffRipple::Age(M)<0);
        M.Elapsed=Plant+.05f;
        TestTrue(TEXT("Ripple follows dunker takeoff"),FMath::IsNearlyEqual(TakeoffRipple::Age(M),.05,.001));
        TestTrue(TEXT("Expands"),TakeoffRipple::Radius(.6)>TakeoffRipple::Radius(.1));
        int Lines=0;
        StealPulse::FCanvasLines(M).Draw([&]{ ++Lines; });
        TestEqual(TEXT("No Ultimate canvas strokes"),Lines,0);
        M.Elapsed=Plant+float(TakeoffRipple::Duration)+.01f;
        TestTrue(TEXT("Wave ended"),TakeoffRipple::Age(M)>=TakeoffRipple::Duration);
        M.Ultimate=false;
        TestTrue(TEXT("No ordinary dunk wave"),TakeoffRipple::Age(M)<0);
    }
    TestTrue(TEXT("Short arc below long arc"),DunkFlight::Peak(3.05,.6)<DunkFlight::Peak(3.05,6.));
    UE_LOG(LogTemp,Display,TEXT("DUNK_FLIGHT 3v3 cases=%d top=%.3f"),Cases,DunkFlight::DunkCeilingM);
    return true;
}
#endif

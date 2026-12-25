#include "CourtHeadroom.h"
#include "DunkFlight.h"
#include "Hoops.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"

void FCourtHeadroom::Read(const FString& ArenaSection)
{
    auto ReadFloat = [&](const TCHAR* Key, float& Value, float Low, float High)
    {
        GConfig->GetFloat(TEXT("Broadcast"), Key, Value, GGameIni);
        GConfig->GetFloat(*ArenaSection, Key, Value, GGameIni);
        Value = FMath::Clamp(Value, Low, High);
    };
    ReadFloat(TEXT("AirTop"), Top, .12f, .30f);
    ReadFloat(TEXT("AirHudTop"), HudTop, Top, .36f);
    ReadFloat(TEXT("AirCountdownTop"), CountdownTop, HudTop, .45f);
    ReadFloat(TEXT("AirLookAheadS"), LookAheadS, .20f, .65f);
    ReadFloat(TEXT("AirRiseOmega"), RiseOmega, 8, 25);
    ReadFloat(TEXT("AirReturnOmega"), ReturnOmega, 4, 16);
    ReadFloat(TEXT("AirBackRatio"), BackRatio, 0, 2);
}

void FCourtHeadroom::Advance(double Target, double Dt)
{
    if (Dt <= 0) return;
    const double W = Target > Lift ? RiseOmega : ReturnOmega;
    const double X = Lift-Target;
    const double Decay = FMath::Exp(-W*Dt);
    const double Temp = (Velocity+W*X)*Dt;
    const double Next = (X+Temp)*Decay;
    // When the moving target reverses past us, stop at it instead of ringing.
    if (X*Next <= 0)
    {
        Lift = Target;
        Velocity = 0;
        return;
    }
    Lift = Target+Next;
    Velocity = (Velocity-W*Temp)*Decay;
}

FVector ACourtHUD::AirCameraEye(FVector Base, float Dt)
{
    int32 Width = 0, Height = 0;
    PlayerOwner->GetViewportSize(Width, Height);
    const double Aspect = Width > 0 && Height > 0 ? double(Width)/Height : 16./9.;
    FCourtProjection View(Base, PitchDeg, FovDeg, Aspect);
    if (CountdownAtlas)
        View.Countdown = 1-FMath::SmoothStep(10.f,10.f+Headroom.LookAheadS,M.Time);
    const bool Dunk = M.Phase == EPlay::Dunk;
    const bool Flight = Dunk || M.Phase == EPlay::Shot;
    const auto& P = M.A[M.Owner];
    const bool Special = M.Ultimate && M.IsPlayer(M.Caller);
    const bool Active = Flight || Special || M.StopLeft > 0 || P.Hold || P.Lay || P.Air ||
                        P.Landing || P.FinishLift > .05f || VisualBall.Z > 2.45;
    double Target = 0;
    FVector Highest = VisualBall + FVector(0,0,.13);
    auto Include = [&](FVector Point)
    {
        if (View.Required(Point,Headroom) > View.Required(Highest,Headroom)) Highest = Point;
    };
    if (Active)
    {
        for (int I:M.Players())
        {
            if (I != M.Owner && !Special && !Dunk && !M.StopLeft && !M.A[I].Air && M.A[I].FinishClip.IsNone()) continue;
            auto* Body = Players[I].Get();
            Include(Body->GetSocketLocation("head")*.01 + FVector(0,0,.28));
            for (FName Grip : {FName("ball_socket_l"), FName("ball_socket_r")})
                Include(Body->GetSocketLocation(Grip)*.01 + FVector(0,0,.13));
        }
        Target = View.Required(Highest,Headroom);
    }

    // Sample the simulation's actual flight, including the authored socket path.
    // Fade predictions into the far end of the horizon to avoid a step on takeoff.
    auto Predict = [&](FVector Point, double Ahead)
    {
        const double Weight = 1-FMath::SmoothStep(.58*Headroom.LookAheadS,double(Headroom.LookAheadS),Ahead);
        Target = FMath::Max(Target, Weight*View.Required(Point+FVector(0,0,.23),Headroom));
    };
    if (Flight && M.Duration > 0)
    {
        const auto& D = M.Data[Special ? M.Caller : M.Owner];
        const auto* Track = Dunk && !Special ? M.DunkTrack() : nullptr;
        auto Forecast = [&](float At)
        {
            const double Ahead = At-M.Elapsed;
            if (Ahead < 0 || Ahead > Headroom.LookAheadS || At > M.Duration) return;
            const float U = At/M.Duration;
            if (Special && D.UltimatePrimary == "ApexThree")
            {
                const float Leap = At-(M.Duration-D.UltimateFlightS);
                if (Leap < 0) return;
                const V2 Spot = M.OrbitalSpot();
                Predict(M.OrbitalBall(At),Ahead);
                Predict(FVector(Spot,2.4+M.OrbitalLift(At)),Ahead);
                return;
            }
            const FVector BallAt = Dunk || Special ? M.Arc(M.Origin,M.Goal,U,Dunk,M.Scoop,M.Bank) : M.ShotPoint(U);
            if (Track)
            {
                const FVector Feet = Track->World(M.DunkStart,M.DunkDir,P.ForwardRig,At)
                    + FVector((M.Origin-M.DunkStart)*Track->OriginWeight(At)+M.DunkEntryOffset(At),0);
                Predict(FVector(V2(Feet),DunkFlight::Path(M).Height(At)),Ahead);
            }
            else if (Dunk)
            {
                const double Rise=DunkFlight::Path(M).Lift(At);
                const V2 From = Special && M.Caller != M.Owner ? M.FeedSpot : M.Origin;
                Predict(FVector(FMath::Lerp(From,M.Goal,Special ? FMath::SmoothStep(0.f,1.f,U) : U),M.T.Hand+Rise),Ahead);
            }
            Predict(BallAt,Ahead);
        };
        if (Track) Forecast(Track->Apex);
        for (int I=1; I<=12; ++I) Forecast(M.Elapsed+Headroom.LookAheadS*I/12);
    }
    else if (M.Phase == EPlay::Carry && P.Hold && !P.Lay)
    {
        // A buzzer beater can leave the hand well before the perfect marker.
        // Anticipate the same release socket that Shoot() will use.
        const float Deadline = FMath::Min(M.Time,M.Clock);
        const float UntilRelease = FMath::Max(0.f,FMath::Min(M.ShotTarget(M.Owner)-P.Hold,Deadline-.05f));
        const FVector Socket = M.ReleaseOffset(M.Owner,P.Finish==EFinish::Fade ? EFinish::Fade : EFinish::Jumper);
        Predict(FVector(P.P,M.T.Hand)+Socket+FVector(0,0,.24),UntilRelease);
        if (Deadline < Headroom.LookAheadS && M.T.ShotTime > 0)
        {
            const float U = .12f/M.T.ShotTime;
            Predict(M.Arc(P.P,M.Rim(M.Team),U,false,false,false)+Socket*(1-U), UntilRelease+.12f);
        }
    }
    Headroom.Advance(Target,Dt);
    if (TraceCamera && Active)
        UE_LOG(LogTemp,Display,TEXT("CAM AIR live=%.4f z=%.3f top=%.4f safe=%.3f lift=%.4f target=%.4f"),
            M.Live,Highest.Z,View.ScreenY(Highest,Headroom),View.Margin(Highest,Headroom),Headroom.Lift,Target);
    return View.Position(Headroom);
}

#pragma once
#include "CoreMinimal.h"

enum class EOopDecision : uint8 { Pass, Oop, PosterOop };

struct FAlleyOopRules
{
    int LongLobRating=85;
    float MinStartM=2.0f;
    float MaxStartM=8.f, MaxCatchM=4.5f;
    float TurboCost=25.0f;
    float BasePct=50.0f;
    float RatingMid=50.0f;
    float FinishPct=0.5f;
    float HandlePct=0.5f;
    float StandingPct=35.0f;
    float PosterNarrowScale=.85f, PosterWideScale=.50f;
    float BlockWindowS=0.08f;
    float RipReachM=0.35f;
    float RepeatPct=10.0f;
    float RepeatWindowS=10.0f;
    float MinCatchPct=15.f;
    float MaxCatchPct=95.f;
    float StumbleS=0.32f;
    float LaneRadiusM=0.68f;
    float ReactionS=.12f, BurstMps=8.5f, FaceGuardM=1.5f, PathM=1.f, GatherMaxM=7.5f, RunInGatherM=5.7f;
    float MaxLobMps=15.0f;
    float GravityMps2=10.0f;
    float MinLeadS=0.15f;
    float BlockLiftM=1.85f;
    float LayerRate=1.f;
    float MissDriftM=0.85f;
    float Points=2.0f;

    TArray<FString> TwoHand, LeftHand;
    void Load();
};

struct FAlleyLayer
{
    const TCHAR* Clip;
    int Mask, FPS, Marker;
    TArray<float> Weight;
};

// Indexed by defender slot (athlete index within team). Delay is additional
// reaction time after perception. Hold stays grounded at the observed spot.
enum class EAlleyRead : uint8 { Auto, Hold, Apex, Rim };
struct FAlleyDefense
{
    EAlleyRead Read[3]={EAlleyRead::Auto,EAlleyRead::Auto};
    float DelayS[3]={};
};

enum class EAlleyProbe : uint8 { Off, Running, Ripped, Blocked };

struct FAlleyOopPlan
{
    int Index=INDEX_NONE, Grip=0, PosterMark=INDEX_NONE;
    float Reaction=0;
    FVector2D BurstEnd{}, RunStart{}, Hoop{};
    float FlightSeconds=0, PlantFraction=0, ContactS=0, PlantS=0, RimZ=0;
    bool RimFeed() const { return ContactS>0; }
    void SetFeed(FVector2D Start,FVector2D Basket,float Height,float Plant,float Contact);
    FVector Reach(double Time) const;
    FVector Carry(double Time) const;
    FVector Projectile(double Fraction) const;
    // Keep the authored flight from the apex onward. During the gather the
    // receiver reacts, drives to the plant, then joins the authored root.
    FVector2D Root(FVector2D Start,FVector2D Authored,double At,double Plant) const
    {
        if (RimFeed())
        {
            const FVector2D Behind=(FVector2D(Catch)-Hoop).GetSafeNormal()*.38;
            if (At<PlantS) return FMath::Lerp(RunStart,BurstEnd,At/PlantS);
            if (At<Apex) return FMath::Lerp(BurstEnd,FVector2D(Catch)+Behind,(At-PlantS)/(Apex-PlantS));
            return FMath::Lerp(FVector2D(Catch)+Behind,Authored,FMath::SmoothStep(double(Apex),double(ContactS),At));
        }
        if (At>=Apex || Reaction<=0) return Authored;
        if (At<=Reaction) return Start;
        if (At<Plant) return FMath::Lerp(Start,BurstEnd,(At-Reaction)/(Plant-Reaction));
        return FMath::Lerp(BurstEnd,Authored,FMath::SmoothStep(Plant,double(Apex),At));
    }
    FVector GripOffset{};
    const FAlleyLayer& Layer(float Time,float Rate,float& Age,float& Weight) const;
    FVector Flight(float Time,const FAlleyOopRules& Rules,FVector Original) const;
    FVector Release{}, Catch{};
    float Apex=0, Chance=0, ScreenedChance=0;
    // Apex and poses use clip seconds. Slow only the pass up to contact,
    // preserving the grip and the original post-catch finish.
    bool HumanCut=false;
    bool ScreenFlight=false;
    float FlightRate=1, RipBonusM=0;
    // Map the physical run and jump separately onto the take's plant marker.
    float Fraction(float Age) const
    {
        if (!RimFeed()) return Age/Apex;
        return Age<PlantS ? PlantFraction*Age/PlantS :
            PlantFraction+(1-PlantFraction)*(Age-PlantS)/(Apex-PlantS);
    }
    float ToCatch(float Age=0) const
    {
        return Age<Apex ? (1-Fraction(Age))*(RimFeed() ? FlightSeconds : Apex/FlightRate) : Apex-Age;
    }
    float Advance(float Age,float Dt) const
    {
        if (Age>=Apex) return Age+Dt;
        if (RimFeed() && Dt<ToCatch(Age))
        {
            const float U=Fraction(Age)+Dt/FlightSeconds;
            return U<PlantFraction ? PlantS*U/PlantFraction :
                PlantS+(Apex-PlantS)*(U-PlantFraction)/(1-PlantFraction);
        }
        const float Remaining=ToCatch(Age);
        return Dt<Remaining ? Age+Dt*FlightRate : Apex+(Dt-Remaining);
    }
    FRandomStream Draw;
    bool Valid() const { return Index!=INDEX_NONE; }
    static double LobGravity(double Rise,double Seconds,double Gravity)
    {
        return FMath::Min(Gravity,2.*Rise/(Seconds*Seconds));
    }
    FVector At(float Time,float Gravity) const
    {
        const double T=FMath::Clamp(Time,0.f,Apex);
        if (RimFeed()) return Projectile(Fraction(T));
        // Solve gravity for a horizontal tangent at the catch. A long
        // gather must not make the free lob overshoot the receiver.
        const double G=LobGravity(Catch.Z-Release.Z,Apex,Gravity);
        return FMath::Lerp(Release,Catch,T/Apex)+FVector(0,0,.5*G*T*(Apex-T));
    }
};

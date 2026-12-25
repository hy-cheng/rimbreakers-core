#pragma once
#include "CoreMinimal.h"
#include "DunkHighlight.h"

struct FMatch;
struct FCommands;

struct FCameraBasis
{
    double Yaw=-90;
    bool bHoldInputBasisThroughFlip=true;
    float Neutral=.22f, ReleaseDeg=45;
    FVector2D World(FVector2D Screen) const { return Screen.GetRotated(Yaw+90); }
};

// One pair per physical device. Selection/possession can change under a held stick.
struct FCourtSticks
{
    FVector2D Previous{}, Anchor{};
    double HeldYaw=-90, FlickYaw=-90;
    FVector2D Move(FVector2D Raw,const FCameraBasis& View);
    void Read(FMatch& M,int I,FCommands& C,FVector2D Right,float Dt,bool Keyboard,const FCameraBasis& View);
};

enum class ECourtCameraMode : uint8 { Broadcast, BehindPlay };

struct FCourtCamera
{
    ECourtCameraMode Mode=ECourtCameraMode::Broadcast;
    bool IsBehindPlay() const { return Mode==ECourtCameraMode::BehindPlay; }
    FCameraBasis Basis;
    FDunkHighlight Highlight;
    float ForegroundM=12.8f, NearPaddingM=1.5f;
    float RailMinM=3.2f, RailMaxM=22.5f, SetbackM=11.8f;
    float HeightM=7.2f, PitchDeg=23, FovDeg=60, TrackS=.18f, ShotTrackS=.48f, Lateral=.34f;
    float Top=.11f, ApexM=2.5f, AirPullM=1.3f, AirLeadS=.28f;
    float FlipS=1.25f, ConfirmS=.18f, HalfCourtM=2, WaitS=.78f, SettleS=.38f;
    int32 TeamSize=2;
    static ECourtCameraMode DefaultMode(int32 PerTeam)
    {
        return PerTeam==3 ? ECourtCameraMode::BehindPlay : ECourtCameraMode::Broadcast;
    }
    static ECourtCameraMode Other(ECourtCameraMode Current)
    {
        return Current==ECourtCameraMode::BehindPlay ? ECourtCameraMode::Broadcast : ECourtCameraMode::BehindPlay;
    }
    static const TCHAR* ConfigKey(int32 PerTeam)
    {
        return PerTeam==3 ? TEXT("CameraMode3v3") : TEXT("CameraMode");
    }
    void Load(int32 PerTeam=2);
    void SetMode(ECourtCameraMode Value);
    // All points in metres, live ball first, then handler or dunker only. AttackEnd 0 attacks +X.
    void FramePlay(int AttackEnd,bool Inbound,bool Loose,bool Finish,bool Shot,FVector2D Ground,
        double RimX,double RimZ,double Dt,double Aspect,TConstArrayView<FVector> Points);
    void AdvanceEnd(int AttackEnd,bool Inbound,bool Loose,double BallX,double Dt);
    void Advance(const FMatch& M,double Dt);
    void Frame(const FMatch& M,double Dt,double Aspect,TConstArrayView<FVector> Points);
    double ClipPlane(TConstArrayView<FVector> Points) const;
    int Facing=INDEX_NONE;
    double Progress=1, Pending=0, Lock=0, Pitch=0, Air=0;
    double TurnYaw=0, TurnDelta=0, TurnPitch=0, PitchRecovery=1;
    FVector2D Target{};
    FVector Eye{};
#if WITH_EDITOR
    int Frames=0, Tracked=0, Frontcourt=0, RimVisible=0, Flips=0;
    int Runner=INDEX_NONE;
    double HeldS=0;
#endif
};

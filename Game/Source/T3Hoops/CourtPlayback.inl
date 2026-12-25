namespace CourtPlayback
{
#include "CourtCycles.inl"

enum EClip { Idle, Walk, Jog, Sprint, Slide, Back };
struct FTake
{
    EClip Clip=Idle;
    bool Mirror=false;
    float Time=0, Rate=1;

    void Advance(float Speed,float Dt)
    {
        Rate=Clip==Idle ? 1.f : FMath::Clamp(Speed/Mps[Clip],.75f,1.35f);
        Time=FMath::Frac(Time+Dt*Hz[Clip]*Rate);
    }
    FVector Read(int Channel) const
    {
        const float T=Time*48;
        const int Row=int(T);
        const int Key=Mirror && Channel>=3 ? (Channel<8 ? Channel+5 : Channel-5) : Channel;
        auto At=[&](int Frame)
        {
            const float* V=Samples[Clip][Frame%48]+Key*3;
            const FVector Value(V[0],V[1],V[2]);
            if (!Mirror) return Value;
            // Hip axis is left minus right, so it swaps endpoints too.
            return Channel==1 ? FVector(V[0],-V[1],-V[2]) : FVector(-V[0],V[1],V[2]);
        };
        return FMath::Lerp(At(Row),At(Row+1),T-Row);
    }
};

struct FPlayer
{
    FTake Active, Prior;
    bool Playing=false;
    float Fade=1;

    void Tick(bool Enabled,bool Reset,float Speed,float Angle,float Dt)
    {
        if (!Enabled) { Playing=false; return; }
        const float Abs=FMath::Abs(Angle);
        const EClip Was=Active.Clip;
        const EClip Next=Speed<(Was==Idle?.25f:.15f) ? Idle :
            Abs>(Was==Back?128.f:142.f) ? Back :
            Abs>(Was==Slide?42.f:54.f) ? Slide :
            Speed>(Was==Sprint?3.35f:3.75f) ? Sprint :
            Speed>(Was==Jog?1.90f:2.16f) ? Jog : Walk;
        const bool Flip=Next==Slide && Angle>0;
        if (!Playing || Reset)
        {
            Active={Next,Flip};
            Fade=1;
        }
        else if ((Next!=Was || Flip!=Active.Mirror) && Fade>=1.f)
        {
            Prior=Active;
            Active={Next,Flip,Was==Idle ? 0.f : Prior.Time};
            Fade=0;
        }
        Playing=true;
        Active.Advance(Speed,Dt);
        if (Fade<1)
        {
            Prior.Advance(Speed,Dt);
            Fade=FMath::Min(1.f,Fade+Dt/.18f);
        }
    }
};

// Forward retarget from the bind pose. Each segment takes its direction from
// the captured body. No world targets, leg extension or ankle history.
template<class TLookup>
void Sample(FCompactPose& Pose,const FTake& Take,TLookup Index)
{
    Pose.ResetToRefPose();
    const auto& Bones=Pose.GetBoneContainer();
    auto Component=[&](FCompactPoseBoneIndex Joint)
    {
        FTransform Result=Pose[Joint];
        for (auto J=Bones.GetParentBoneIndex(Joint);J.IsValid();J=Bones.GetParentBoneIndex(J))
            Result*=Pose[J];
        return Result;
    };
    auto Direct=[&](FCompactPoseBoneIndex Joint,FVector From,FVector To)
    {
        const auto Parent=Bones.GetParentBoneIndex(Joint);
        const auto Q=Parent.IsValid()?Component(Parent).GetRotation():FQuat::Identity;
        const auto R=FQuat::FindBetweenNormals(From.GetSafeNormal(),To.GetSafeNormal());
        Pose[Joint].SetRotation((Q.Inverse()*R*Q*Pose[Joint].GetRotation()).GetNormalized());
    };
    auto Segment=[&](FName Bone,FName Child,int Channel)
    {
        const auto A=Index(Bone), B=Index(Child);
        if (A.IsValid() && B.IsValid())
            Direct(A,Component(B).GetLocation()-Component(A).GetLocation(),Take.Read(Channel));
    };
    const auto Hip=Index("pelvis"), L=Index("thigh_l"), R=Index("thigh_r");
    if (!L.IsValid() || !R.IsValid()) return;
    const FVector Sway=Take.Read(0);
    const auto Root=Bones.GetParentBoneIndex(Hip);
    const FVector Shift(Sway.X,Sway.Y,0.);
    Pose[Hip].AddToTranslation(Root.IsValid()?Component(Root).InverseTransformVector(Shift):Shift);
    Direct(Hip,Component(L).GetLocation()-Component(R).GetLocation(),Take.Read(1));
    Segment("spine_01","neck_01",2);
    for (int Side=0;Side<2;++Side)
    {
        const int K=3+5*Side;
        Segment(Side?"thigh_l":"thigh_r",Side?"calf_l":"calf_r",K);
        Segment(Side?"calf_l":"calf_r",Side?"foot_l":"foot_r",K+1);
        Segment(Side?"foot_l":"foot_r",Side?"ball_l":"ball_r",K+2);
        Segment(Side?"upperarm_l":"upperarm_r",Side?"lowerarm_l":"lowerarm_r",K+3);
        Segment(Side?"lowerarm_l":"lowerarm_r",Side?"hand_l":"hand_r",K+4);
    }
}
}

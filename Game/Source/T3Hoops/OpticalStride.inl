// CMU BVH in-place retarget. Right contact starts a cycle, left is half
// a cycle later. Vectors are mesh-space cm (+Y forward, +Z up).
namespace OpticalStride
{
#include "OpticalSamples.inl"

enum EChannel { Sway, Hips, Shoulders, SpineLine, Knee, Ankle, Toe, Upper, Forearm };

struct FSample
{
    float Phase;
    float WalkMix;

    FVector Get(EChannel Channel,int Side=0) const
    {
        const float Frame=32.f*FMath::Frac(Phase+.5f*Side);
        const int K=3*int(Channel);
        auto At=[&](int Row)
        {
            const float* A=Jog[Row&31]+K;
            const float* B=Walk[Row&31]+K;
            return FMath::Lerp(FVector(A[0],A[1],A[2]),FVector(B[0],B[1],B[2]),WalkMix);
        };
        FVector V=FMath::Lerp(At(int(Frame)),At(int(Frame)+1),FMath::Frac(Frame));
        if (Side) V.X=-V.X;
        return V;
    }
};

inline float Weight(float Speed)
{
    return FMath::SmoothStep(.24f,.68f,Speed)*(1.f-FMath::SmoothStep(3.65f,4.65f,Speed));
}
inline float WalkAmount(float Speed)
{
    return 1.f-FMath::SmoothStep(1.72f,2.58f,Speed);
}
}

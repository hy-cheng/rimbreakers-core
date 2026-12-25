// CMU 16_21. Step timing is capped by the available leg reach.
namespace WalkTrace
{
constexpr float Duty=.55f;
constexpr float CycleCm=164.57f;
constexpr float CyclesPerSecond=120.f/116.f;

template<int32 N>
inline float Sample(const float (&Curve)[N],float U)
{
    const float X=FMath::Clamp(U,0.f,1.f)*(N-1);
    const int32 Index=FMath::Min(int32(X),N-2);
    return FMath::Lerp(Curve[Index],Curve[Index+1],X-Index);
}

inline float Distance(float Speed,float Scale,float Style)
{
    // Preserve the source cadence near walking speed. Shorten the reach
    // to fit the runtime replant radius on either athlete bind.
    const float Travel=Speed*100.f/CyclesPerSecond;
    return FMath::Clamp(Travel*(1.f+.02f*Style),.5f*CycleCm*Scale,
        FMath::Min(CycleCm,74.f/Duty)*Scale);
}
}

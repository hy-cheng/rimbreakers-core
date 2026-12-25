#include "CourtFrameProfile.h"
#include "CourtReport.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"

void FCourtFrameProfile::Begin(float Regulation)
{
    Last=0;
    for (auto* Values:{&Frame,&Game,&Render,&GPU})
        Values->Reset(FMath::CeilToInt(Regulation*120));
}

void FCourtFrameProfile::Sample()
{
    const double Now=FPlatformTime::Seconds();
    if (Last)
    {
        Frame.Add(float((Now-Last)*1000));
        auto Record=[](TArray<float>& Out,uint32 Cycles)
        {
            if (Cycles) Out.Add(float(FPlatformTime::ToMilliseconds(Cycles)));
        };
        Record(Game,GGameThreadTime);
        Record(Render,GRenderThreadTime);
        if (GDynamicRHI) Record(GPU,RHIGetGPUFrameCycles());
    }
    Last=Now;
}

void FCourtFrameProfile::Report(FIntPoint Size) const
{
    if (Frame.IsEmpty()) return;
    double Sum=0;
    for (float Ms:Frame) Sum+=Ms;
    auto Sorted=Frame;
    Sorted.Sort();
    auto Percentile=[](const TArray<float>& Values,double Rate)
    {
        return Values[FMath::CeilToInt(Rate*Values.Num())-1];
    };
    COURT_REPORT(TEXT("EXHIBITION PERF size=%dx%d frames=%d meanMs=%.3f fps=%.2f p95Ms=%.3f p99Ms=%.3f"),
        Size.X,Size.Y,Frame.Num(),Sum/Frame.Num(),1000*Frame.Num()/Sum,Percentile(Sorted,.95),Percentile(Sorted,.99));
    auto P95=[&](TArray<float> Samples)
    {
        // Some Shipping RHIs expose no timer. Never report an unavailable counter as zero.
        if (Samples.IsEmpty()) return FString(TEXT("NA"));
        Samples.Sort();
        return FString::Printf(TEXT("%.3f"),Percentile(Samples,.95));
    };
    COURT_REPORT(TEXT("COURT TIMERS gameP95Ms=%s renderP95Ms=%s gpuP95Ms=%s samples=%d/%d/%d"),
        *P95(Game),*P95(Render),*P95(GPU),Game.Num(),Render.Num(),GPU.Num());
}

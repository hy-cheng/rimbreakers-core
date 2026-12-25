#include "CourtTiming.h"
#include "ContentStreaming.h"
#include "DynamicRHI.h"
#include "PipelineStateCache.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

void FCourtTiming::Begin(bool Finals,bool Realtime,const FVector& Camera)
{
    Warm=Finals && Realtime;
    Audit=FParse::Param(FCommandLine::Get(),TEXT("StartupAudit"));
    if (!Warm && !Audit) return;
    Started=LastSample=FPlatformTime::Seconds();
    // Submit the opening camera before its first viewport update. Allow
    // streaming and PSO precaching to overlap the stationary tipoff view.
    if (Warm) IStreamingManager::Get().AddViewLocation(Camera,1.f,false,.75f);
}

bool FCourtTiming::Ready()
{
    if (!Warm && !Audit) return true;
    const double Now=FPlatformTime::Seconds();
    const int Pending=PipelineStateCache::NumActivePrecacheRequests();
    const int Compiling=PipelineStateCache::GetNumActivePipelinePrecompileTasks();
    const int Streaming=IStreamingManager::Get().GetNumWantingResources();
    int Shaders=0;
#if WITH_EDITOR
    if (GShaderCompilingManager) Shaders=GShaderCompilingManager->GetNumRemainingJobs();
#endif
    // Loading the world can take longer than the entire warm-up budget.
    // Only rendered frames can prime the court, so start that budget here.
    if (!Samples) FirstFrame=Now;
    Warm=Warm && Warming(Samples,Now-FirstFrame,Pending>0 || Compiling>0 || Shaders>0 || Streaming>0);
    if (Audit)
    {
        UE_LOG(LogTemp,Display,TEXT("TIP PROFILE sample=%d wall=%.6f dtMs=%.2f warm=%d pso=%d compiling=%d shaders=%d streaming=%d async=%d gpuMs=%.2f"),
            Samples,Now-Started,(Now-LastSample)*1000,int(Warm),Pending,Compiling,Shaders,Streaming,int(IsAsyncLoading()),
            FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
        LastSample=Now;
        if (Samples>=360) Audit=false;
    }
    ++Samples;
    return !Warm;
}

void FCourtTiming::Pace(double Step,int Frame)
{
#if WITH_EDITOR
    // Reproducible stall for the presentation probe only. No match mutations.
    if (Frame==30 && Audit && FParse::Param(FCommandLine::Get(),TEXT("StartupStallProof")))
        FPlatformProcess::SleepNoStats(.5f);
#endif
    double Now=FPlatformTime::Seconds();
    const double Delay=Wait(Previous,Now,Step);
    // Windows sleeps in whole milliseconds. Yield the remaining fraction
    // too, otherwise the next tick could start up to 1 ms early every frame.
    const double Deadline=Now+Delay;
    while (Now<Deadline)
    {
        FPlatformProcess::SleepNoStats(float(Deadline-Now));
        Now=FPlatformTime::Seconds();
    }
    // A slow render retires exactly one tick. Never retain a tipoff deadline.
    Previous=Now;
    if (Audit)
        UE_LOG(LogTemp,Display,TEXT("TIP PACE frame=%d wall=%.6f wait=%.6f"),Frame,Now-Started,Delay);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtClockTest,"T3.Rules.CourtTiming",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCourtClockTest::RunTest(const FString&)
{
    constexpr double Step=1./60;
    TestEqual(TEXT("Unpaced first frame"),FCourtTiming::Wait(0,1,Step),0.);
    TestEqual(TEXT("No wait during hitch"),FCourtTiming::Wait(1,11,Step),0.);
    double Now=11;
    for (int I=0;I<540;++I)
    {
        const double Fast=Now+.001;
        Now=Fast+FCourtTiming::Wait(Now,Fast,Step);
    }
    TestTrue(TEXT("Nine seconds after a ten second stall still take nine seconds"),FMath::IsNearlyEqual(Now,20.,1.e-6));
    TestEqual(TEXT("Live hitch bounded"),FCourtTiming::LiveDelta(5),1.f/30);
    TestEqual(TEXT("Normal delta unchanged"),FCourtTiming::LiveDelta(.025f),.025f);
    TestTrue(TEXT("Present opening view"),FCourtTiming::Warming(1,.03,false));
    TestFalse(TEXT("Idle tipoff ready"),FCourtTiming::Warming(3,.05,false));
    TestTrue(TEXT("Allow outstanding precache"),FCourtTiming::Warming(4,.08,true));
    TestFalse(TEXT("Persistent streaming cannot block"),FCourtTiming::Warming(12,.2,true));
    TestFalse(TEXT("Wall timeout"),FCourtTiming::Warming(1,.8,true));
    return true;
}
#endif

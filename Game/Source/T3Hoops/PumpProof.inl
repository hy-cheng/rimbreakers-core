// Optional editorcapture probe. Record the offline master mix over a small
// window of rendered frames, including hit stops where player motion is frozen.
#include "AudioDevice.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

static void PumpProof(float Live)
{
    static float Begin = -1;
    static const bool DribbleClip = FParse::Value(FCommandLine::Get(), TEXT("DribbleProof="), Begin);
    static const bool PressureClip = FParse::Value(FCommandLine::Get(), TEXT("PressureProof="), Begin);
    static const bool Enabled = (PressureClip || DribbleClip || FParse::Value(FCommandLine::Get(), TEXT("PumpProof="), Begin)) &&
        FParse::Param(FCommandLine::Get(), TEXT("DeterministicAudio"));
    static FDelegateHandle Handle;
    static bool Started = false;
    static int PumpFrame = 0;
    static float LastMarker = -1;
    // Keep frame-to-sim alignment through hit stops and other presentation
    // pauses. This records the live game and never supplies controller input.
    if (PressureClip && Started && PumpFrame < 1800 && Live >= LastMarker + .1f)
    {
        UE_LOG(LogTemp, Display, TEXT("PRESS FRAME live=%.3f frame=%d"), Live, PumpFrame / 2);
        LastMarker = Live;
    }
    if (Enabled && !Started)
    {
        // The editor's offline mixer renders two audio updates per fixed
        // step. Drive one update per video frame pair for 60 Hz playback.
        static IConsoleVariable *Render = IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"));
        if (Render)
        {
            static bool Bound = false;
            if (!Bound)
            {
                Bound = true;
                FCoreDelegates::OnBeginFrame.AddLambda([] {
                    Render->Set(int32(GFrameCounter % 2), ECVF_SetByCode);
                });
            }
        }
    }
    if (!Enabled || Started || Live < Begin || !GEngine)
        return;
    FAudioDevice *Device = GEngine->GetMainAudioDeviceRaw();
    if (!Device)
        return;
    Started = true;
    Device->StartRecording(nullptr, PressureClip ? 31.f : 6.f);
    Handle = FCoreDelegates::OnBeginFrame.AddLambda([] {
        const FString Dir = FPaths::ProjectSavedDir() /
            (PressureClip ? TEXT("PressureProof") : DribbleClip ? TEXT("DribbleProof") : TEXT("PumpProof"));
        if (PumpFrame < (PressureClip ? 1800 : 300))
        {
            if (PumpFrame % 2 == 0)
                FScreenshotRequest::RequestScreenshot(
                    Dir / FString::Printf(TEXT("pump%04d.png"), PumpFrame / 2), false, false);
            ++PumpFrame;
            return;
        }
        FCoreDelegates::OnBeginFrame.Remove(Handle);
        auto *Audio = GEngine->GetMainAudioDeviceRaw();
        if (!Audio)
            return;
        float Channels = 0, Rate = 0;
        const auto &Samples = Audio->StopRecording(nullptr, Channels, Rate);
        UE_LOG(LogTemp, Display, TEXT("PUMP MIX samples=%d channels=%.0f rate=%.0f"), Samples.Num(), Channels, Rate);
        FFileHelper::SaveArrayToFile(TArrayView64<const uint8>(reinterpret_cast<const uint8*>(Samples.GetData()),
            Samples.Num() * sizeof(float)), *(Dir / TEXT("mix.f32")));
    });
}

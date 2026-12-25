#include "Hoops.h"
#include "UnrealClient.h"

// Staged in-engine stills, never enabled during normal matches or regulation tests.
void ACourtHUD::ReviewFrame()
{
    if (Age < 3.f)
        return;
    constexpr int Interval = 105;
    ReviewIndex = Frames / Interval;
    int F = Frames++ % Interval;
    static const TCHAR *Labels[] = {TEXT("01-Broadcast"), TEXT("02-Dunk"), TEXT("03-Ultimate"),
                                    TEXT("04-Hero"), TEXT("05-BoxOut"), TEXT("06-Arena")};
    if (ReviewIndex >= UE_ARRAY_COUNT(Labels))
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (!F)
    {
        M.Start(0, 119);
        M.Gain(0);
        M.Live = 24;
        M.Time = 36;
        M.Clock = 8;
        M.Score[0] = 6;
        M.Score[1] = 5;
        auto &A = M.A;
        A[0].P = V2(5.3, 1.3);
        A[1].P = V2(2.7, -2.6);
        A[2].P = V2(8.3, -2.1);
        A[3].P = V2(9.1, 2.1);
        for (int I = 0; I < 4; ++I)
        {
            A[I].Meter = 35 + I * 14;
            A[I].Fuel = 92 - I * 11;
            A[I].Face = (I < 2 ? M.Rim(0) - A[I].P : A[0].P - A[I].P).GetSafeNormal();
        }
        M.Notice = 0;
        M.Travel(.01f);
        if (ReviewIndex == 1)
            M.Launch(0, false);
        if (ReviewIndex == 2)
        {
            A[0].Meter = 100;
            M.Commit(0, V2(1, 0));
        }
        if (ReviewIndex == 3)
            A[0].Face = V2(.24, .97).GetSafeNormal();
        if (ReviewIndex == 4)
        {
            A[3].P = V2(9.1, .4);
            A[1].P = V2(8.37, .4);
            A[3].Face = V2(1, 0);
            A[1].Face = V2(1, 0);
            A[1].Mark = 3;
            M.ReboundSpot = V2(9.9, 0);
            A[3].Sealed = true;
            A[3].Seal = .52f;
            A[3].Rival = 1;
            A[0].Hold = .55f;
            M.Shoot();
            M.Travel(.36f);
            A[3].Sealed = true;
            A[3].Seal = .52f;
            A[3].Rival = 1;
        }
        Focus = FollowTarget = M.Ball + V2(1, 0);
        CameraVelocity = {};
    }
    if (ReviewIndex == 1 && F >= 30 && F < 80)
        M.Travel(1.f / 60);
    if (ReviewIndex == 2 && F < 57)
    {
        M.Travel(1.f / 60);
        M.Pop = FMath::Max(0.f, M.Pop - 1.f / 60);
    }
    if (F == 92)
        FScreenshotRequest::RequestScreenshot(Capture / (FString(Labels[ReviewIndex]) + TEXT(".png")), false, false);
}

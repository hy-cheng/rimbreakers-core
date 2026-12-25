#pragma once
struct FMatch;
enum class EGuardPressure : unsigned char { Free, Single, Lock, Double };
float PressureSlow(const FMatch& M, int Handler, EGuardPressure* State = nullptr);
float PassivePressureScale(const FMatch& M);
float PressureDriveWindow();
float PressureRangeM();

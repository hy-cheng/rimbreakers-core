#pragma once

#include "CoreMinimal.h"

struct FMatch;

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
namespace HoopsAI::Lab
{
void LanternFrame(FMatch& M,int N,float Dt,TFunctionRef<void()> Advance);
}
#endif

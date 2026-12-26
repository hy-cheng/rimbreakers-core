#pragma once
#include "CoreMinimal.h"
class FCriticalSection {};
struct FScopeLock {
    explicit FScopeLock(FCriticalSection*) {}
};

#pragma once
#include "CoreMinimal.h"

// The portable host collects events directly. Keep legacy diagnostics silent.
namespace CourtReport { inline void Write(const FString&) {} }
#define COURT_REPORT(...) do {} while (false)

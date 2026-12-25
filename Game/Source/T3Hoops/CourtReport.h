#pragma once
#include "CoreMinimal.h"

// Shipping omits Unreal Insights and its control socket. Keep the offline
// match report available independently of the engine logging configuration.
namespace CourtReport
{
    void Write(const FString &Line);

    // The report file's write policy. The run's first successful write replaces any old file; every
    // later write appends, whatever happens in between. A failed write (an audit opening the live
    // file, a transient sharing violation) keeps its text and retries it ahead of the next line, so
    // a failure can neither truncate the log nor lose a line. Before the first success, the retry
    // still replaces the file: nothing of this run is in it yet.
    struct FSink
    {
        static constexpr int32 MaxPendingChars = 8 << 20;
        bool Started = false;
        FString Pending;
        int32 Failures = 0, Dropped = 0;

        // Save(Text, Append) writes Text to the file and returns whether it succeeded.
        void Add(const FString &Line, TFunctionRef<bool(const FString &, bool)> Save);
    };
}
#define COURT_REPORT(...) CourtReport::Write(FString::Printf(__VA_ARGS__))

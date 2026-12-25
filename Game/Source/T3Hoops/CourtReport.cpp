#include "CourtReport.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/ScopeLock.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#endif

void CourtReport::FSink::Add(const FString &Line, TFunctionRef<bool(const FString &, bool)> Save)
{
    Pending += TEXT("Display: ") + Line + LINE_TERMINATOR;
    const FString Note = Dropped ? FString::Printf(TEXT("Display: COURT REPORT dropped=%d lines after failed writes%s"),
                                                   Dropped, LINE_TERMINATOR) : FString();
    if (Save(Note + Pending, Started))
    {
        Started = true;
        Pending.Reset();
        Dropped = 0;
        return;
    }
    ++Failures;
    // A file that stays unwritable must not grow memory without bound: drop the oldest held lines
    // and say how many once writing resumes.
    while (Pending.Len() > MaxPendingChars)
    {
        int32 End = INDEX_NONE;
        if (!Pending.FindChar(TEXT('\n'), End)) break;
        Pending.RightChopInline(End + 1);
        ++Dropped;
    }
}

void CourtReport::Write(const FString &Line)
{
#if UE_BUILD_SHIPPING
    static const FString Path = []() -> FString {
        FString Cmd(FCommandLine::Get());
        if (!FParse::Param(*Cmd, TEXT("autotest")) && !Cmd.Contains(TEXT("-autotest=basics")))
            return {};
        FString File;
        if (!FParse::Value(*Cmd, TEXT("abslog="), File) ||
            !FPaths::GetExtension(File).Equals(TEXT("log"), ESearchCase::IgnoreCase))
            File = FPaths::ProjectSavedDir() / TEXT("Logs/Autotest.log");
        return File;
    }();
    if (Path.IsEmpty()) return;
    static FCriticalSection ReportGuard;
    static FSink Sink;
    FScopeLock Lock(&ReportGuard);
    Sink.Add(Line, [](const FString &Text, bool Append) {
        return FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
                                             &IFileManager::Get(), Append ? FILEWRITE_Append : 0);
    });
#else
    UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
// r13 (19 Dec): ArmAudit seeds 73 and 119 lost their openings when an append failed while the live
// -arms log was open elsewhere; the old code then wrote the next line as a fresh file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCourtReportAppendTest, "T3.Report.AppendFailure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCourtReportAppendTest::RunTest(const FString &)
{
    // In memory: the file is a string, and chosen writes fail.
    FString File = TEXT("Display: stale line from an earlier run\r\n");
    int Calls = 0, Truncations = 0;
    const TSet<int> FailAt = {0, 3, 4, 9};
    CourtReport::FSink Sink;
    auto Save = [&](const FString &Text, bool Append) {
        if (FailAt.Contains(Calls++)) return false;
        if (!Append) { File.Reset(); ++Truncations; }
        File += Text;
        return true;
    };
    FString Expected;
    for (int Index = 0; Index < 12; ++Index)
    {
        const FString Line = FString::Printf(TEXT("ROW %d"), Index);
        Sink.Add(Line, Save);
        Expected += TEXT("Display: ") + Line + LINE_TERMINATOR;
    }
    TestEqual(TEXT("Only the run's first successful write replaces the file"), Truncations, 1);
    TestEqual(TEXT("Every line, in order, after failed writes"), File, Expected);
    TestEqual(TEXT("Four failed writes were retried"), Sink.Failures, 4);
    TestTrue(TEXT("Nothing held back once a write succeeds"), Sink.Pending.IsEmpty());

    // On disk: the same policy through FFileHelper. A path that cannot be written (its parent is a
    // file) fails like a sharing violation; switching back must append, not truncate.
    const FString Dir = FPaths::ProjectSavedDir() / TEXT("Automation/CourtReport");
    const FString Good = Dir / TEXT("Report.log"), Blocker = Dir / TEXT("Blocker.txt");
    IFileManager::Get().Delete(*Good);
    FFileHelper::SaveStringToFile(TEXT("stale"), *Good);
    FFileHelper::SaveStringToFile(TEXT("x"), *Blocker);
    bool Blocked = false;
    CourtReport::FSink Disk;
    auto DiskSave = [&](const FString &Text, bool Append) {
        const FString Target = Blocked ? Blocker / TEXT("Report.log") : Good;
        return FFileHelper::SaveStringToFile(Text, *Target, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
                                             &IFileManager::Get(), Append ? FILEWRITE_Append : 0);
    };
    FString OnDisk;
    for (int Index = 0; Index < 6; ++Index)
    {
        Blocked = Index == 2 || Index == 3;
        Disk.Add(FString::Printf(TEXT("DISK %d"), Index), DiskSave);
    }
    FFileHelper::LoadFileToString(OnDisk, *Good);
    int Rows = 0;
    for (int Index = 0; Index < 6; ++Index)
        Rows += OnDisk.Contains(FString::Printf(TEXT("Display: DISK %d\r\n"), Index)) ||
                OnDisk.Contains(FString::Printf(TEXT("Display: DISK %d\n"), Index));
    TestFalse(TEXT("The stale file is replaced once"), OnDisk.Contains(TEXT("stale")));
    TestEqual(TEXT("All six lines survive two failed appends"), Rows, 6);
    TestTrue(TEXT("Lines stay in order"), OnDisk.Find(TEXT("DISK 1")) < OnDisk.Find(TEXT("DISK 2")) &&
                                         OnDisk.Find(TEXT("DISK 3")) < OnDisk.Find(TEXT("DISK 4")));
    TestEqual(TEXT("Two real failures"), Disk.Failures, 2);
    UE_LOG(LogTemp, Display, TEXT("COURTREPORT append memory=%d/12 truncations=%d failures=%d disk=%d/6 diskFailures=%d"),
           int(File == Expected) * 12, Truncations, Sink.Failures, Rows, Disk.Failures);
    IFileManager::Get().DeleteDirectory(*Dir, false, true);
    return true;
}
#endif

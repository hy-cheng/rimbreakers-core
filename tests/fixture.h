#pragma once
#include "CoreMinimal.h"
#include <cstdio>

// Synchronous match fixtures. Assertions remain active in Release builds.
struct CoreTest {
    const char* name;
    CoreTest* next;
    static inline CoreTest* head = nullptr;
    bool passed = true;
    explicit CoreTest(const char* label) : name(label), next(head) { head = this; }
    virtual bool RunTest(const FString&) = 0;
    bool TestTrue(const FString& description, bool ok) {
        if (!ok) {
            std::fprintf(stderr, "%s: %s\n", name, *description);
            passed = false;
        }
        return ok;
    }
    void AddInfo(const FString& text) { std::printf("%s\\n", *text); }
    void AddError(const FString& text) { TestTrue(text, false); }
    bool TestEqual(const FString& description, double actual, double expected, double tolerance) {
        return TestTrue(description, std::abs(actual - expected) <= tolerance);
    }
    bool TestFalse(const FString& description, bool value) {
        return TestTrue(description, !value);
    }
    template<class T> bool TestNotNull(const FString& description, T* ptr) {
        return TestTrue(description, ptr != nullptr);
    }
    template<class T> bool TestNull(const FString& description, T* ptr) {
        return TestTrue(description, ptr == nullptr);
    }
    template<class A, class B>
    bool TestEqual(const FString& description, const A& actual, const B& expected) {
        return TestTrue(description, actual == expected);
    }
};

#define CORE_TEST(Type, Label) \
    struct Type final : CoreTest { \
        Type() : CoreTest(Label) {} \
        bool RunTest(const FString&) override; \
    }; \
    static Type Type##_instance;

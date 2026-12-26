#pragma once
#include "CoreMinimal.h"
#include <cstdio>

// Only the synchronous, simple Unreal test API used by the selected fixtures.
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
    bool TestFalse(const FString& description, bool value) {
        return TestTrue(description, !value);
    }
    template<class A, class B>
    bool TestEqual(const FString& description, const A& actual, const B& expected) {
        return TestTrue(description, actual == expected);
    }
};

#define IMPLEMENT_SIMPLE_AUTOMATION_TEST(Type, Label, Flags) \
    struct Type final : CoreTest { \
        Type() : CoreTest(Label) {} \
        bool RunTest(const FString&) override; \
    }; \
    static Type Type##_instance;

#pragma once
#include "CoreMinimal.h"

template <typename Fn>
struct FScopeGuard {
    Fn Func;
    bool Active = true;
    explicit FScopeGuard(Fn&& InFn) : Func(std::forward<Fn>(InFn)) {}
    ~FScopeGuard() { if (Active) Func(); }
    FScopeGuard(const FScopeGuard&) = delete;
    FScopeGuard& operator=(const FScopeGuard&) = delete;
};

struct FScopeGuardHelper {
    template <typename Fn>
    FScopeGuard<Fn> operator+(Fn&& InFn) const { return FScopeGuard<Fn>(std::forward<Fn>(InFn)); }
};

#define RIM_CONCAT_IMPL(a, b) a##b
#define RIM_CONCAT(a, b) RIM_CONCAT_IMPL(a, b)
#define ON_SCOPE_EXIT const auto RIM_CONCAT(_scope_exit_, __LINE__) = FScopeGuardHelper{} + [&]()

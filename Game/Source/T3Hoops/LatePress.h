#pragma once
#include "Match.h"

// One snapshot per command frame. A change of possession or receiver needs no timer reset.
struct FLatePress
{
    int Point=INDEX_NONE, Help=INDEX_NONE, Back=INDEX_NONE;
    V2 Hip{}, Split{};
    explicit FLatePress(const FMatch& M);
    static bool Urgent(const FMatch& M);
    void Apply(const FMatch& M,int I,FCommands& C) const;
    static bool SetInbound(FMatch& M);
};

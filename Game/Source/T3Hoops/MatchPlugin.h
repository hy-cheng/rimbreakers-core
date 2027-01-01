#pragma once
#include "CoreMinimal.h"
#include <memory>
#include <utility>
#include <vector>

struct FMatch;
struct FIntent;
struct FCommands;

// Everything that is not plain basketball: team gimmicks, court conditions, player quirks and
// Ultimates. Core owns this interface and an example. Products keep theirs in their own
// repository and attach them after FMatch::Start. See docs/plugins.md.
struct FMatchPlugin
{
    // Bit I is set for slot I. FMatch::TeamMask(Side) covers a team, FMatch::AllSeats the court.
    uint8 Seats=0;
    bool Has(int I) const { return (Seats>>I)&1; }
    virtual ~FMatchPlugin()=default;

    // Once, on attach. Change ratings, court rules, or deal cards (examples/roster).
    virtual void Begin(FMatch& Match) {}
    // Each live step before players act. Never during an inbound, a pause or a dead ball.
    virtual void Tick(FMatch& Match,float Dt) {}
    // The delayed court CPU seat I is about to decide from. Edit it to change how she plays:
    // tuning (View.T), beliefs about ratings, positions. Edits last for this one decision.
    virtual bool EditsView() const { return true; }
    virtual void Read(FMatch& View,int I) {}
    // CPU seat I's finished decision. Movement and legality checks still apply to the result.
    virtual void Plan(const FMatch& View,int I,FIntent& Plan) {}
    // Optional paired reaction at the actual plant, after the running approach.
    virtual void DunkLaunch(FMatch& Match,int I) {}
    // An Ultimate whose Data[I].UltimatePrimary is FMatchPlugin::Custom. Return false to decline
    // and keep the charge. The plugin owns all of its effects.
    // After command collection, before contacts. Bound actors may spend a tick on a paired action.
    virtual void Control(FMatch&,FCommands*,bool*,float) {}
    virtual bool Ultimate(FMatch& Match,int I) { return false; }
    static constexpr const TCHAR* Custom=TEXT("Plugin");
};

// Plugins belong to one live court. Forecast copies start empty, so a prediction can never fire a
// gimmick, and Start clears the list with the rest of the match.
class FMatchPlugins
{
public:
    FMatchPlugins()=default;
    FMatchPlugins(const FMatchPlugins&) {}
    FMatchPlugins& operator=(const FMatchPlugins&) { List.clear(); return *this; }

    FMatchPlugin& Add(std::unique_ptr<FMatchPlugin> Plugin)
    {
        List.push_back(std::move(Plugin));
        return *List.back();
    }
    bool Reads(int I) const
    {
        for (const auto& P:List) if (P->Has(I) && P->EditsView()) return true;
        return false;
    }
    bool Any(int I) const
    {
        for (const auto& P:List) if (P->Has(I)) return true;
        return false;
    }
    // Attachment order.
    template<class F> void Each(F&& Call) const { for (const auto& P:List) Call(*P); }
    template<class F> void Seat(int I,F&& Call) const { for (const auto& P:List) if (P->Has(I)) Call(*P); }

private:
    std::vector<std::unique_ptr<FMatchPlugin>> List;
};

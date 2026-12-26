#pragma once
#include "CoreMinimal.h"

// Typed play assets. Distances in metres from the hoop, lateral positive
// toward the entry wing. The planner reflects both axes at call time.
namespace HoopsAI::Book
{
enum ERole { Lead, Wing, Post, Nobody };
enum EMove { Space, Cut, Pick, Use, Feed, HandOffPass, Drive, Seal, Hold };
enum EWhen { Form, Timed, Catch, Contact };
enum EOption { Continue, Fade, Slip, FindCutter, Turn };
struct FSpot { double Depth, Side; };
struct FTask
{
    EMove Move;
    FSpot Spot{};
    ERole Partner = Nobody;
};
struct FBeat
{
    EWhen Trigger;
    float MinS, LimitS;
    FTask Jobs[3];
    EOption Read = Continue;
};
struct FWeights { float Base, Handle, Range, Power, Pressure; };
struct FSet
{
    const TCHAR *Key;
    FWeights Fit;
    float BailS;
    FBeat Beats[6];
    int Count;
    bool ScreenAway = false;
    float LiftS=0;
    FSpot FlareSpot{};
    FSpot LiftSpot{}; // Optional waypoint for crossing the high slot.
    double TurnWidthM=0; // Turn toward the feed spot this far across the rim line.
};
inline constexpr float EntryM = 11.5f, MinStartS = 6.f, PressureM = 2.f, ArrivedM = 1.1f;
inline constexpr float ExchangeM = 2.25f, SettleS = 1.1f, FormS = 2.35f;
inline constexpr float PlantS = .55f, FlashS = .65f, FlashM = 1.65f, ClearStepM = 1.25f;
inline constexpr float ShowS = 1.15f, ShowDepthM = 4.8f, ShowSideM = 2.3f;
// Under early set pressure, give a high-handle receiver a second read.
inline constexpr float CounterBonus = .85f;
// Prefer a shoulder or a baseline already won by the ball. These are
// tiebreakers between swept lanes, never changes to a drive's shot value.
inline constexpr float WingMinDeg = 15, WingMaxDeg = 40, BaselineDeg = 60, EntryTie = .03f;
inline bool KeepsFlank(FVector2D From, FVector2D To)
{
    if (From.Y*To.Y <= 0 || To.SizeSquared() >= From.SizeSquared()) return false;
    const auto Angle = [](FVector2D At) {
        return FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(At.Y),FMath::Abs(At.X)));
    };
    const double AngleIn = Angle(From), AngleOut = Angle(To);
    return AngleIn >= BaselineDeg ? AngleOut >= BaselineDeg :
        AngleIn >= WingMinDeg && AngleOut >= WingMinDeg && AngleOut < WingMaxDeg;
}
inline constexpr FTask Top{Space,{8.2,0}}, Side{Space,{6.4,5.5}}, High{Space,{4.6,-2.1}},
    Low{Space,{2,-4.9}}, Corner{Space,{1,-6.85}}, Weak{Space,{6.4,-5.5}},
    Left{Cut,{1.3,-1.1}}, Right{Cut,{1.3,1.1}}, Pop{Space,{5.1,-4.7}},
    ToWing{Feed,{},Wing}, ToPost{Feed,{},Post}, ToLead{Feed,{},Lead}, Wait{Hold}, Go{Drive},
    Elbow{Seal,{4.6,-1.8}};
constexpr FBeat Start(FTask One, FTask Two, FTask Three)
{
    return {Form,SettleS,FormS,{One,Two,Three}};
}
// Meet the entry pass high and carry across the top immediately. A deep
// retreat on the catch lets the closing guard turn and seal the return lane.
// Keep the arc clear of the setter, then bend toward the weak wing on plant.
inline constexpr FTask HighWing{Space,{7.6,4.8}}, WingLift{Hold,{9.2,0}};
inline constexpr float WingLiftS=.55f;
inline constexpr int BackLeadIndex=0, BackWingIndex=1, AwayIndex=3;
inline constexpr int ScissorsIndex=2, SplitIndex=5, SplitHandoffIndex=6, WeavePassIndex=7, WeaveIndex=8;
inline constexpr int PickRollIndex=9, PickPopIndex=10, IsoIndex=11;
inline constexpr bool BallScreen(int Index) { return Index==PickRollIndex || Index==PickPopIndex; }
inline constexpr bool Quick(int Index) { return BallScreen(Index) || Index==IsoIndex; }
inline constexpr FBeat HighCross{Timed,1.15f,1.15f,{{Cut,{5.4,1.15}},{Cut,{3.2,-1.3}},Wait}};
inline constexpr FBeat HighFeed{Catch,.38f,2.35f,{Right,Left,ToLead},FindCutter};
inline constexpr FBeat SplitCuts{Timed,1.2f,1.2f,{{Cut,{4.1,-1.1}},{Cut,{4.1,1.1}},Wait}};
inline constexpr FBeat SplitFeed{Catch,.6f,2.35f,{Left,Right,ToWing},FindCutter};
inline constexpr FSet Sets[] = {
    {TEXT("back1"), {1,1,1,2,1}, 3.2f, {
        Start(Top, Side, Low),
        {Catch,.35f,2.25f,{ToWing,HighWing,High}},
        {Contact,.7f,2.6f,{{Cut,{6.2,1.4}},WingLift,{Pick,{},Lead}},Slip},
        {Catch,.05f,2.35f,{{Use,{1.2,-2.9},Post},{Feed,{5.6,-6.2},Lead},{Space,{5.1,4.7}}},Fade},
        // Lift as the post approaches so the wing can round the point
        // defender before the cutter clears the screen.
        {Timed,.2f,.8f,{Go,Side,Corner}}},5,false,WingLiftS},
    {TEXT("back2"), {1,0,2,1,2}, 3.2f, {
        Start(Top, Side, {Space,{3,2.2}}),
        {Catch,.35f,2.25f,{ToWing,Side,{Space,{4.7,2.5}}}},
        {Catch,.65f,2.15f,{Top,ToLead,High}},
        {Contact,.7f,2.6f,{Wait,Side,{Pick,{},Wing}}},
        {Catch,.65f,2.35f,{ToWing,{Use,{1,1},Post},Pop},Slip},
        {Timed,.2f,.7f,{Top,Go,Pop}}},6},
    {TEXT("scissors"), {1,1,0,2,2}, 3.5f, {
        Start(Top,Side,High),
        {Catch,.45f,2.5f,{ToPost,Side,Elbow}},
        {Timed,1.25f,1.25f,{{Cut,{4.6,.6}},{Cut,{3.4,-.7}},Wait}},
        {Catch,.62f,2.35f,{Right,Left,ToLead},FindCutter},
        {Timed,.2f,.7f,{Go,Corner,Top}}},5},
    {TEXT("away1"), {1,0,1,2,1}, 3.4f, {
        // Lift across the top on the setter's approach so the guard
        // trails the release. Pin at the weak elbow for a shorter curl.
        Start(Top,Side,Weak),
        {Catch,.35f,2.25f,{ToWing,HighWing,Weak}},
        {Contact,.7f,3.f,{{Pick,{},Post},WingLift,{Space,{4.65,-4.55}}}},
        // Round the high slot early and feed from the elbow extended.
        // A long cross-court flight gives the dropping guard time to recover.
        {Catch,0,2.35f,{{Space,{5.1,4.7}},{Feed,{3.1,-3.9},Post},{Use,{.9,.7},Lead}}},
        // Against a sagging guard, separate toward the high slot while
        // the wing still has the passing angle around the closeout.
        {Timed,.2f,.7f,{Corner,Side,Go}}},5,true,WingLiftS,{7.2,2.3},{5.6,-6.2},1.5},
    {TEXT("away2"), {1,1,0,2,2}, 3.5f, {
        Start(Top,Side,Weak),
        {Catch,.35f,2.25f,{ToWing,Side,{Cut,{5,-3.3}}}},
        {Contact,.75f,2.8f,{{Pick,{},Post},{Hold,{10,4.3}},{Space,{5,-3.3}}},Slip},
        {Catch,.05f,2.35f,{Weak,{Feed,{5.6,-6.2},Post},{Use,{1.2,.6},Lead}},Slip},
        {Timed,.2f,.7f,{Weak,Side,Go}}},5,true},
    {TEXT("split1"), {1,0,1,3,0}, 3.5f, {
        Start(Top,Side,High),
        {Catch,.45f,2.5f,{ToPost,Side,Elbow}},
        {Contact,.55f,2.4f,{{Pick,{},Wing},{Cut,{4.1,1.1}},Wait},Slip},
        {Catch,.12f,2.35f,{Left,{Use,{1.3,1.1},Lead},ToWing},FindCutter},
        {Timed,.2f,.7f,{Corner,Go,Top}}},5},
    {TEXT("split2"), {1,2,0,2,1}, 3.5f, {
        Start(Top,Side,High),
        {Catch,.45f,2.5f,{ToPost,Side,Elbow}},
        {Catch,.72f,2.8f,{{Cut,{4.4,-.55}},Right,{HandOffPass,{},Lead}},Turn},
        {Timed,.2f,.85f,{Go,Side,Weak}}},4},
    {TEXT("weave1"), {1,2,2,0,1}, 3.2f, {
        Start(Top,{Cut,{3.3,3.6}},Weak),
        {Catch,.48f,2.4f,{ToWing,Side,Weak}},
        {Contact,.8f,2.8f,{{Pick,{},Wing},{Use,{7,1},Lead},{Cut,{3.2,-3.5}}},Turn},
        {Catch,.5f,2.4f,{Corner,ToPost,Weak},FindCutter},
        {Contact,.8f,2.8f,{Corner,{Pick,{},Post},{Use,{4,-2},Wing}},Turn},
        {Timed,.2f,.75f,{Corner,Side,Go}}},6},
    {TEXT("weave2"), {1,3,1,0,2}, 3.3f, {
        Start(Top,Side,Weak),
        {Catch,.45f,2.6f,{{HandOffPass,{},Wing},{Cut,{8,1.45}},Weak},Turn},
        {Contact,.8f,2.8f,{{Pick,{},Wing},{Use,{7,0},Lead},{Cut,{3.4,-3.4}}},Turn},
        {Catch,.45f,2.6f,{Side,{HandOffPass,{},Post},{Cut,{7,-1.2}}},Turn},
        {Contact,.8f,2.8f,{Side,{Pick,{},Post},{Use,{4,-2},Wing}},Turn},
        {Timed,.2f,.75f,{Side,Top,Go}}},6},
    // These calls start at the ball. There is no entry pass or setup spot.
    {TEXT("pick_roll"), {}, 3.5f, {
        {Contact,.1f,2.25f,{{Use,{},Post},Corner,{Pick,{},Lead}}},
        {Timed,.1f,1.1f,{Go,Corner,Right}}},2},
    {TEXT("pick_pop"), {}, 3.5f, {
        {Contact,.1f,2.25f,{{Use,{},Post},Corner,{Pick,{},Lead}}},
        {Timed,.1f,1.1f,{Go,Corner,Pop}}},2},
    {TEXT("isolation"), {}, 3.5f, {
        {Form,.3f,1.5f,{Side,Weak,Low}},
        {Timed,.1f,2.5f,{Go,Weak,Low}}},2}
};
}

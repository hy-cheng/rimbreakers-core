#include "roster/roster.h"
#include "fixture.h"

namespace {
constexpr float PostDt = 1.f / 60;
const FName PostSix[] = {"val_kovacs", "nour_el_sayed", "dani_reyes",
                         "kai", "freya_lindqvist", "mina_takahashi"};

struct PostRoute {
    int rotation, degrees, post, shoot, lift, release, land, ready;
    bool contested;
};

constexpr PostRoute home{0,9,336,368,399,418,446,471,false};

// Rotate the starting six, never the match state. Home uses the live CPU
// approach up to the human handover. Away controls slot three from startup.
void StartPostRoute(FMatch& m, int rotation) {
    FName slots[6];
    for (int j=0; j<6; ++j) slots[j]=PostSix[(j+rotation)%6];
    m.Start(rotation ? 1 : -1,rotation ? 7 : 1,slots,180,!rotation);
    // This recorded input sequence depends on the original paid defender approach.
    m.DefenseRules.TurboLockdown=true;
    RimBridge::ConfigureMatch(m,false);
    // These exact stick and post press ticks predate the First Step burst.
    m.FirstStepEnabled=false;
}

FCommands PostInput(FMatch& m, const PostRoute& r, int t) {
    FCommands c;
    // The primary guard now keeps the opening drive. Feed slot zero
    // through an ordinary pass before taking over the post approach.
    constexpr int feed=234;
    if (!r.rotation && t==feed) {
        m.Human=0;
        m.Selected=m.Owner;
        c.Pass=true;
        c.PassTarget=0;
        c.Move=(m.A[0].P-m.A[m.Owner].P).GetSafeNormal();
        return c;
    }
    if (t<(r.rotation ? 110 : feed) || (!r.rotation && m.Selected!=0)) return c;
    if (t<r.post) {
        const auto dir=V2(r.rotation ? -1 : 1,0).GetRotated(r.degrees);
        c.Move=V2(float(dir.X),float(dir.Y));
        c.Turbo=r.rotation && t<(r.rotation==4 ? 250 : 220);
    } else {
        c.Post=t<r.shoot+45;
        c.Shoot=t==r.shoot;
        c.ShootHeld=t>=r.shoot && c.Post;
        c.Release=t==r.shoot+45;
    }
    return c;
}
}

CORE_TEST(PostFlight, "Core.PostFlight")
bool PostFlight::RunTest(const FString&) {
    for (auto r : {home,
                   PostRoute{4,9,302,329,359,378,406,431,true},
                   PostRoute{3,-3,299,327,358,377,405,430,false}}) {
        FMatch m;
        StartPostRoute(m,r.rotation);
        const int i=r.rotation ? 3 : 0;
        auto& p=m.A[i];
        V2 takeoff, direction;
        for (int t=0; t<=r.ready; ++t) {
            const auto before=p.P;
            m.Step(PostDt,PostInput(m,r,t));
            if (t<r.post) continue;
            TestFalse("Remains on court",m.OffCourt(i));
            if (t<r.shoot) TestTrue("Sustained backdown",p.Post.Backing());
            if (t==r.shoot) {
                TestTrue("Reserved post turn",p.PostTurnS>0 && p.Finish==EFinish::Fade);
                direction=p.Lean;
            }
            if (t<r.release) TestTrue("Live possession",m.Owner==i && m.Phase==EPlay::Carry);
            if (t==r.lift-1) takeoff=p.P;
            if (t<=r.land) TestTrue("Support and landing", (m.Height(i)>1.e-5)==(t>=r.lift && t<r.land));
            if (t>=r.lift && t<r.land) {
                // Measure actual court displacement including the old clamp,
                // the release step and the complete airborne follow-through.
                const auto delta=p.P-before;
                TestTrue("No airborne halt",(delta|direction)>.019);
                if (!r.contested)
                    TestTrue("Free tangent",(delta-direction*(1.375/60.)).Size()<.00001);
            }
            if (t==r.release) {
                TestTrue("On-time shot",m.Phase==EPlay::Shot && m.Owner==i);
                TestTrue("Live pressure",bool(m.Contested)==r.contested);
                TestTrue("Release placement",(p.P-takeoff-direction*(1.375/3.)).Size()<.00001);
            }
            if (t==r.land)
                TestTrue("Touchdown travel",((p.P-takeoff)|direction)>1.0 && ((p.P-takeoff)|direction)<1.11);
            if (t>=r.release) TestTrue("Recovery clock",(p.Free() && !p.PoseTime)==(t==r.ready));
        }
    }
    return passed;
}

CORE_TEST(PostFlightAccess, "Core.PostFlightAccess")
bool PostFlightAccess::RunTest(const FString&) {
    // Natural defender block on the opposite approach angle.
    FMatch m;
    StartPostRoute(m,4);
    for (int j : m.Opponents(3)) {
        m.Data[j].Vertical=70;
        m.Data[j].Block=75;
        m.A[j].VerticalM=m.Data[j].VerticalBonusM();
    }
    const PostRoute block{4,2,266,300,330,349,0,0,true};
    const int denial=block.release+4;
    for (int t=0; t<=denial; ++t) {
        m.Step(PostDt,PostInput(m,block,t));
        if (t==block.shoot) TestTrue("Turn accepted",m.A[3].PostTurnS>0 && m.A[3].Finish==EFinish::Fade);
        if (t==block.release) TestTrue("Contested release",m.Phase==EPlay::Shot && m.Owner==3 && m.Contested);
        if (t>=block.release) TestTrue("First block on time",bool(m.BlockedAttempt)==(t==denial));
    }
    // An early button-up after commitment still owes the full post turn.
    FMatch committed;
    StartPostRoute(committed,0);
    constexpr int releaseButton=home.shoot+12;
    for (int t=0; t<=home.release; ++t) {
        auto c=PostInput(committed,home,t);
        if (t>=releaseButton) {
            c={};
            c.Release=t==releaseButton;
        }
        committed.Step(PostDt,c);
        if (t>=releaseButton && t<home.release)
            TestTrue("No early release",committed.Owner==0 && committed.Phase==EPlay::Carry && committed.A[0].Committed);
    }
    TestTrue("Committed release",committed.Phase==EPlay::Shot && committed.Owner==0);

    // Release Post to drive both before and after the defender seats.
    for (int exit : {308,318,327}) {
        FMatch away;
        StartPostRoute(away,4);
        const PostRoute jade{4,-2,303,330,360,379,407,432,true};
        for (int t=0; t<=exit; ++t) {
            auto c=PostInput(away,jade,t);
            if (t==exit) {
                TestTrue("Exit from post",away.A[3].Post.Backing());
                c.Post=false;
                c.Move=V2(-.8,.6);
                c.Turbo=true;
            }
            away.Step(PostDt,c);
        }
        const auto& p=away.A[3];
        TestTrue("Immediate exit without flight",!p.Post.Backing() && !p.PostTurnS &&
                 !p.FadePickup.Follow && !p.Hold && away.Owner==3 && away.Phase==EPlay::Carry);
    }
    return passed;
}

CORE_TEST(PostFlightBoundary, "Core.PostFlightBoundary")
bool PostFlightBoundary::RunTest(const FString&) {
    FMatch m;
    StartPostRoute(m,3);
    const PostRoute edge{3,-2,331,353,384,403,431,456,false};
    for (int t=0; t<=431; ++t) {
        const auto before=m.A[3].P;
        m.Step(PostDt,PostInput(m,edge,t));
        if (t==353) TestTrue("Boundary turn",m.A[3].PostTurnS>0);
        if (t==403) TestTrue("Boundary shot",m.Phase==EPlay::Shot && m.Owner==3);
        if (t>=403) TestFalse("Court limit",m.OffCourt(3));
        if (t>=424 && t<431) {
            TestTrue("Airborne at boundary",m.Height(3)>0);
            TestEqual("Normal travel stops",m.A[3].P.X,-m.T.Length*.5,.00001);
            TestTrue("Tangential travel continues",m.A[3].P.Y>before.Y);
        }
    }
    return passed;
}

CORE_TEST(PostFlightIsolation, "Core.PostFlightIsolation")
bool PostFlightIsolation::RunTest(const FString&) {
    FMatch m;
    StartPostRoute(m,4);
    for (int t=0; t<=322; ++t) {
        FCommands c;
        if (t>=110 && t<233) {
            c.Move=V2(-.996129850025381,-.08789381029635715);
            c.Turbo=true;
        } else if (t>=233 && t<269) {
            c.Move=V2(.9814692838196399,.19161953167295592);
            c.ShootHeld=true;
            c.ScoreMove=c.Shoot=t==233;
        }
        c.Release=t==269;
        m.Step(PostDt,c);
        auto& p=m.A[3];
        if (t==233) TestTrue("Attached one-leg pickup",p.ScoreStyle==EScoreStyle::OneLegFade && p.FadePickup.GripZ>0);
        if (t>=233 && t<=298) {
            TestFalse("No post turn",p.PostTurnS>0);
            TestTrue("Unchanged fade lift",(m.Height(3)>0)==(t>=250 && t<298));
        }
        if (t==269) TestTrue("Existing release",m.Phase==EPlay::Shot && m.Contested && m.Owner==3);
        if (t==322) TestTrue("Existing recovery",p.Free() && !p.PoseTime);
    }
    return passed;
}

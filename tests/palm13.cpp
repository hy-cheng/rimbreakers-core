#include "roster/roster.h"
#include "SpinPickup.h"
#include "fixture.h"

CORE_TEST(Palm13, "Core.SpinPickup.Presentation")
bool Palm13::RunTest(const FString&)
{
    // Replay from tipoff. No placement, timing or possession overrides.
    for (int hz : {60,120,144}) for (bool angled : {false,true})
    {
        const FName slots[]={"kai","nour_el_sayed","dani_reyes","freya_lindqvist",
                             "mina_takahashi","val_kovacs"};
        FMatch m;
        m.Start(0,1,slots,180,false);
        RimBridge::ConfigureMatch(m,false);
        const int press=angled ? 275 : 274;
        const V2 approach=angled ? V2(.9902680516243f,.13917310535908f)
                                 : V2(.996129850025381f,.08789381029635715f);
        const V2 drive=angled ? V2(1,0) : V2(.9439761062768286f,.3300138039210449f);
        bool seen=false, secured=false, queued=false;
        for (int n=0;n*60<(press+64)*hz;++n)
        {
            int t=n*60/hz;
            bool edge=n==0 || (n-1)*60/hz!=t;
            const int end=press+(angled?36:42);
            FCommands c;
            if (t>=110 && t<press) { c.Move=approach; c.Turbo=true; }
            if (t>=press && t<end) { c.Move=drive; c.Turbo=!angled; c.ShootHeld=true; }
            c.Shoot=c.ScoreMove=edge && t==press;
            c.Release=edge && t==end;
            m.Step(1.f/hz,c);
            if (t==press && edge) queued=m.A[0].RimPress>0;
            auto sample=SpinPickup::Read(m,0);
            if (!sample) continue;
            const auto& s=m.Stroke;
            if (sample->pending)
            {
                seen=true;
                TestTrue("Exposed tangent preserved",
                    (m.Ball-s.Origin-s.V*s.T).Size()<1.e-6 &&
                    FMath::Abs(m.Z-(s.Z0+s.T*(s.V0-4.905*s.T)))<1.e-6);
            }
            else if (!secured)
            {
                const double tHit=s.T-s.Age;
                constexpr double eps=1.e-6;
                const double closing=(SpinPickup::PalmGap(s,tHit-eps)-
                                      SpinPickup::PalmGap(s,tHit+eps))/(2*eps);
                TestTrue("Continuous contact under unchanged closure limits",
                    seen && FMath::Abs(SpinPickup::PalmGap(s,tHit))<1.e-6 &&
                    closing>0 && closing<5 && !m.A[0].Air && m.Height(0)<=UE_KINDA_SMALL_NUMBER);
                secured=true;
            }
        }
        if (angled && hz==144)
            TestTrue("Rim queue still owns the long entry",queued && !seen && !secured);
        else
            TestTrue("Exposed return reaches the hand",seen && secured && !queued);
    }
    return passed;
}

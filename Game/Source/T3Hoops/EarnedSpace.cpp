#include "ShotOpenness.h"
#include "DribbleRead.h"
#include "Match.h"

// Earned space (design/live/BASKETBALL_FIRST.md, "Shot openness"). Owned by Gameplay 9: a defender
// who bites gets his contest scaled for a short window (bites x0.5 for 0.8 s, bites terribly x0.2
// for 1.0 s, jab or pump reactions likewise; a screen holds him for the rest of its span; ends early
// once he is back within 0.9 m and facing). One clock for shot math, the HUD, the AI and G5's
// pressure clearance.
// Gameplay 8's ShotOpenness::Read calls this for every opponent. DribbleRead::Earn registers the
// bite where the read resolves; DribbleRead::TrackEarned ends it early once he is back (latched).
namespace ShotOpenness
{
FEarned Earned(const FMatch& M, int J)
{
    if (J<0 || J>=M.PlayerCount()) return {};
    const auto& E=M.A[J].EarnedBite;
    if (!E.Tier || E.Until<=M.Live) return {};
    const auto& R=DribbleRead::Rules();
    FEarned Out;
    Out.Scale=E.Tier==2 ? R.EarnTerriblyScale : R.EarnBitesScale;
    Out.Source=E.Source==4 ? TEXT("screen") : E.Source==3 ? TEXT("pump") : E.Source==2 ? TEXT("jab") :
        E.Tier==2 ? TEXT("bites terribly") : TEXT("bites");
    Out.Until=E.Until;
    return Out;
}
}

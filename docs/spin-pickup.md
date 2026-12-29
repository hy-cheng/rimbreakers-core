# Spin pickup observation for C12

Read SpinPickup::Read(match, slot) after each authoritative Step. Send null for
absence, otherwise send Sample::Pack() to applySpinPickup in examples/spin-pickup.mjs.
Call for each player even on disappearance. Consumers receive an optional player
property with the following shape.

```ts
spinPickup?: {
  pending: boolean
  hand: 1 | -1
  pos: [number, number, number]
  vel: [number, number, number]
  fraction: number
  ageS: number
  palmGapM: number
}
```

The 11 doubles in order are pending (1/0), hand, XYZ, Vx Vy Vz, fraction,
ageS and palmGapM. Native X and Y are horizontal court coordinates in metres,
Z is height above floor. Velocity is world m/s. The example assumes renderer
[X,Z,Y]. For another court mapping pass the host's usual point and vector
functions, omitting translations for velocity. Transform once. Hand is
anatomical incoming side (+1 right, -1 left), independent of camera, later
switches or axis swaps. With native facing (fx,fy), the positive side is
(-fy,fx). Verify the installed host mapping separately.

The position is the actual post-step ball centre. Pending velocity is the
ballistic tangent. Once secured it is the full latest step's centre difference
divided by actual dt, including the crossing step. It is an interval average.
Pending fraction and ageS both equal -1. At receipt fraction is the crossing
offset from the prior sample divided by that step's duration, latched in [0,1].
Age in seconds starts with the remaining fraction of the crossing step.

Pending palmGapM = modeled palm Z minus (ball centre Z + 0.135 m).
Use the G5 double curve before height storage rounding. Positive means palm
above top, negative means top above palm. A rejected crossing may remain
pending with a negative value. This scalar measures vertical clearance on
the tracked return axis. It cannot measure mesh distance or prove possession.
After receipt it is exactly zero by convention. Do not substitute a visual radius.

G5 continues the prior horizontal secant and rising flight under 9.81 m/s².
The palm height is 1.16 - 0.23 (0.5 + 0.5 cos(2π(phase + Hz t - 0.045)))
in metres from the command origin at the preceding sample. Palm13 adds the
integrated presentation lift described below before evaluating contact. The crossing
requires support, positive relative closing speed below 5 m/s, correct side,
forward and arm reach checks. Gameplay ownership alone cannot certify grip.
The initial free phase is below 0.36. Already attached entries including
held Jade have no record. A failed return can become loose. No observer
authorizes a catch, possession, contest, extra hold or animation command.

The pocket curve takes 0.16 s from contact, then joins ordinary native carry
over 0.22 s. On completion use the same authoritative ball stream. Do not
extend the record or snap to an independently placed mesh. Compare both
centres on the same tick in the same basis before diagnosing any render gap.

## Replay and binding

Recompute from inputs with the matching engine and configuration. G6 reuses
G5's unused Floor double for ContactFraction and updates Last, LastZ and Step
during secured travel. Active state bytes can differ. The observed GCC 14.2
x86-64 sizes for G5 and G6 were 58408 bytes for FMatch, 192 for FApproachStroke
and 1592 for FHooper. In-process copies preserve continuity. Neither native
layout nor the optional 88-byte scalar payload defines a portable save.
A mid-motion snapshot needs the stroke including crossing fraction, previous
centre, step duration and all gameplay state. Replay from tipoff if missing.
Pair generated JS and WASM from one build and version the optional transport.
The example consumes explicit scalars and does not install a binding.
No deployed Web, C7 or cross-version snapshot compatibility is asserted.

Run the match.spin_pickup CTest and node tests/spin_pickup.mjs.

## G7 missed pickup and C12 integration

The pre-command beat is a cycle fraction. Subject to the existing history
and eligibility checks, [0.36,0.64] is attached. Above 0.64 the approach is
inactive. At zero or insufficient elapsed return time there is no tangent.
The G7 donor also moved an already attached ball through its internal pocket.
C12 keeps the ordinary held lay gather instead. There is no spinPickup on
this path. The one-step internal Caught marker only records existing contact.
Absence alone cannot distinguish a held ball, unsupported history, cancellation,
a lost return or a completed join. Read the actual match phase and ball centre.

Pending means no secured hand. The modeled palm is a vertical timing curve.
Its inferred XY tracks the incoming centre and cannot locate a rendered palm.
The native incoming side is (−face.Y,face.X) times hand. At the solved
crossing require projection onto that side strictly greater than 0.135 m,
forward and reach checks, grounded support and relative vertical closure
strictly between 0 and 5 m/s. A negative pending gap can persist after a
horizontal or reach rejection. Never clamp it to contact or synthesize grip.
With a 0.149 m fitted radius the same vertical plane would give a top
clearance 0.014 m smaller while pending. Solve the fitted hand against the
fixed centre and visual sphere. Keep the native radius, timestamps, centre,
velocity and secured zero unchanged.

A failed return follows its free path until support ends or ascent stops.
Cancel once. ContinueFlight passes the measured world tangent into ordinary
loose pursuit, floor, hardware, boundary and recovery processing. No new
scatter, speed cap, travel cap or immediate second integration is appropriate.
The 4.2 m/s and 4.8 m defaults still constrain generated launch impulses.
The legacy 12 m/s horizontal and 9 m/s vertical gather limits are separate.
G5 derives horizontal velocity from consecutive centres. It does not guarantee
a speed bound for corrupted snapshots. Invalidate discontinuous history at
restore or substitution instead of treating a teleport as an impulse.

C12 shares BeginLoose and LooseRace::ContinueFlight with Between. Only
the missed spin tags Spill.FailedPickup. On a defensive recovery or out it
charges Last once. The separate Between self-loss uses LooseMove in Change.
A pass retains its passer accounting. Do not synthesize a release, an assist,
a field goal, another flight step or a possession award from either observer.

## Web9 and snapshot boundaries

FMatch::Stroke is internal spin history. Never export it as p.stroke.
Use StrokeView::Read for p.stroke and SpinPickup::Read for p.spinPickup.
Read them on the same completed step. Preserve the previous StrokeView
sample across normal steps. A missing previous sample, pause or nonpositive
dt invalidates velocity and edges. On a seek, restart, substitution or
discontinuous restore discard presentation history and seed with a fresh read.
While a spin is pending or joining, do not animate an ordinary bounce
or split from the generic velocity stream. A live Between or its pending
retreat excludes spin acquisition. The two centre streams are observations
of one ball.

Map Owner, Hand, Source and Stage to owner, hand, source and stage.
Map Position.X/Y, Z, Velocity.X/Y, Vz to x, y, z, vx, vy, vz in native SI.
Map Age (seconds), Phase (dimensionless), SplitActive, SplitStarted,
VelocityValid, SplitFloor, Received and Settled to lower camel case.
Stage numbers 0 through 9 are None, OrdinaryDown, OrdinaryUp, OrdinaryCatch,
Load, SplitDown, SplitUp, Receive, Settle and Unresolved. Only splitActive
identifies physical split ownership. Its free stages are 1, 2, 5 and 6.
Held stages are 4, 7 and 8. Stage 1 or 2 can also be passive. The phase
ratio can exceed one. Received is a hand edge, including ordinary contacts.
Require stage 7 and splitActive for the opposite split catch. Use the same
native-to-world basis exactly once for both streams. Keep anatomical hand
signs independent of camera. Do not mirror a point twice or swap spin yaw
by hand sign.

The replay source of truth is the complete input history with the matching
engine, seed, slots, configuration and step durations. For a versioned
mid-action snapshot preserve the entire authoritative match, including
all RNG streams, player commands and queues, clocks, ball, previous positions,
DribbleBeat, HandleBeat, CarryTurn, FreeBeat, PalmOwner, PalmLeft, Split
(including Motor), Last, LooseMove and Spill including FailedPickup.
The additional spin state requires I, Left, Requested, Caught, Origin, V,
Grip, Z0, T, ContactFraction, V0, GripZ, GripVz, Age, Previous, Valid,
Side, Last, Incoming, LastZ, Secant, Step, Phase and Hz. Preserve doubles,
float precision, flags and signed slot IDs explicitly. Last in this
structure is the previous centre, distinct from FMatch::Last. Reconstruct
from tipoff if any required field is missing. A copied native object is
only a same-build in-process control. The 11-double (88 byte) observer
payload cannot restore play. Rebuild JS and WASM together and use a
versioned binding. No deployed binding or portable save codec is installed
by this patch.

Run match.spin_integration, match.spin_miss, match.spin_pickup and
node tests/spin_pickup.mjs alongside the original regression suites.

## Palm13 isolated trial

Only exposed Spin returns use the added palm lift. The measured initial
vertical ball tangent V0 sets a peak additional palm speed in m/s of
clamp(0.5 (V0 - 7), 0, 0.30). These are trial parameters. For elapsed seconds
t from the preceding sample, set u = clamp(t / 0.12, 0, 2). The added speed
is half the peak times (1 - cos(pi u)). Its integral in metres is 0.06 times
the peak times (u - sin(pi u) / pi). Both begin at zero. PalmGap and relative
closure use the same motion. No extra motion is applied to the ball.
Use the native observer for the signed gap. Do not add this lift again.

During the first 0.18 s, grounded inward relative motion presents the
incoming shoulder through the existing rate-limited turn. Its aim adjustment
peaks at half a degree, scales smoothly from 0 to 2 m/s inward speed and
tapers with sin²(pi t / 0.18). It may finish during secured travel. Sample
the resulting player facing once. The actual facing still defines the side
and forward tests. Hand, radius, closure limits, support and arm bounds,
ordinary held handling, loss processing and the rim buffer are unchanged.

Run match.palm13 alongside the existing Spin tests. The added histories use
the recorded KaiMinus control and a fixed forward stick after an 8-degree
approach. The 144 Hz angled approach still enters the ordinary rim queue.

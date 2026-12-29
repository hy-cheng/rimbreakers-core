// Adapter for a host returning SpinPickup::Sample::Pack() or null.
// Default convention: native court +X/+Y map to renderer +X/+Z, height to +Y.
// Pass the host's existing point and vector transforms for any other convention.
const yUp = ([x, y, z]) => [x, z, y];

/**
 * @typedef {{pending:boolean, hand:1|-1, pos:[number,number,number],
 * vel:[number,number,number], fraction:number, ageS:number, palmGapM:number}} SpinPickup
 */

/** Apply to a player object, including reused ones. Input is in native axes. */
export function applySpinPickup(player, packed, point = yUp, vector = yUp) {
    if (packed == null) {
        delete player.spinPickup;
        return;
    }
    if (packed.length !== 11 || !Array.from(packed).every(Number.isFinite)) {
        throw new TypeError("Invalid spin pickup sample");
    }
    const [pending, hand, x, y, z, vx, vy, vz, fraction, ageS, palmGapM] = packed;
    if ((pending !== 0 && pending !== 1) || (hand !== 1 && hand !== -1) ||
        (pending ? fraction !== -1 || ageS >= 0 : fraction < 0 || fraction > 1 || ageS < 0 || palmGapM !== 0)) {
        throw new RangeError("Invalid spin pickup state");
    }
    player.spinPickup = {
        pending: pending === 1, hand, pos: point([x, y, z]),
        vel: vector([vx, vy, vz]), fraction, ageS, palmGapM
    };
}

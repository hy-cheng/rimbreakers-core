import assert from "node:assert/strict";
import { applySpinPickup } from "../examples/spin-pickup.mjs";
const p = {};
const free = [1, 1, 3, 4, 5, 6, 7, 8, -1, -1, -0.001];
applySpinPickup(p, free);
assert.deepEqual(p.spinPickup, {
    pending:true, hand:1, pos:[3,5,4], vel:[6,8,7], fraction:-1, ageS:-1, palmGapM:-0.001
});
applySpinPickup(p, [0,-1,3,4,5,6,7,8,0.25,0.0125,0],
    ([x,y,z]) => [10-x,z,y], ([x,y,z]) => [-x,z,y]);
assert.deepEqual(p.spinPickup, {
    pending:false, hand:-1, pos:[7,5,4], vel:[-6,8,7], fraction:0.25, ageS:0.0125, palmGapM:0
});
applySpinPickup(p, null);
assert.ok(!("spinPickup" in p));
assert.throws(() => applySpinPickup(p, free.slice(0,10)), TypeError);
assert.throws(() => applySpinPickup(p, [0,-1,3,4,5,6,7,8,0.25,0.0125,0.1]), RangeError);

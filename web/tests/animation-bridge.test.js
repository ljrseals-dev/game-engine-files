import test from "node:test";
import assert from "node:assert/strict";
import { validateClip, sampleTrack } from "../animation/animation-bridge.js";

const clip = { schemaVersion: 1, id: "t", name: "Test", duration: 1, frameRate: 60, loop: false,
  tracks: [{ target: "actor", property: "position", type: "vec3", keyframes: [
    { time: 0, value: [0, 0, 0], easing: "linear" }, { time: 1, value: [10, 4, 2], easing: "linear" }] }] };

test("accepts a valid shared animation definition", () => assert.deepEqual(validateClip(clip), []));
test("rejects non-monotonic keyframe times", () => {
  const bad = structuredClone(clip); bad.tracks[0].keyframes[1].time = 0;
  assert.ok(validateClip(bad).some(x => x.includes("increasing")));
});
test("samples vector tracks deterministically", () => assert.deepEqual(sampleTrack(clip.tracks[0], .5), [5, 2, 1]));
test("rejects duplicate target/property tracks", () => {
  const bad = structuredClone(clip); bad.tracks.push(structuredClone(bad.tracks[0]));
  assert.ok(validateClip(bad).some(x => x.includes("duplicates")));
});
test("rejects invalid loop, property, and interpolation identifiers", () => {
  const bad = structuredClone(clip); bad.loop = "yes"; bad.tracks[0].property = "unknown";
  bad.tracks[0].keyframes[0].easing = "elastic";
  const errors = validateClip(bad);
  assert.ok(errors.some(x => x.includes("loop")));
  assert.ok(errors.some(x => x.includes("property")));
  assert.ok(errors.some(x => x.includes("easing")));
});
test("JSON interchange round-trips without changing the validated document", () => {
  const copy = JSON.parse(JSON.stringify(clip));
  assert.deepEqual(validateClip(copy), []); assert.deepEqual(copy, clip);
});


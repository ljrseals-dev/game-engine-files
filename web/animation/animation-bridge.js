// Shared JSON contract validator and deterministic sampler. No engine or DOM dependency.
export const ANIMATION_SCHEMA_VERSION = 1;
const finite = Number.isFinite;
const TYPES = new Set(["scalar", "vec3", "quaternion", "color"]);
const PROPERTIES = new Set(["position", "rotation", "scale", "opacity", "color", "custom"]);
const EASINGS = new Set(["step", "linear", "smooth"]);

export function validateClip(clip) {
  const errors = [];
  if (!clip || typeof clip !== "object") return ["clip must be an object"];
  if (clip.schemaVersion !== ANIMATION_SCHEMA_VERSION) errors.push("unsupported schemaVersion");
  if (typeof clip.id !== "string" || !clip.id.trim()) errors.push("id is required");
  if (typeof clip.name !== "string" || !clip.name.trim()) errors.push("name is required");
  if (!finite(clip.duration) || clip.duration < 0) errors.push("duration must be finite and non-negative");
  if (!finite(clip.frameRate) || clip.frameRate <= 0 || clip.frameRate > 1000) errors.push("frameRate must be in (0, 1000]");
  if (typeof clip.loop !== "boolean") errors.push("loop must be a boolean");
  if (!Array.isArray(clip.tracks)) errors.push("tracks must be an array");
  const trackIdentities = new Set();
  if (!Array.isArray(clip.tracks)) return errors;
  clip.tracks.forEach((track, ti) => {
    const prefix = `tracks[${ti}]`;
    if (!track || typeof track !== "object") { errors.push(`${prefix} must be an object`); return; }
    if (typeof track.target !== "string" || !track.target.trim()) errors.push(`${prefix}.target is required`);
    const identity = String(track.target) + "\u001f" + String(track.property) + "\u001f" + String(track.customProperty ?? "");
    if (typeof track.target === "string" && track.target.trim()) {
      if (trackIdentities.has(identity)) errors.push(`${prefix} duplicates a target/property track identifier`);
      trackIdentities.add(identity);
    }
    if (!PROPERTIES.has(track.property)) errors.push(`${prefix}.property is invalid`);
    if (track.property === "custom" && (typeof track.customProperty !== "string" || !track.customProperty.trim())) errors.push(`${prefix}.customProperty is required`);
    if (!TYPES.has(track.type)) errors.push(`${prefix}.type is invalid`);
    if (!Array.isArray(track.keyframes) || track.keyframes.length === 0) { errors.push(`${prefix}.keyframes must be non-empty`); return; }
    let previous = -1;
    track.keyframes.forEach((key, ki) => {
      const kp = `${prefix}.keyframes[${ki}]`;
      if (!key || !finite(key.time) || key.time < 0 || key.time > clip.duration || key.time <= previous) errors.push(`${kp}.time must be finite, increasing, and within duration`);
      else previous = key.time;
      if (!EASINGS.has(key.easing)) errors.push(`${kp}.easing is invalid`);
      const expected = track.type === "scalar" ? 1 : track.type === "vec3" ? 3 : 4;
      if (!Array.isArray(key.value) || key.value.length !== expected || !key.value.every(finite)) errors.push(`${kp}.value must contain ${expected} finite number(s)`);
    });
  });
  return errors;
}

export function sampleTrack(track, seconds) {
  const keys = track.keyframes;
  if (!keys.length) return [];
  if (!(seconds > keys[0].time)) return [...keys[0].value];
  if (seconds >= keys.at(-1).time) return [...keys.at(-1).value];
  let lo = 0, hi = keys.length - 1;
  while (lo + 1 < hi) { const m = (lo + hi) >> 1; if (keys[m].time <= seconds) lo = m; else hi = m; }
  const a = keys[lo], b = keys[hi];
  if (a.easing === "step") return [...a.value];
  let t = (seconds - a.time) / (b.time - a.time);
  if (a.easing === "smooth") t = t * t * (3 - 2 * t);
  const out = a.value.map((v, i) => v + (b.value[i] - v) * t);
  if (track.type === "quaternion") {
    const n = Math.hypot(...out);
    if (n > 0) return out.map(v => v / n);
  }
  return out;
}

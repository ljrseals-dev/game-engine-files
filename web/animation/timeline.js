import { validateClip } from "./animation-bridge.js";
import { createAnimeRuntime } from "./anime-runtime.js";

const $ = (id) => document.getElementById(id);
const state = { clip: null, playback: null, zoom: 1, selected: 0 };

function seedClip() {
  return { schemaVersion: 1, id: "editor-demo", name: "Motion Study", duration: 2, frameRate: 60, loop: true,
    tracks: [{ target: "preview-cube", property: "position", type: "vec3", keyframes: [
      { time: 0, value: [0, 0, 0], easing: "smooth" }, { time: 1, value: [180, 0, 0], easing: "smooth" },
      { time: 2, value: [0, 0, 0], easing: "smooth" }] },
    { target: "preview-cube", property: "rotation", type: "scalar", keyframes: [
      { time: 0, value: [0], easing: "linear" }, { time: 2, value: [360], easing: "linear" }] }] };
}
function draw() {
  const clip = state.clip;
  $("clip-name").textContent = clip.name;
  $("duration").textContent = `${clip.duration.toFixed(2)} s`;
  $("tracks").replaceChildren();
  clip.tracks.forEach((track, index) => {
    const row = document.createElement("div"); row.className = "track-row" + (index === state.selected ? " selected" : "");
    row.innerHTML = `<span class="track-name"></span><div class="track-lane"></div>`;
    row.querySelector(".track-name").textContent = `${track.target} · ${track.property}`;
    const lane = row.querySelector(".track-lane");
    track.keyframes.forEach(key => {
      const mark = document.createElement("button"); mark.className = "keyframe";
      mark.style.left = `${clip.duration ? key.time / clip.duration * 100 : 0}%`;
      mark.title = `${key.time.toFixed(3)}s`; mark.setAttribute("aria-label", `Keyframe at ${key.time} seconds`);
      mark.addEventListener("click", () => { state.selected = index; $("scrubber").value = key.time; seek(); draw(); });
      lane.append(mark);
    });
    row.addEventListener("click", () => { state.selected = index; draw(); });
    $("tracks").append(row);
  });
  $("scrubber").max = String(clip.duration);
  $("scrubber").step = String(1 / clip.frameRate);
}
function seek() { state.playback?.seek(Number($("scrubber").value)); $("time-readout").textContent = `${Number($("scrubber").value).toFixed(3)} s`; }
function validateAndLoad() {
  let parsed;
  try { parsed = JSON.parse($("json-source").value); } catch (e) { $("status").textContent = `JSON error: ${e.message}`; return; }
  const errors = validateClip(parsed);
  if (errors.length) { $("status").textContent = errors.join(" · "); return; }
  state.playback?.pause(); state.clip = parsed; state.playback = null; draw(); $("status").textContent = "Animation definition validated.";
}
function download() {
  const blob = new Blob([JSON.stringify(state.clip, null, 2)], { type: "application/json" });
  const url = URL.createObjectURL(blob); const a = document.createElement("a");
  a.href = url; a.download = `${state.clip.id}.animation.json`; a.click(); URL.revokeObjectURL(url);
}
function init() {
  state.clip = seedClip(); $("json-source").value = JSON.stringify(state.clip, null, 2); draw();
  const runtime = createAnimeRuntime({ resolveTarget: id => $(id) });
  const start = () => { state.playback?.pause(); state.playback = runtime.play(state.clip, { onFrame: seconds => {
    $("scrubber").value = String(seconds); $("time-readout").textContent = `${seconds.toFixed(3)} s`;
  }}); state.playback.play(); };
  $("play").addEventListener("click", start);
  $("pause").addEventListener("click", () => state.playback?.pause());
  $("stop").addEventListener("click", () => { state.playback?.pause(); state.playback?.seek(0); $("scrubber").value = "0"; seek(); });
  $("scrubber").addEventListener("input", seek);
  $("zoom-in").addEventListener("click", () => { state.zoom = Math.min(4, state.zoom * 1.25); $("tracks").style.setProperty("--timeline-zoom", state.zoom); });
  $("zoom-out").addEventListener("click", () => { state.zoom = Math.max(.5, state.zoom / 1.25); $("tracks").style.setProperty("--timeline-zoom", state.zoom); });
  $("validate").addEventListener("click", validateAndLoad); $("export").addEventListener("click", download);
  $("json-source").addEventListener("change", validateAndLoad);
  $("status").textContent = "Ready · local demo clip loaded.";
}
init();

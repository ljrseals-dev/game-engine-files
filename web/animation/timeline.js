import { validateClip, sampleTrack } from "./animation-bridge.js";
import { createAnimeRuntime } from "./anime-runtime.js";

const $ = (id) => document.getElementById(id);
const state = { clip: null, playback: null, zoom: 1, selectedTrack: 0, selectedKey: null,
  clipboard: null, undo: [], redo: [], drag: null, graphDrag: null };

function seedClip() {
  return { schemaVersion: 1, id: "editor-demo", name: "Motion Study", duration: 2, frameRate: 60, loop: true,
    tracks: [{ target: "preview-cube", property: "position", type: "vec3", keyframes: [
      { time: 0, value: [0, 0, 0], easing: "smooth" }, { time: 1, value: [180, 0, 0], easing: "smooth" },
      { time: 2, value: [0, 0, 0], easing: "smooth" }] },
    { target: "preview-cube", property: "rotation", type: "scalar", keyframes: [
      { time: 0, value: [0], easing: "linear" }, { time: 2, value: [360], easing: "linear" }] }] };
}
function snapshot() { state.undo.push(structuredClone(state.clip)); if (state.undo.length > 100) state.undo.shift(); state.redo.length = 0; }
function syncData() { $("json-source").value = JSON.stringify(state.clip, null, 2); }
function currentTime() { return Number($("scrubber").value); }
function frameTime(seconds) { return Math.round(seconds * state.clip.frameRate) / state.clip.frameRate; }
function setStatus(message) { $("status").textContent = message; }
function draw() {
  const clip = state.clip;
  $("clip-name").textContent = clip.name;
  $("duration").textContent = `${clip.duration.toFixed(2)} s`;
  $("tracks").replaceChildren();
  clip.tracks.forEach((track, index) => {
    const row = document.createElement("div");
    row.className = "track-row" + (index === state.selectedTrack ? " selected" : "");
    row.innerHTML = `<span class="track-name"></span><div class="track-lane"></div>`;
    row.querySelector(".track-name").textContent = `${track.target} · ${track.property}`;
    const lane = row.querySelector(".track-lane");
    track.keyframes.forEach((key, keyIndex) => {
      const mark = document.createElement("button");
      mark.className = "keyframe" + (state.selectedKey?.track === index && state.selectedKey?.key === keyIndex ? " active" : "");
      mark.style.left = `${clip.duration ? key.time / clip.duration * 100 : 0}%`;
      mark.title = `${key.time.toFixed(3)}s · ${key.easing}`;
      mark.setAttribute("aria-label", `Keyframe at ${key.time} seconds`);
      mark.addEventListener("click", event => {
        event.stopPropagation(); state.selectedTrack = index; state.selectedKey = { track: index, key: keyIndex };
        $("scrubber").value = String(key.time); seek(); draw();
      });
      mark.addEventListener("pointerdown", event => {
        event.preventDefault(); event.stopPropagation();
        snapshot();
        state.selectedTrack = index;
        state.selectedKey = { track: index, key: keyIndex };
        state.drag = { track: index, key: keyIndex, marker: mark, lane };
        lane.setPointerCapture(event.pointerId);
        mark.classList.add("active");
      });
      lane.append(mark);
    });
    lane.addEventListener("pointermove", event => {
      if (!state.drag || state.drag.track !== index) return;
      const rect = lane.getBoundingClientRect();
      const ratio = Math.max(0, Math.min(1, (event.clientX - rect.left) / Math.max(rect.width, 1)));
      const keys = clip.tracks[index].keyframes;
      const keyIndex = state.drag.key;
      const min = keyIndex > 0 ? keys[keyIndex - 1].time + 1 / clip.frameRate : 0;
      const max = keyIndex + 1 < keys.length ? keys[keyIndex + 1].time - 1 / clip.frameRate : clip.duration;
      const next = Math.max(min, Math.min(max, frameTime(ratio * clip.duration)));
      keys[keyIndex].time = next;
      state.drag.marker.style.left = `${clip.duration ? next / clip.duration * 100 : 0}%`;
      state.drag.marker.title = `${next.toFixed(3)}s · ${keys[keyIndex].easing}`;
      $("scrubber").value = String(next); seek();
    });
    const finishDrag = () => {
      if (!state.drag || state.drag.track !== index) return;
      const moved = state.drag;
      state.drag = null;
      const keys = clip.tracks[index].keyframes;
      const movedKey = keys.splice(moved.key, 1)[0];
      keys.push(movedKey); keys.sort((a, b) => a.time - b.time);
      state.selectedKey = { track: index, key: keys.indexOf(movedKey) };
      syncData(); draw(); setStatus("Keyframe moved · frame-snapped.");
    };
    lane.addEventListener("pointerup", finishDrag);
    lane.addEventListener("pointercancel", finishDrag);
    row.addEventListener("click", () => { state.selectedTrack = index; state.selectedKey = null; draw(); });
    $("tracks").append(row);
  });
  $("scrubber").max = String(clip.duration);
  $("scrubber").step = String(1 / clip.frameRate);
  renderGraph();
}
function seek() {
  state.playback?.seek(currentTime());
  $("time-readout").textContent = `${currentTime().toFixed(3)} s`;
}
function addKey() {
  const track = state.clip.tracks[state.selectedTrack];
  if (!track) return setStatus("Select a track first.");
  const time = frameTime(currentTime());
  if (track.keyframes.some(key => Math.abs(key.time - time) < 1e-9)) return setStatus("A keyframe already exists at this frame.");
  snapshot();
  const value = sampleTrack(track, time);
  track.keyframes.push({ time, value, easing: "linear" });
  track.keyframes.sort((a, b) => a.time - b.time);
  const index = track.keyframes.findIndex(key => key.time === time);
  state.selectedKey = { track: state.selectedTrack, key: index };
  syncData(); draw(); setStatus("Keyframe inserted at playhead.");
}
function deleteKey() {
  if (!state.selectedKey) return setStatus("Select a keyframe first.");
  snapshot();
  const { track, key } = state.selectedKey;
  state.clip.tracks[track].keyframes.splice(key, 1);
  state.selectedKey = null; syncData(); draw(); setStatus("Selected keyframe deleted.");
}
function copyKey() {
  if (!state.selectedKey) return setStatus("Select a keyframe first.");
  const { track, key } = state.selectedKey;
  state.clipboard = { track, value: structuredClone(state.clip.tracks[track].keyframes[key]) };
  setStatus("Keyframe copied.");
}
function pasteKey() {
  if (!state.clipboard) return setStatus("Keyframe clipboard is empty.");
  const { track, value } = state.clipboard;
  const time = frameTime(currentTime());
  const keys = state.clip.tracks[track].keyframes;
  if (keys.some(key => Math.abs(key.time - time) < 1e-9)) return setStatus("Paste target frame already contains a key.");
  snapshot();
  keys.push({ ...structuredClone(value), time }); keys.sort((a, b) => a.time - b.time);
  state.selectedKey = { track, key: keys.findIndex(key => key.time === time) };
  state.selectedTrack = track; syncData(); draw(); setStatus("Keyframe pasted at playhead.");
}
function restore(from, to, label) {
  if (!from.length) return setStatus(`Nothing to ${label.toLowerCase()}.`);
  to.push(structuredClone(state.clip)); state.clip = from.pop(); state.selectedKey = null;
  syncData(); draw(); setStatus(`${label} complete.`);
}
function validateAndLoad() {
  let parsed;
  try { parsed = JSON.parse($("json-source").value); } catch (e) { setStatus(`JSON error: ${e.message}`); return; }
  const errors = validateClip(parsed);
  if (errors.length) { setStatus(errors.join(" · ")); return; }
  state.playback?.pause(); state.clip = parsed; state.playback = null;
  state.undo.length = 0; state.redo.length = 0; state.selectedKey = null; state.selectedTrack = 0;
  draw(); setStatus("Animation definition validated and loaded.");
}
function download() {
  const blob = new Blob([JSON.stringify(state.clip, null, 2)], { type: "application/json" });
  const url = URL.createObjectURL(blob); const a = document.createElement("a");
  a.href = url; a.download = `${state.clip.id}.animation.json`; a.click(); URL.revokeObjectURL(url);
}

function renderGraph() {
  const svg = $("graph-svg");
  const track = state.clip?.tracks[state.selectedTrack];
  svg.replaceChildren();
  if (!track || !track.keyframes.length) return;
  const left = 24, right = 584, top = 14, bottom = 170;
  const values = track.keyframes.map(key => key.value[0]);
  let min = Math.min(...values), max = Math.max(...values);
  const pad = Math.max((max - min) * 0.15, 0.5);
  min -= pad; max += pad;
  const x = time => left + (state.clip.duration > 0 ? time / state.clip.duration : 0) * (right - left);
  const y = value => bottom - (value - min) / (max - min) * (bottom - top);
  const make = (tag, attrs) => {
    const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
    for (const [key, value] of Object.entries(attrs)) node.setAttribute(key, String(value));
    return node;
  };
  svg.append(make("line", { x1: left, y1: bottom, x2: right, y2: bottom, class: "graph-axis" }));
  svg.append(make("line", { x1: left, y1: top, x2: left, y2: bottom, class: "graph-axis" }));
  const points = [];
  for (let i = 0; i <= 100; i++) {
    const time = state.clip.duration * i / 100;
    const value = sampleTrack(track, time)[0];
    points.push(x(time).toFixed(2) + "," + y(value).toFixed(2));
  }
  svg.append(make("polyline", { points: points.join(" "), class: "graph-curve" }));
  track.keyframes.forEach((key, index) => {
    const active = state.selectedKey?.track === state.selectedTrack && state.selectedKey?.key === index;
    svg.append(make("circle", { cx: x(key.time), cy: y(key.value[0]), r: 5,
      class: active ? "graph-key active" : "graph-key", "data-key": index,
      tabindex: 0, role: "button", "aria-label": "Graph key " + (index + 1) }));
  });
  const selected = state.selectedKey?.track === state.selectedTrack ? track.keyframes[state.selectedKey.key] : null;
  $("graph-interpolation").value = selected?.easing ?? "linear";
  $("graph-interpolation").disabled = !selected;
  $("graph-track-label").textContent = track.target + " · " + track.property + " · component 0";
}

function init() {
  state.clip = seedClip(); syncData(); draw();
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
  $("add-key").addEventListener("click", addKey);
  $("delete-key").addEventListener("click", deleteKey);
  $("copy").addEventListener("click", copyKey);
  $("paste").addEventListener("click", pasteKey);
  $("undo").addEventListener("click", () => restore(state.undo, state.redo, "Undo"));
  $("redo").addEventListener("click", () => restore(state.redo, state.undo, "Redo"));
  $("validate").addEventListener("click", validateAndLoad); $("export").addEventListener("click", download);

  $("json-source").addEventListener("change", validateAndLoad);
  $("graph-interpolation").addEventListener("change", event => {
    if (!state.selectedKey) return;
    snapshot();
    const { track, key } = state.selectedKey;
    state.clip.tracks[track].keyframes[key].easing = event.target.value;
    syncData(); draw(); setStatus("Graph interpolation updated.");
  });
  const graph = $("graph-svg");
  graph.addEventListener("pointerdown", event => {
    const marker = event.target.closest("[data-key]");
    if (!marker) return;
    const key = Number(marker.getAttribute("data-key"));
    const track = state.clip.tracks[state.selectedTrack];
    const values = track.keyframes.map(item => item.value[0]);
    let min = Math.min(...values), max = Math.max(...values);
    const pad = Math.max((max - min) * 0.15, 0.5);
    min -= pad; max += pad;
    snapshot();
    state.selectedKey = { track: state.selectedTrack, key };
    state.graphDrag = { track: state.selectedTrack, key, min, max };
    graph.setPointerCapture(event.pointerId);
    renderGraph();
  });
  graph.addEventListener("pointermove", event => {
    if (!state.graphDrag) return;
    const rect = graph.getBoundingClientRect();
    const localY = (event.clientY - rect.top) / Math.max(rect.height, 1) * 190;
    const ratio = Math.max(0, Math.min(1, (170 - localY) / 156));
    const drag = state.graphDrag;
    state.clip.tracks[drag.track].keyframes[drag.key].value[0] = drag.min + ratio * (drag.max - drag.min);
    renderGraph();
  });
  const finishGraphDrag = () => {
    if (!state.graphDrag) return;
    state.graphDrag = null;
    syncData(); draw(); setStatus("Graph value updated in the shared animation clip.");
  };
  graph.addEventListener("pointerup", finishGraphDrag);
  graph.addEventListener("pointercancel", finishGraphDrag);
  setStatus("Ready · select a track, add a key, or drag an existing keyframe.");
}
init();

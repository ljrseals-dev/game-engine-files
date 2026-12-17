// Anime.js v3 adapter. Import is local/package-managed; native C++ builds never include this module.
import anime from "animejs/lib/anime.es.js";
import { validateClip, sampleTrack } from "./animation-bridge.js";

const cssProperty = { position: null, rotation: null, scale: null, opacity: "opacity", color: "backgroundColor" };

export function createAnimeRuntime({ resolveTarget, onFrame = () => {} }) {
  if (typeof resolveTarget !== "function") throw new TypeError("resolveTarget callback is required");
  function play(clip, { onComplete = () => {}, loop = clip.loop } = {}) {
    const errors = validateClip(clip);
    if (errors.length) throw new TypeError(errors.join("; "));
    const targets = clip.tracks.map(track => {
      const element = resolveTarget(track.target);
      if (!element) throw new Error(`Unknown animation target: ${track.target}`);
      return { track, element };
    });
    let startedAt = 0;
    const durationMs = clip.duration * 1000;
    const timeline = anime.timeline({ autoplay: false, loop: loop ? true : 1, complete: onComplete,
      update: instance => {
        const seconds = Math.min(instance.currentTime / 1000, clip.duration);
        for (const { track, element } of targets) {
          const value = sampleTrack(track, seconds);
          if (track.property === "position") element.style.transform = `translate3d(${value[0]}px,${value[1]}px,${value[2]}px)`;
          else if (track.property === "rotation") element.style.rotate = `${value[0]}deg`;
          else if (track.property === "scale") element.style.scale = value.join(" ");
          else if (track.property === "opacity") element.style.opacity = String(value[0]);
          else if (track.property === "color") element.style.backgroundColor = `rgba(${value[0]},${value[1]},${value[2]},${value[3] ?? 1})`;
        }
        onFrame(seconds);
      }});
    // Anime.js owns the clock and controls. A zero-distance tween provides a deterministic duration clock;
    // values are sampled from the interchange contract on each update.
    timeline.add({ targets: document.documentElement, duration: durationMs, progress: [0, 1], easing: "linear" }, 0);
    return { play: () => { startedAt = performance.now(); timeline.play(); }, pause: () => timeline.pause(),
      restart: () => { timeline.restart(); }, seek: seconds => timeline.seek(Math.max(0, Math.min(durationMs, seconds * 1000))),
      reverse: () => timeline.reverse(), get currentTime() { return startedAt ? (performance.now() - startedAt) / 1000 : 0; } };
  }
  return { play, anime };
}

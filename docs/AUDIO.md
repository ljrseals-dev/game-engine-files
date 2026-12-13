# Audio (optional module)

MIDI music and SoundFont sound effects. Off by default, so the header-only core stays
standard-library only.

    cmake -S . -B build -DUE_AUDIO=ON
    cmake --build build && ctest --test-dir build

Demo (needs a SoundFont, for example `GeneralUser-GS.sf2` from
github.com/mrbumpy409/GeneralUser-GS):

    ./build/ue_demo_audio build/outputs /path/to/GeneralUser-GS.sf2
    ffmpeg -i build/outputs/demo_audio.gif -i build/outputs/demo_audio.wav -pix_fmt yuv420p out.mp4

## Use

    auto assets = std::make_shared<ue::resources::FileSource>("assets");
    auto audio = std::make_shared<ue::audio::AudioSystem>(assets);
    audio->init("GeneralUser-GS.sf2", deviceRate);   // before the audio callback starts

In code, add `AudioComponent` (music and effect timing) and `CollisionSoundComponent`
(beside `PhysicsWorldComponent`). In scene files, after
`ue::audio::RegisterAudioComponents(loader, audio)`:

    component Music file=demo.mid loop=1

Collision sounds are set up in code, on the actor that has the `PhysicsWorldComponent`.
Sound effects only end on their own if an `AudioComponent` (or your own call to
`audio->update(dt)`) is running.

## What a platform host must do

The engine has no audio device. Call `audio->render(out, frames)` from the device
callback (interleaved stereo float; `frames` counts stereo frames), and call
`audio->syncPause(engine)` from `IApplication::OnRender`. Call `syncPause` also after
resuming.

## Limits

- Scenes with audio components load but cannot be saved: `scene::Serialize` returns
  `Unsupported` for component types it does not know.
- No device backend. `WavRecorder` covers headless output.
- Pan follows position; there is no distance falloff or Doppler.
- Drum effects share one channel, so a new drum hit re-pans drum tails.
- No reverb or chorus. Built and tested on Linux with GCC only.

## Third-party

- TinySoundFont, MIT, commit a3621a19c6504885cd9583e6e26c35bc954fc8ec
  (`third_party/tinysoundfont/`).
- No SoundFont is included. GeneralUser GS permits commercial use, but its author says
  he cannot be completely sure where all its samples came from; check before shipping.
- `assets/demo.mid` is an original tune written for this module.

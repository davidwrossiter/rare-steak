# rare-steak

**An open-source intelligent mastering plugin for hip-hop.** Drop it on the master bus,
hit **MASTER**, and you're ~80% to a competitive, release-ready master — then refine by hand.

It listens to your track (tonal balance, loudness, dynamics, stereo width), compares it to a
hip-hop target, and configures a full mastering chain to close the gap — from dusty, warm,
sample-based (à la The Alchemist) to loud, saturated, wide (à la Mike Dean / Travis Scott).
Unlike a black box, **every move it makes is a visible, editable parameter** you can refine.

## What it does

```
EQ → Multiband Dynamics → Saturation → Imager → [ Soft-Clip → True-Peak Limiter ]
        + LUFS / true-peak metering + a tonal-balance display
```

- **The Assistant.** `MASTER` captures your loudest section for a few seconds, measures it, and
  configures the whole chain toward the selected target (Streaming −14 LUFS, Loud −8 LUFS, or a
  reference you load). Tonal-match EQ, loudness-targeted gain, crest-driven multiband compression
  (with extra low-band control for 808s), width from the measured mid/side ratio, and a touch of
  harmonic character.
- **Learn from a reference.** No reference library? Point **LOAD REF** at any track *you own* and
  it derives the target from that track (it extracts a curve — numbers — never the audio).
- **A real chain.** Allocation-free, realtime-safe DSP: an own-rolled RBJ EQ, a Linkwitz-Riley
  3-band compressor, tanh saturation, M/S width with a low-end mono-maker, and a 4×-oversampled
  look-ahead true-peak limiter that holds the ceiling.
- **Honest metering.** BS.1770 integrated/short/momentary LUFS and true peak (via libebur128),
  plus a long-term-average spectrum drawn against the target curve.
- **Per-module bypass** for quick A/B, and **preset save/load**.

## Using it

1. Put rare-steak last on your master bus.
2. Play your loudest section (the drop/chorus).
3. Pick a target (or **LOAD REF** a track you're chasing) and hit **MASTER**.
4. Listen, then refine — open any module and nudge it; the meters show your delivered LUFS / true peak.

## Formats & platforms

**VST3, AU, CLAP, and Standalone** from one codebase (JUCE 8 + clap-juce-extensions).
macOS first (Apple Silicon / Intel); Windows is planned (the code is portable; only the build has
not yet been exercised there).

## Building

Requires CMake ≥ 3.22, a C++20 compiler, and Ninja (recommended). JUCE, clap-juce-extensions, and
libebur128 are fetched automatically into `.deps/`.

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Built plugins are copied to your user plugin folders automatically.
Options: `-DRARESTEAK_BUILD_CLAP=OFF` (skip CLAP), `-DRARESTEAK_BUILD_TESTS=OFF` (skip the test app).

### Tests & validation

```sh
# DSP unit tests
./build/RareSteakTests_artefacts/*/RareSteakTests

# Format validation (strictness 10)
pluginval --strictness-level 10 --validate build/RareSteak_artefacts/*/VST3/rare-steak.vst3
```

## Architecture

The signal path is a **homogeneous list of `Module`s** (`src/dsp/`), each reading its parameters
from a single `AudioProcessorValueTreeState`. The **realtime contract is strict**: the audio thread
never allocates or locks. Metering and the Assistant's analysis run on a **background thread** fed by
a lock-free FIFO (`src/analysis/`). The **Assistant** (`src/assistant/`) is a pure function from a
measurement + a `TargetProfile` to a parameter set, then a writer that applies it.

`ACTION_PLAN.md` documents the full design rationale and the Linus-style technical decisions.

## Contributing

The **target curves are the secret sauce, and they're just data** — see `TargetProfile` in
[`src/assistant/TargetProfile.h`](src/assistant/TargetProfile.h). A profile is a relative
tonal-balance curve plus loudness/width/crest/character goals. New genre targets (or refinements to
the hip-hop curve, tuned by ear) are very welcome. Because rare-steak can *learn* a profile from any
track, you can derive a candidate curve from references you own and contribute the numbers.

## License

[GPLv3](LICENSE). This keeps rare-steak — and anything built on it — open.

## Acknowledgements

[JUCE](https://juce.com) · [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)
· [libebur128](https://github.com/jiixyj/libebur128). Not affiliated with iZotope, Sonible, or the
artists referenced; those are sonic touchstones, not trademarks we claim.

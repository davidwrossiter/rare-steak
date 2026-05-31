# rare-steak

**An open-source intelligent mastering plugin for hip-hop.** Drop it on the master bus,
hit one button, and you're ~80% to a competitive, release-ready master — then refine by hand.

It analyses your track (tonal balance, loudness, dynamics, stereo width) and configures a full
mastering chain toward a hip-hop target — from dusty, warm, sample-based (à la The Alchemist) to
loud, saturated, wide (à la Mike Dean / Travis Scott). Unlike a black box, every move it makes is
a visible, editable parameter you can refine.

> Status: **in active development.** See [`ACTION_PLAN.md`](ACTION_PLAN.md) for the roadmap and the
> design rationale.

## Signal chain (v1)

```
EQ → Multiband Dynamics → Saturation → Imager → [ Soft-Clip → True-Peak Limiter ]
        + LUFS / true-peak metering + target-curve display
```

## Formats & platforms

- **VST3, AU, CLAP, Standalone** from one codebase (JUCE 8 + clap-juce-extensions).
- macOS first (Apple Silicon / Intel); Windows planned.

## Building

Requires CMake ≥ 3.22, a C++20 compiler, and Ninja (recommended). JUCE and the other
dependencies are fetched automatically by CMake into `.deps/`.

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Built plugins are copied to your user plugin folders automatically. To skip the CLAP format:
`-DRARESTEAK_BUILD_CLAP=OFF`.

### Validating

```sh
pluginval --strictness-level 10 --validate build/RareSteak_artefacts/Release/VST3/rare-steak.vst3
```

## License

[GPLv3](LICENSE). This keeps rare-steak — and anything built on it — open.

## Acknowledgements

Built with [JUCE](https://juce.com), [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions),
and [libebur128](https://github.com/jiixyj/libebur128).

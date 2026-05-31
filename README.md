# rare-steak

rare-steak is a mastering plugin for hip-hop, built with [JUCE 8](https://juce.com) and CMake. You drop it on the master bus, play the loudest part of your track, press **MASTER**, and it sets up the whole chain for you, aimed at a hip-hop target. From there you adjust whatever you like. It's meant to get you most of the way there in one move rather than leave you staring at an empty chain.

The sound I had in mind sits somewhere between The Alchemist (dusty, warm, gentle on top) and Mike Dean (loud, saturated, wide), so it leans on controlled low end, a touch of harmonic character, and a true-peak limiter that can get loud without falling apart.

It builds as AU, VST3, CLAP and a standalone application on macOS. Windows isn't tested yet, though nothing in the code is macOS-specific, so it should only be a matter of building it there.

## Signal chain

```
EQ -> multiband dynamics -> saturation -> imager -> soft clip -> true-peak limiter
```

1. EQ. High-pass, low shelf, four bells and a high shelf, in series. These are my own biquads using the RBJ cookbook formulae, computed in place, so changing a band doesn't allocate on the audio thread the way `juce::dsp::IIR`'s coefficient objects do. Broad, musical moves rather than surgical cuts, which is what a master usually wants.
2. Multiband dynamics. A three-band Linkwitz-Riley crossover into low, mid and high, each with its own compressor, then summed. The low band's phase is aligned with an allpass at the upper crossover so the three bands recombine flat. Detection is stereo-linked and the same gain is applied to both channels, so the stereo image doesn't wander. It's transparent at the defaults (1:1) and only does something once a ratio is set.
3. Saturation. A normalised `tanh` waveshaper with a drive and a dry/wet mix. Small signals stay at unity and it can never exceed full scale. This is where the warmth and thickness come from. 0 dB drive is clean. It runs at base rate for now; oversampling it is on the list.
4. Imager. Mid/side width with a mono-maker on the bottom end, so the sub stays centred while everything above the mono frequency can be widened or narrowed. Mono input is left alone.
5. Soft clip. An optional `tanh`-rounded clip ahead of the limiter. Rounding the peaks a little first means the limiter has less to do, which is the old trick for getting loud without it pumping. 0 dB drive bypasses it.
6. True-peak limiter. A look-ahead brickwall limiter running 4x oversampled with a linear-phase FIR, so it catches inter-sample peaks rather than just sample peaks. The look-ahead uses a sliding-window maximum, which means the gain is already pulled down by the time a peak reaches the output. Channels are linked.

The limiter and the oversampling add latency, and the plugin reports it to the host with `setLatencySamples`. Bypass is latency-matched (the dry signal goes through a delay of the same length) so a host bypass doesn't shift your audio in time.

## The MASTER button

This is the part that does the work.

1. Put rare-steak last on the master bus.
2. Play the loudest section, usually the drop or the chorus.
3. Pick a target, then press **MASTER**. It listens for about six seconds.
4. It measures the source and sets the whole chain to move it towards the target. Then you refine.

While it's listening it analyses the input, not the processed output, so it's reading your actual mix. It looks at four things and acts on each:

- Tonal balance, from a long-term average spectrum, against the target curve. It sets the EQ shelves and bells to close the gap, clamped to a few dB so it never does anything wild.
- Loudness, as an integrated LUFS measurement. It sets the input gain to reach the target.
- Dynamics, from the crest factor. The peakier the source, the more multiband compression it dials in, with the low band held a touch firmer for 808s.
- Width, from the side-to-mid ratio. It widens a narrow mix and reins in an over-wide one, and keeps the low end mono.

It also adds a little saturation for character. Everything it sets is a normal parameter you can see and change, so if it goes too far in one place you just pull that control back.

### Targets

The target sits in the box next to the MASTER button.

| Target            | Aim |
|-------------------|-----|
| Streaming -14 LUFS| the safe default for streaming, more dynamic |
| Loud -8 LUFS      | the louder, denser end, closer to a lot of commercial rap |
| Reference         | matches a track you load (see below) |

### Matching a reference

If you've got a track whose sound you're chasing, press **LOAD REF** and pick the file. rare-steak analyses it and builds a target from it, then MASTER aims at that instead of the built-in curve. It only reads numbers off the file (the tonal balance, loudness, width and so on), it doesn't keep the audio, so analysing something you own is fine. WAV, AIFF, FLAC and OGG are supported.

## Parameters

The Assistant drives all of these, but they're all yours to adjust afterwards, and each module has a bypass for quick A/B. Everything uses `juce::AudioProcessorValueTreeState`, so it's automatable and saved with the session.

**EQ**

| Control     | Range                | Default |
|-------------|----------------------|---------|
| HPF         | 20 to 400 Hz, on/off | 30 Hz, off |
| Low shelf   | 40 to 400 Hz, ±15 dB | 100 Hz, 0 dB |
| Bands 1 to 4| 30 Hz to 18 kHz, ±15 dB, Q 0.3 to 6 | 150 / 600 / 2200 / 7000 Hz, 0 dB, Q 1.0 |
| High shelf  | 2 to 18 kHz, ±15 dB  | 8 kHz, 0 dB |

**Multiband dynamics**

| Control            | Range            | Default |
|--------------------|------------------|---------|
| Crossover low      | 40 to 500 Hz     | 150 Hz |
| Crossover high     | 500 Hz to 8 kHz  | 2.5 kHz |
| Threshold (per band)| -40 to 0 dB     | 0 dB |
| Ratio (per band)   | 1 to 20 :1       | 1 :1 |
| Attack (per band)  | 0.5 to 200 ms    | 20 ms |
| Release (per band) | 10 to 1000 ms    | 150 ms |
| Makeup (per band)  | 0 to 12 dB       | 0 dB |

**Saturation**

| Control | Range      | Default |
|---------|------------|---------|
| Drive   | 0 to 24 dB | 0 dB |
| Mix     | 0 to 100 % | 100 % |

**Imager**

| Control     | Range        | Default |
|-------------|--------------|---------|
| Width       | 0 to 200 %   | 100 % |
| Mono below  | 0 to 300 Hz  | 120 Hz |

**Limiter**

| Control     | Range          | Default |
|-------------|----------------|---------|
| Input gain  | -12 to +24 dB  | 0 dB |
| Ceiling     | -6 to 0 dBTP   | -1 dBTP |
| Release     | 1 to 1000 ms   | 100 ms |
| Clip drive  | 0 to 12 dB     | 0 dB |

Frequencies, ratios and times use skewed ranges so the useful part of each control has more travel. The defaults are deliberately gentle: with nothing set, the chain is close to transparent apart from the limiter holding the ceiling.

## Presets

There's no factory preset list, the MASTER button is the starting point instead. **SAVE** and **LOAD** write and restore the full state as XML, so you can keep your own. Your host also saves the plugin state with the project, and has its own preset system on top.

## Building

### Requirements

- CMake 3.22 or newer and a C++20 compiler.
- macOS: Xcode or the Command Line Tools (`xcode-select --install`).
- An internet connection on the first configure. CMake fetches JUCE 8.0.13, clap-juce-extensions and libebur128 with `FetchContent` into `.deps/`, so there's nothing to install by hand.

[Ninja](https://ninja-build.org) is optional but recommended.

### macOS

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

To build one format, pass its target, for example `--target RareSteak_VST3` (or `RareSteak_AU`, `RareSteak_Standalone`). To skip CLAP use `-DRARESTEAK_BUILD_CLAP=OFF`, and to skip the test app use `-DRARESTEAK_BUILD_TESTS=OFF`.

### Output locations

Builds appear under `build/RareSteak_artefacts/<config>/`:

- `Standalone/rare-steak.app`
- `VST3/rare-steak.vst3`
- `AU/rare-steak.component`
- `CLAP/rare-steak.clap`

`COPY_PLUGIN_AFTER_BUILD` is on, so the VST3, AU and CLAP are also copied to your user plugin folders:

- VST3: `~/Library/Audio/Plug-Ins/VST3/`
- AU: `~/Library/Audio/Plug-Ins/Components/`
- CLAP: `~/Library/Audio/Plug-Ins/CLAP/`

On Apple Silicon the build targets the host architecture by default. For a universal binary, configure with `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.

## Loading in a host

rare-steak is an effect, so it goes on the master bus rather than an instrument track. After building on macOS the formats are installed for you. A host keeps a loaded plugin in memory, so after a rebuild, remove and re-add the instance or restart the host to pick up the new binary. If you just want to try it without a DAW, run the standalone app and route some audio in.

## Validation

With [pluginval](https://github.com/Tracktion/pluginval) installed:

```bash
/Applications/pluginval.app/Contents/MacOS/pluginval \
  --strictness-level 10 \
  --validate "$HOME/Library/Audio/Plug-Ins/VST3/rare-steak.vst3"
```

It passes at strictness 10 on VST3 and AU, in both Debug and Release. There's also a small DSP test app (`RareSteakTests`) that checks the loudness metering, the limiter holding the ceiling, the crossover summing flat, the EQ gains and the Assistant's decisions. Run the built binary directly.

## Implementation notes

- The audio thread never allocates or locks. The loudness and spectrum analysis run on a background thread, fed from the audio thread through a lock-free FIFO, so the metering and the MASTER analysis stay off the real-time path.
- Loudness and true peak are measured with libebur128, the reference BS.1770 implementation, rather than rolling my own gating.
- `juce::ScopedNoDenormals` wraps `processBlock`. Filters, compressors and oversampling hold state across blocks and are reset in `prepareToPlay`.
- Processing is in place and supports mono or stereo, with matching input and output layouts.

## Project layout

```
CMakeLists.txt              JUCE, clap-juce-extensions and libebur128 via FetchContent
ACTION_PLAN.md              design notes and the reasoning behind the decisions
src/
  PluginProcessor.{h,cpp}   the module chain, latency, state, bypass
  PluginEditor.{h,cpp}      metering, the MASTER button, controls
  params/Parameters.h       APVTS layout and parameter IDs (defaults live here)
  dsp/
    Module.h                the interface every chain module implements
    Biquad.h                RBJ biquad, allocation-free
    Equalizer.{h,cpp}       HPF, shelves and bells
    LinkwitzRiley3.h        three-band crossover
    Compressor.h            stereo-linked compressor
    MultibandDynamics.{h,cpp}
    Saturator.h             tanh saturation
    Imager.h                mid/side width and mono-maker
    Limiter.{h,cpp}         oversampled true-peak limiter
    SlidingMaximum.h        sliding-window max for the look-ahead
    Maximizer.{h,cpp}       input gain, soft clip, limiter
  analysis/
    LoudnessMeter.{h,cpp}   LUFS and true peak (libebur128)
    SpectrumAnalyzer.{h,cpp}long-term average spectrum
    Analyzer.{h,cpp}        the FIFO, background thread and published results
  assistant/
    TargetProfile.h         the target curves, as plain data
    Assistant.{h,cpp}       measurement + target -> settings, and the writer
    ReferenceAnalyzer.{h,cpp} derives a target from a file
tests/main.cpp              the DSP test app
```

## Customising

- The target curves are the interesting part, and they're just numbers. They live in `src/assistant/TargetProfile.h` as a relative tonal-balance curve plus loudness, width, crest and character goals. Tweak the hip-hop curve by ear, or add a new genre target. Because rare-steak can learn a curve from a reference, you can derive a starting point from tracks you own.
- The Assistant's decisions (how much it clamps the EQ, how it maps crest to compression, and so on) are in `src/assistant/Assistant.cpp`.
- Colours and the accent are at the top of `src/PluginEditor.cpp`.

## Licence

The rare-steak source in this repository is released under the MIT licence. See [LICENSE](LICENSE).

It builds against JUCE, which has its own licence (GPLv3 or a commercial JUCE licence). The MIT licence here covers this repository's source only. Any binary you build and distribute also has to comply with the JUCE licence you build under. See <https://juce.com/get-juce> for the current terms. It also uses [libebur128](https://github.com/jiixyj/libebur128) (MIT) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (MIT).

Not affiliated with iZotope, Sonible, or any of the artists mentioned. Those are reference points for the sound, nothing more.

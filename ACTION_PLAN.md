# rare-steak — Action Plan

> An open-source **intelligent mastering plugin** for hip-hop. Drop it on the master bus,
> hit one button, and you're ~80% to a competitive, release-ready master. Then refine by hand.
>
> Genre focus: hip-hop across the range from **The Alchemist** (dusty, warm, sample-based,
> gentle highs) to **Mike Dean / Travis Scott** (loud, saturated, wide, big controlled sub).
> Centered on live/sampled drums, melodic content, and vocals; accommodates 808s / sub bass.

---

## 0. Guiding principles (the Linus lens)

These are the rules every later decision is checked against.

1. **The realtime contract is sacred.** The audio thread is lock-free, allocation-free: no
   `malloc`, no locks, no file/network I/O, no exceptions in the hot path. This is our
   "don't break userspace." Everything else is negotiable; this isn't.
2. **Good taste = no special cases.** The signal chain is a *homogeneous list* of processors
   sharing one interface (`prepare / process / reset` + a parameter view). Adding, removing,
   or reordering a module must cost zero new branches. If a module needs a special case in the
   engine, the interface is wrong.
3. **Don't reinvent battle-tested wheels.** JUCE handles plugin formats, hosting, GUI, and DSP
   primitives (filters, FFT, oversampling). Loudness (BS.1770) is easy to get subtly wrong, so
   prefer a known-good implementation. We spend our originality on the *Assistant* and the
   *target curve*, not on rewriting a biquad.
4. **Data structures first.** Two structs are the spine of the whole project: the **parameter
   tree** (single source of truth, = preset = automation = UI state) and the **AnalysisResult**
   (everything the Assistant measures). Get these right and the code falls out of them.
5. **Ship testable increments.** Every phase ends with a plugin that *loads in a DAW and makes
   sound you can hear*. No big-bang integration. The user tests by ear at each step.
6. **Decouple analysis from realtime.** The Assistant is an offline-style pass that *writes
   parameters*. It never reaches into the audio thread. Measurement flows out via a lock-free
   FIFO; parameters flow in via the parameter tree.
7. **The differentiator is the Assistant + the hip-hop target curve — not the modules.** Good
   open-source EQs/limiters exist. The *drop-and-80%* experience does not. Keep modules honest
   and transparent; pour effort into the brain and the curve.

---

## 1. Product definition

- **Model:** *analyze-then-configure* (Ozone / Sonible style), not continuously-adaptive
  (Gullfoss style). One analysis pass sets **static, visible, editable** parameters. This is
  what makes "80% then refine later" possible.
- **Form factor:** one plugin containing a module chain (Ozone model), not many small plugins
  (Sonible model). Simpler to build, ship, and maintain.
- **v1 signal chain:**
  `EQ → Multiband Dynamics → Saturation/Character → Imager → [Soft-Clip → True-Peak Limiter]`
  plus LUFS / true-peak metering and a target-curve display.
- **Loudness:** default target **−14 LUFS / −1 dBTP** (matches Ozone 10's "Streaming" default,
  per the user's request). One-click **"Loud" preset ~−8 LUFS** because the reference material
  (Mike Dean / Travis Scott, −4 to −8 LUFS) lives there.
- **Out of scope for v1** (the "refine later" 20%): vintage/tape *emulations* beyond a simple
  saturator, dynamic EQ, AI source-separation / vocal rebalance, dither/codec preview, Windows
  build. Revisit after the Assistant lands.

---

## 2. Tech stack & scaffolding

| Decision | Choice | Why (Linus lens) |
|---|---|---|
| Framework | **JUCE 8 + CMake** | De-facto standard; one codebase → all formats; solid `juce::dsp`. "Bloated" 5 MB binary is irrelevant for a desktop mastering plugin. |
| Extra format | **clap-juce-extensions** (MIT) | CLAP (Bitwig/Reaper/FL) for a few CMake lines. Future-proof, nearly free. |
| Formats | **AU + VST3 + Standalone + CLAP** | Standalone = fastest iteration loop. AU/VST3 = the user's DAW. |
| Platform | **macOS first**, Windows later | User is on macOS; don't pay cross-platform tax before the idea is proven. |
| Language | **C++20** | Realtime audio standard; RAII; no GC surprises. Keep DSP simple/data-oriented. |
| DSP primitives | `juce::dsp` (filters, FFT, oversampling) | Don't rewrite biquads. |
| Loudness | **libebur128 (MIT)** *or* hand-rolled BS.1770 — decide in Phase 1 | Gating is fiddly; lean on correct code unless the dep isn't worth it. |
| License | **GPLv3** | Required by JUCE's free tier anyway; copyleft keeps the project and forks open. |

**Repo layout (target):**
```
rare-steak/
  CMakeLists.txt
  cmake/                 # JUCE + clap-juce-extensions fetch
  src/
    PluginProcessor.*    # the chain host + APVTS
    PluginEditor.*       # GUI
    dsp/                 # EQ, MultibandDynamics, Saturation, Imager, Maximizer, meters
    assistant/           # analysis + AnalysisResult + TargetProfile + the mapping fn
    params/              # parameter IDs, ranges, layout
  resources/
    targets/             # target-curve data (JSON) — the community-contributable "sauce"
  tests/                 # offline DSP/null tests, LUFS validation
  ACTION_PLAN.md
```

**Build/install:** CMake target copies the built AU/VST3 to `~/Library/Audio/Plug-Ins/...`;
Standalone for fast iteration; **pluginval (strictness 10)** in the loop for format correctness.
`git init` at Phase 0 (repo is not yet under version control).

---

## 3. Architecture

- **The chain** is `std::vector<std::unique_ptr<Module>>`. `Module` is the uniform interface
  (`prepare(spec)`, `process(block)`, `reset()`, plus a handle to its parameter subtree).
  Reordering = reordering the vector. No special cases anywhere in the engine.
- **Parameters:** `juce::AudioProcessorValueTreeState` (APVTS) is the **single source of truth** —
  it *is* the preset, the automation surface, and the UI binding, and it's thread-safe. Saving a
  preset = serialize APVTS; loading = deserialize. Nothing else stores parameter state.
- **AnalysisResult** (plain struct): long-term average spectrum (FFT bins), integrated/short/
  momentary LUFS, true peak, per-band crest factor, per-band mid/side power ratio.
- **TargetProfile** (data, loaded from `resources/targets/*.json`): target average spectrum
  curve, loudness target, per-band width targets, per-band dynamics targets, default saturation
  amount. Community-contributable. The Hip-Hop profile ships in v1.
- **The Assistant is a pure function:** `(AnalysisResult, TargetProfile) → ParameterSet`.
  No audio-thread coupling, fully unit-testable, deterministic.
- **Threading:**
  - Audio thread: runs the chain; copies analysis frames into a **lock-free FIFO**. Nothing else.
  - Background thread: drains the FIFO, accumulates the `AnalysisResult`.
  - Message thread: when the user hits "Listen → Master," runs the Assistant function and writes
    the resulting parameters into APVTS. UI updates from APVTS. The realtime contract holds.

---

## 4. The modules (v1)

For each: what it does · DSP approach · key params · **what the Assistant sets**.

### 4.1 EQ — the tonal-match engine
- **DSP:** N-band parametric (RBJ-cookbook biquads) + low/high shelf + HPF. Minimum-phase in
  v1; linear-phase "match" mode deferred (adds latency).
- **Params:** per-band freq / gain / Q / type; global HPF.
- **Assistant sets:** band gains from `(target curve − measured spectrum)`, **smoothed** and
  **clamped to ±~4 dB** so it never does anything violent. Honors the Hip-Hop curve: controlled
  low end, gentle low-mid (mud ~250–500 Hz) restraint, vocal presence ~2–4 kHz, smooth
  *un-hyped* highs (a slight warm tilt, not a bright pop tilt).

### 4.2 Multiband Dynamics
- **DSP:** Linkwitz-Riley crossovers (3–4 bands; one shared crossover, like Ozone). Per-band
  compressor: envelope follower + gain computer, attack/release/ratio/threshold/makeup.
- **Params:** crossover freqs; per-band threshold/ratio/attack/release/makeup.
- **Assistant sets:** per-band threshold/ratio from per-band crest factor. Extra care on the
  **low band** — 808/sub control so the bass is powerful but even, not pumping. Conservative
  defaults (glue, not squash) to keep the depth your references preserve.

### 4.3 Saturation / Character  *(added to v1 — see decision note below)*
- **DSP:** oversampled (≥2×, anti-aliased) waveshaper — tube/`tanh`-style + a tape-ish flavor;
  drive + mix (parallel). Likely 2-band (warmth on lows, harmonics on mid/highs) so we can thicken
  the body without fizzing the top.
- **Params:** drive, mix, character/flavor, optional low/high split.
- **Assistant sets:** a modest default drive from the profile's "character" amount. This is the
  Alchemist/Mike Dean texture — the reason it's in v1.

### 4.4 Stereo Imager
- **DSP:** mid/side width per band; **mono below ~100–120 Hz** (sub stays mono — critical for
  hip-hop translation, club systems, and vinyl).
- **Params:** per-band width; mono-maker frequency.
- **Assistant sets:** per-band width from measured M/S ratio vs. target; enforce mono sub.

### 4.5 Maximizer — Soft-Clip → True-Peak Limiter  *(the hard DSP)*
- **DSP:** optional **soft-clip** stage first (the Mike Dean "clip before the limiter" trick —
  lets the limiter work less → fewer pumping artifacts) → **lookahead true-peak brickwall
  limiter**: oversampled sidechain (4×) for inter-sample-peak detection, ~1.5 ms lookahead,
  smoothed gain reduction, guaranteed ceiling.
- **Params:** ceiling (default −1 dBTP), threshold/gain, clip amount, release/character.
- **Assistant sets:** input gain to reach the target LUFS (−14 default, −8 "Loud"); ceiling −1 dBTP.

### 4.6 Metering & display
- Integrated / short / momentary **LUFS** + **true peak** (BS.1770), gain-reduction meters,
  spectrum analyzer, and a **target-curve "tunnel"** showing your spectrum against the profile.

---

## 5. The Assistant (the differentiator)

1. **Capture.** User hits **Listen**; we buffer the analyzed section (ideally the loudest part —
   the drop/chorus). 8+ seconds, like Ozone.
2. **Measure** → `AnalysisResult`: windowed-FFT long-term average spectrum, integrated LUFS,
   true peak, per-band crest factor, per-band M/S ratio.
3. **Match** against the Hip-Hop `TargetProfile`: EQ correction (clamped/smoothed), per-band
   comp amounts, per-band width, saturation default, limiter gain to hit target loudness.
4. **Write** all parameters into APVTS. The user is left with a **fully configured, editable**
   chain — open any module and refine. That's the 80%-then-refine promise.

**Targets shipped in v1:** one **Hip-Hop** curve (warm, big controlled low end, vocal presence,
smooth highs, mono sub) + loudness presets (**Streaming −14** default / **Loud −8**). Plus the
**learn-from-reference** feature (below).

---

## 6. The target curve — building the "sauce" with no library

The user has no reference corpus, so we don't pretend to. Two-pronged:

- **(a) Hand-crafted Hip-Hop curve.** Built from the research (controlled sub, tamed low-mid mud,
  ~2–4 kHz vocal presence, gentle un-harsh highs, slight warm tilt). Refined *by ear* with the
  user testing on real beats. This is the v1 factory target.
- **(b) Learn-from-reference.** Drop in any track *you own* (an Alchemist or Mike Dean record you
  like) → we analyze it → derive a `TargetProfile` on the fly and match to it. This sidesteps the
  "no corpus" problem entirely and is more powerful than any fixed curve. **The Linus move: let
  the data come from the user instead of faking a corpus we don't have.**

Legally clean: we extract *numbers* (an average spectrum + loudness + width), never the audio.

---

## 7. Roadmap — each phase ends with a loadable, hearable build

Order rationale: **measure first** (can't fix what you can't see) → **hardest DSP early** (limiter,
to de-risk) → **shaping modules** → **the brain that drives them**. Every step is independently
useful and testable by ear.

- **Phase 0 — Skeleton.** CMake + JUCE + clap-ext; empty plugin that passes audio; builds
  AU/VST3/Standalone/CLAP; installs; passes pluginval. *Deliverable: it loads in your DAW.*
- **Phase 1 — Metering.** LUFS (int/short/mom) + true-peak + spectrum + target display. Decide
  libebur128 vs hand-rolled here. *Deliverable: meter your beats.*
- **Phase 2 — Limiter.** Soft-clip + true-peak brickwall maximizer. The hard one, done early.
  *Deliverable: get loud cleanly.*
- **Phase 3 — EQ.** Parametric + shelves + HPF. *Deliverable: shape tone.*
- **Phase 4 — Multiband Dynamics + Saturation + Imager.** Rest of the chain. *Deliverable: full
  manual chain end-to-end.*
- **Phase 5 — The Assistant (fixed Hip-Hop target).** Wire analysis → params. **The moment of
  magic:** drop, Listen, 80% there.
- **Phase 6 — Learn-from-reference + presets.** Match any track you drop; save/load presets;
  loudness presets (Streaming/Loud).
- **Phase 7 — Polish.** GUI pass, per-module bypass/"delta" listen, ergonomics, Windows build.

---

## 8. Testing & validation

- **pluginval** (strictness 10) on every format, every phase.
- **Offline/null tests** for DSP correctness (bypass null, gain accuracy, limiter never exceeds
  ceiling, crossover sums flat).
- **LUFS meter validated** against EBU compliance test signals / known tones.
- **A/B against Ozone** on the user's own beats — the user steers and tests by ear. There is no
  automated "does it sound good"; that's the human in the loop.

---

## 9. Open decisions (deferred, with a default)

| Decision | Default unless changed | Decide at |
|---|---|---|
| libebur128 dep vs hand-roll BS.1770 | Use libebur128 (correct, MIT) | Phase 1 |
| Linear-phase EQ | Minimum-phase v1; linear-phase later | Phase 3 |
| Default saturation aggressiveness | Tune by ear with the user | Phase 4 |
| Crossover freqs / band count | 3 bands, tuned with the user | Phase 4 |
| CLAP via extension vs native JUCE | Extension now | Phase 0 |
| "Loud" target exact value | −8 LUFS | Phase 5 |

---

## Decision log

- **Default loudness = −14 LUFS** (Ozone 10 "Streaming" default, per user) + one-click **Loud
  ~−8 LUFS** because the reference masters (Mike Dean / Travis Scott) sit at −4 to −8.
- **Saturation added to v1** (overriding the original "spine + dynamics + width" scope): the
  reference sound (Alchemist warmth, Mike Dean thickness) is *defined* by harmonic saturation;
  matching the curve without it would miss the texture. Easy to cut if the user vetoes.
- **Analyze-then-configure** model, **single plugin**, **JUCE+CMake+CLAP**, **macOS first**,
  **GPLv3**. Genre target = **hip-hop (Alchemist ↔ Mike Dean range)**.

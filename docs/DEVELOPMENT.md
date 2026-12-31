# Heliostat: development notes

How the project is organised, built and tested, and the design decisions behind it. For what Heliostat is and how to install it, see the [README](../README.md).

One plugin (VST3, CLAP, Standalone; AU on macOS; no AAX) that hosts the 12 Heliostat racks, fifteen racks added later (**Nebula NB-6** multiband dynamics, **Pulsar PS-8** dynamic EQ and **Lyra LY-3** pitch correction, all with touch screens; **Ember EM-2** tape/saturation, **Comet CM-1** transient shaper, **Parallax PX-4** stereo imager, **Orbit OB-2** phaser/flanger/tremolo, **Nova NV-1** clipper, **Gemini GM-2** doubler, **Vulcan VL-1** drive pedal, **Umbra UM-1** octaver, **Nimbus NM-2** de-noise/de-hum, **Vega VG-2** harmonizer / voice changer / guitar drop, **Quasar QR-2** envelope filter / auto-wah / wah and **Sirius SR-1** exciter), plus the Prism splitter and the Equinox mixer. It has a patchbay chain with up to 16 racks, at most 8 per path. It follows two internal specification documents, `INSTRUCCIONES.md` (function, DSP and architecture) and `DISENO.md` (look and behaviour), which are not part of this repository; code comments refer to their sections.

The product was called "Rack Suite" during development; the CMake targets, C++ classes and this folder still use that name internally. To change the product name, edit `RS_PRODUCT_NAME` / `RS_COMPANY_NAME` at the top of `CMakeLists.txt` and in `source/Product.h`.

## License

Heliostat is free software under the GNU Affero General Public License v3 (`LICENSE`). JUCE is used under its AGPLv3 option and the ASIO SDK under its GPLv3 option, so the proprietary Steinberg ASIO agreement does not apply. End-user terms are in `packaging/terms/`. Publish the `-Source.zip` that `packaging/build.ps1` creates next to every binary you distribute.

## Layout

| Path | Contents |
|---|---|
| `shared/racks.json` | Single source of truth for every parameter: ids, ranges, tapers, defaults, units. Embedded in the binary. |
| `shared/rackpresets.json` | Factory presets for each rack (138 in all), in real units. Embedded in the binary. |
| `scripts/` | `fetch-deps.sh`, plus the generators for the added racks' specs (`add-touch-racks.py`, `add-fx-racks.py`, `add-image-mod-racks.py`, `add-final-racks.py`, `add-lyra.py`, `add-pitch-filter-racks.py`, which also assigns every rack its library category), the rack presets (`make-rack-presets.py`, which validates every value) and their templates (`make-touch-templates.py`, `make-fx-templates.py`, `make-image-mod-templates.py`, `make-final-templates.py`, `make-pitch-filter-templates.py`) |
| `source/core` | Spec loader, tapers, shared DSP building blocks (`Svf.h` state-variable filters, `Analyzer.h` FFT spectrum), `RackProcessor` base class |
| `source/racks/<name>` | The 27 rack processors (Flare uses NeuralAmpModelerCore) |
| `source/routing` | Prism (splitter) and Equinox (mixer) |
| `source/host` | Chain model and rules, lock-free chain engine, DAW parameter pool, presets, plugin processor and web editor |
| `source/unit`, `cmake/Units.cmake` | The 27 single-effect plugins (see below) |
| `packaging/` | Release script, icon, terms, notices and the text files that go in the zip |
| `ui/` | Web UI (Vite + TypeScript). The prototype's `.dc.html` files are used **unmodified** as templates in `ui/src/templates`. `Nebula`, `Pulsar`, `Lyra`, `Ember`, `Comet`, `Parallax` and `Orbit` templates are generated from those templates (Ember and Orbit from Corona's layout, Comet from Dusk's, Parallax from Horizon's, Nova from Zenith's, Gemini from Halo's, Vulcan from Aurora's, Umbra and Sirius from Twilight's, Nimbus from Solstice's, Vega and Quasar from Orbit's). `ui/src/screens` holds the touch screens. |
| `tests/` | Unit tests: tapers, Prism/Equinox sums, dynamics curves, loudness, robustness (NaN/Inf/extreme values), chain rules, responses of every added rack, and (`HostTests.cpp`) the whole processor: undo/redo, rack presets, state recall |

## Building

Requirements: CMake ≥ 3.22, Node 20+, and a C++20 compiler (VS 2022 on Windows, Xcode 15+ on macOS).

```bash
bash scripts/fetch-deps.sh          # JUCE 8.0.15, NeuralAmpModelerCore v0.7.0, WebView2 SDK (Windows)
cd ui && npm install && npm run build && cd ..
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release        # macOS: -G Xcode (universal arm64+x86_64 by default)
cmake --build build --config Release
build/RackSuiteTests_artefacts/Release/RackSuiteTests     # unit tests
```

Output goes to `build/RackSuite_artefacts/Release/{VST3,AU,Standalone}`.

The UI in `ui/dist` is embedded at **configure** time. After rebuilding the UI, run `cmake -B build` again. Without `ui/dist`, a placeholder page is embedded instead.

To change the specs, rack presets or 3U templates, edit and re-run the matching script in `scripts/`. `make-rack-presets.py` fails if a value falls outside its parameter's range.

CI (`.github/workflows/build.yml`) builds Windows x64 (macOS is not enabled yet). It then runs the unit tests and pluginval (strictness 5) and uploads the binaries.

### Single-effect plugins

Every rack is also built as its own VST3 and CLAP ("Heliostat Solstice", ...). `cmake --build build --target RackSuiteUnits` builds them all; `-DRS_BUILD_UNITS=OFF` leaves them out.

- They are the same `RackSuiteProcessor`, constructed with one `RackType`. The chain is locked to that rack, the DAW sees only that rack's parameters (plus the host bypass), and only Solstice and Eclipse get a sidechain bus. Rack presets are shared with Heliostat.
- `RackSuiteUnitCore` compiles JUCE, the DSP and the UI once. Each plugin adds only its format wrapper and `source/unit/Unit.cpp`. `cmake/Units.cmake` explains how JUCE's module sources are swapped for that library.
- The UI shows `ui/src/unit.ts` instead of the patchbay: a bar plus the rack's unmodified template, cropped to the faceplate.
- To add one, add a line to `RS_UNITS`. **Never change a 4-letter code or key after a release:** DAW sessions depend on them.

### Windows release

```powershell
powershell -ExecutionPolicy Bypass -File packaging\build.ps1
```

It builds everything, runs the unit tests and writes `dist/Heliostat-<version>-Windows` (also zipped) and the source zip. `-SkipBuild` only repackages. The version comes from `project(... VERSION)` in `CMakeLists.txt`.

- There is no installer. On Windows a `.vst3` or `.clap` is one DLL, so users copy single files. The app is portable; settings and presets stay in `%APPDATA%\Heliostat`.
- If WebView2 is missing, the window says so and links to Microsoft's download.
- To sign, set `RS_SIGN_CMD` to the signing command, with `$f` where the file name goes. This path has not been tested with a real certificate.
- `packaging/make-assets.mjs` redraws the icon; `packaging/make-notices.mjs` collects the third-party licences.

### ASIO (Windows Standalone)

The Windows Standalone supports ASIO drivers. Pick the driver in **Options → Audio/MIDI Settings → Audio device type: ASIO**, at the top left of the app window. The ASIO headers come with JUCE 8, so no separate SDK download is needed. ASIO is on by default; turn it off with `-DRS_WITH_ASIO=OFF`. The VST3/AU plugins are not affected: inside a DAW the plugin always uses the DAW's own driver.

**Licence:** the ASIO SDK is dual-licensed (GPLv3 or Steinberg's proprietary licence). Heliostat is AGPLv3 and uses the GPLv3 option. If you show the "ASIO" name or logo, Steinberg's trademark rules apply.

### Languages

Every binary contains English and Spanish. `ui/src/i18n.ts` picks the language: `language.txt` in the presets folder if the user chose one, otherwise the Windows display language. Changing it reloads the page.

- Text in the templates and `racks.json` is translated in `dc.ts` by looking it up in `ui/src/texts.ts`. `rack/TEXT` gives a word its own meaning in one rack. The templates stay unmodified.
- Text written in code uses `L('English', 'Español')`. Names typed by the user go through `raw()` so they are never translated.
- Ids, saved sessions, preset files and the parameter names a DAW sees are the same in both languages.
- `source/host/Language.h` covers the few texts drawn by JUCE (the Standalone's Options menu and audio settings).
- In a browser, `?lang=es` or `?lang=en` picks the language, and `?selftest=1` works in both. Spanish words are longer, so look at the panel after changing a label.

### UI development

- `cd ui && npm run dev` opens the UI in a browser with a simulated backend (`ui/src/mock.ts`). The mock applies the same chain rules as the plugin and generates fake meter levels.
- `?rack=corona` (or any rack key, `prism`, `equinox`) selects a rack.
- `?unit=corona` shows that rack's single-plugin window.
- `?digital=1` switches the meters to LED.
- `?rp=NAME` (with `?rack=`) loads one of that rack's factory presets, e.g. `?rack=pulsar&rp=MASTER%20TONAL`.
- `?selftest=1` runs an automated interaction test: knob drag, wheel and double-click, toggles, selectors, library click and drag, tile move, context menu, split, bypass, Ctrl+Z / Ctrl+Shift+Z, and Pulsar's touch screen (add a band, drag a point, band buttons switching the knobs). Results appear in a box in the top-left corner.
- To run the real plugin against the dev server, set `RACKSUITE_DEV_URL=http://localhost:5173` before launching the Standalone.

## What has been verified (Windows x64)

- The Standalone and all 28 VST3 and CLAP plugins build. The unit tests pass: about 60 M checks, 0 failures.
- All 28 VST3 plugins pass pluginval at strictness 5. The 27 single-effect CLAPs pass clap-validator. The full Heliostat CLAP fails its three `state-reproducibility` tests, because values set on empty rack slots are not saved (they make no sound).
- The Standalone starts. The embedded WebView2 UI loads, and the C++ backend sends the initial preset and live CPU and meter values.
- All 14 original panels were screenshotted in VU and LED modes and compared with the prototype and PDF. Nebula and Pulsar were screenshotted with their factory presets.
- The UI interaction self-test passes all checks.

**Not verified yet:** use in a real DAW (automation, saving and recalling a project, latency reporting), a PC without WebView2, and the macOS / AU build.

## Implementation decisions and deviations

Items marked [Propuesta] in the spec were open for adjustment; each choice made is listed below. [Diseño] items were kept as specified.

1. **JS ↔ C++ bridge.** The UI uses JUCE's native functions and events (`rsParam`, `rsChain`, `rsPreset`, `rsFlare`, `rsUi`; plus the `rsState`, `rsParams` and `rsMeters` events). It does not use JUCE's `WebSliderRelay`. Relays assume a fixed parameter set, but here the meaning of each parameter changes with the chain. Gestures (begin/end) are still sent to the DAW.
2. **DAW parameters.** There is a fixed pool of 16 slots × 80 parameters (the spec says 16 × 16; Pulsar alone needs 75), plus a bypass per slot, plus the fixed Prism and Equinox parameters. Each parameter's name follows the rack in its slot, e.g. `03 Corona · DECAY`. When a rack is moved, its pool slot moves with it, so automation follows the rack.
3. **Changing the chain while audio runs.** The engine fades out over 10 ms, swaps in the new graph, then fades back in over 10 ms. It does not run two graphs in parallel. Existing rack instances are reused, so reverb and delay tails are not reset. Graphs are swapped lock-free, and old graphs are freed on the message thread.
4. **Bypass / POWER.** The dry signal is delayed by the rack's latency, and the switch uses a 5 ms crossfade. Latency on paths A and B is compensated before MIX.
5. **Prism L/R** feeds L to A and R to B as dual mono. Equinox in L/R mode puts A back on the left and B on the right.
6. **Pan in Equinox** uses a constant-power balance law capped at unity, so the center is 0 dB on both sides. **BALANCE** uses the prototype's law: `gA = (1 − bal)·2`, `gB = bal·2` [Diseño].
7. **Twilight SYNC.** When SYNC is on, the TIME knob is ignored and DIV sets the time. This is the spec's main proposal.
8. **Meters.** 0 VU = −18 dBFS RMS. It can be changed to −14 or −20 in the settings menu (click the Heliostat wordmark, top left) and is saved with the session.
9. **Presets and state** are versioned JSON in real units (dB, Hz, ms). Flare's `.nam` / IR files are saved both by path and embedded as base64, so a project still opens on another machine. The plugin ships with **no** NAM models or IRs, as agreed. The cartridges start empty.
10. **Dependencies.**
    - JUCE is pinned to 8.0.15. The spec targets JUCE 8, and JUCE master is already 9.x.
    - NeuralAmpModelerCore is pinned to v0.7.0 (MIT).
    - On Windows the WebView2 SDK is linked statically. End users need the Edge WebView2 Runtime, which Windows 10/11 already include.

11. **Added racks (not in the spec).**
    - **Nebula NB-6**, multiband dynamics:
      - 4 bands with Linkwitz-Riley crossovers. With no gain change, the bands sum flat (tested to ±0.2 dB).
      - 2 floating dynamic bands (bells with their own detector).
      - Per band: threshold, range (negative compresses, positive expands), attack, release, gain, solo and on. Shared ratio, knee, auto-release, output and mix.
    - **Pulsar PS-8**, 8-band dynamic EQ:
      - Shapes: bell, shelves, cuts at 6–96 dB/oct, notch, band-pass and tilt.
      - Each band can be placed on stereo, L, R, mid or side, and has its own range and threshold.
      - Optional pre/post analyzer.
    - Both are 3U and have original names and looks; they copy no other product's branding. The screen shows a spectrum, curves and gain reduction. Touch gestures:
      - Drag points, crossovers and thresholds.
      - Wheel changes Q (or range on Nebula).
      - Double-tap adds or removes a band.
      - On-screen buttons pick the band, type, slope and placement.
    - The physical knobs follow the band selected on the screen.
12. **Undo / redo.** The host keeps up to 100 snapshots of the whole session. It records chain edits, preset loads, Flare file changes, rack-preset loads and knob moves; a knob move is recorded once the gesture ends and 350 ms pass with no change. Use Ctrl+Z, Ctrl+Shift+Z / Ctrl+Y, or the ↶ ↷ buttons next to the preset name. Snapshots refer to NAM/IR data by content hash, so history does not copy models, and undo does not reload a model that did not change. Loading a project starts a fresh history.
13. **Rack presets.** The **PRESET** chip in the bay header lists the selected rack's factory presets and the user's own, and has save, save-as and delete. User rack presets are `.rsrack` JSON files in `<user presets>/Racks/<rack>/`. Loading one sets every parameter of the rack: a parameter the preset doesn't name goes back to its default. Touching a knob marks the preset as modified (`*`). Slots keep their DAW parameter pool across save and load, so automation stays with its rack.

14. **Mono / stereo input and output.**
    - **DAW layouts:** mono→mono, mono→stereo, stereo→stereo and stereo→mono. The chain itself always runs in stereo; a mono input is copied to both sides.
    - **IN jack:** click it to choose STEREO, MONO (L+R)/2, LEFT only or RIGHT only. LEFT or RIGHT sends one input to both sides, e.g. a guitar on input 1 of the interface.
    - **OUT jack:** STEREO or MONO, where MONO is (L+R)/2 so a centred sound keeps its level. A mono output bus is always summed this way.
    - The modes are saved with the chain preset and the session, and changing them is an undo step. Presets saved before this change load as stereo/stereo.
    - On a mono DAW track the jack shows "MONO · DAW" and the menu is disabled.

15. **Ember EM-2: tape / saturation (2U, added).**
    - **Main controls:** DRIVE (0–24 dB), TONE (tilt around 1 kHz), OUTPUT and MIX. TYPE switches between three characters:
      - **TAPE:** soft symmetric saturation.
      - **TUBE:** asymmetric saturation, so it adds even harmonics.
      - **IRON:** a transformer, where the lows saturate first.
    - **Tape transport (TAPE only):** BUMP (head bump at 70 Hz), HF (high-frequency roll-off), WOW, FLUTTER, EMPH (pre-/de-emphasis, so highs saturate earlier) and HISS.
    - **AUTO GAIN** keeps a −20 dBFS signal at the same level whatever the drive.
    - The non-linearity runs 4× oversampled. Latency is fixed at about 1.6 ms (oversampling plus the wow centre) in every mode, so changing mode doesn't upset the DAW's delay compensation. The dry signal for MIX is aligned to the same latency.
16. **Comet CM-1: transient shaper (1U, added).**
    - **Controls:** ATTACK and SUSTAIN (−100…+100 %), MIX and OUTPUT. SPEED is FAST or SLOW. CLIP is a soft output ceiling, DIFF lets you hear only what is added or removed, and LINK uses one detector for both channels.
    - **How it works:** there is no threshold; it compares envelopes, so it reacts the same at any level. With ATTACK and SUSTAIN at 0 the audio passes bit-exact, and it adds no latency.
    - **Meter:** the needle and LEDs show how much it is changing; the readout is signed (+ boost, − cut).
    - A gate at −65 dB stops SUSTAIN from raising the noise floor.

17. **Parallax PX-4: stereo imager (2U, added; Horizon's layout).**
    - **Four bands with a WIDTH knob each** (0 = mono, 100 = unchanged, 200 = double side). The small knobs under LOW, LO-MID and HI-MID set the three crossovers (Linkwitz-Riley, as in Nebula). The small knob under HIGH is BALANCE (printed L … R). Each band has a SOLO switch.
    - **Left column:** MONO BASS (an LR4 high-pass on the side, so everything below it is centred) and SPACE.
    - **SPACE** widens near-mono sources by adding a delayed (11 ms), band-limited (300 Hz–7 kHz) copy of the mid to the side only.
    - **Mono stays safe:** it works in mid/side and leaves the mid untouched, so the mono sum is the same whatever WIDTH and SPACE do. The tests check this.
    - **SIDE** (the old EQ IN switch) plays only the side signal on both outputs.
    - **METER:** OUT shows the output level; CORR moves the needle from −1 (left stop) through 0 (centre) to +1 (right stop), and the readout shows the value. The VU face keeps its dB scale, so CORR is read from the readout.
    - No latency. With everything at default the output matches the input in level (the crossovers only add phase shift, the same on both channels).
18. **Orbit OB-2: phaser / flanger / tremolo (2U, added; Corona's layout).**
    - **Why it exists:** Aurora AR-1 already has simple PHA/FLG/TRM modes in 1U (INSTRUCCIONES.md §7.9). Orbit is the deeper version and Aurora is unchanged.
    - **Big knobs:** RATE (0.05–10 Hz), DEPTH, FEEDBACK (bipolar, −95 … +95 %) and MIX.
    - **Small knobs:**
      - MANUAL: the sweep centre. In the phaser it runs from 80 Hz to 5 kHz; in the flanger it sets the minimum delay, 0.1–5 ms; in harmonic tremolo it sets the crossover, 200 Hz–2 kHz.
      - SPREAD: the LFO offset between channels, 0–180°. At 180° the tremolo becomes an auto-pan.
      - SHAPE: sine → triangle → square.
      - OUTPUT.
    - **Switches:**
      - SYNC: RATE picks a tempo division in 8 zones (2/1, 1/1, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/32). The RATE labels change to the divisions, and while the host transport runs the LFO locks to the bar.
      - 8 STG: an 8-stage phaser instead of 4.
      - HARM: harmonic tremolo, where the lows and highs pulse in opposite phase.
      - WET: 100 % processed signal, for sends.
    - **Clicks:** changing TYPE or the stage count fades the effect out and back in over 8 ms, so it doesn't click.
    - No latency.

19. **Nova NV-1: clipper (1U, added; Zenith's layout).**
    - **Controls:** INPUT (0 to +18 dB), CEILING (−12 to 0 dBFS) and SOFT (from a hard clip to a knee that starts up to 6 dB below the ceiling).
    - **OVERS:** clips 4× oversampled. Latency is the same with it on or off, so DAW delay compensation never changes.
      - With OVERS off, the ceiling is exact.
      - With OVERS on, the downsampling filter can overshoot slightly (inter-sample peaks), so put Zenith after it.
    - **Switches:** LINK applies the same clipping to both channels. MATCH lowers the output by the INPUT amount, for a fair comparison. DELTA plays only what is clipped off; it is silent when nothing clips, also with OVERS.
    - **Meter:** the needle shows how much is being clipped.
20. **Gemini GM-2: doubler (1U, added; Halo's layout).**
    - **How it works:** each voice is a copy of the mid signal, pitch-shifted a few cents with a delay-line shifter (two crossfading reads, 40 ms window) and delayed. The left voice goes up in pitch and the right one goes down.
    - **Controls:** DETUNE (0–30 cents), DELAY (0–40 ms), WIDTH and MIX.
    - **Switches:**
      - 4 VOX: two more voices, with half the detune and more delay.
      - HPF: no lows below 120 Hz in the voices.
      - HUMAN: slow drift in pitch and timing.
      - WET: voices only, for sends.
    - No latency.
21. **Vulcan VL-1: drive pedal for guitar (1U, added; Aurora's layout).**
    - **TYPE:**
      - BOOST: clean up to +20 dB.
      - OD: gain only above 720 Hz, soft clipping.
      - DIST: high gain, hard clipping.
      - FUZZ: asymmetric clipping; with BIAS it sputters like a fuzz on a dying battery.
    - **Knobs:** DRIVE, TONE (dark to bright), LEVEL (output, roughly matched across types) and BIAS (adds even harmonics in every type). BLEND mixes in the clean signal.
    - **Switches:** TIGHT (cuts lows before clipping), MID+ (+6 dB at 800 Hz), BRIGHT and GATE.
    - Clipping is 4× oversampled. Latency is fixed (a few samples), and the clean signal for BLEND is aligned to it.
22. **Umbra UM-1: octaver (1U, added; Twilight's layout).**
    - **Type:** an analog-style monophonic octaver: one note at a time, like the classic pedals.
    - **How it works:** a tracking filter (RANGE BASS / GTR / HIGH) isolates the fundamental. A comparator with hysteresis and two flip-flops divide the frequency by 2 and by 4.
    - **Octaves down:** OCT −1 and OCT −2 multiply the fundamental by those dividers, so they keep the note's dynamics. With SQUARE they are square waves instead, which sounds more like a synth.
    - **Octave up:** OCT +1 is a full-wave rectifier. TONE filters the low octaves.
    - **GATE:** mutes the octaves below −50 dBFS.
    - No latency.
23. **Nimbus NM-2: de-noise and de-hum (2U, added; Solstice's layout).**
    - **De-noise:**
      - It uses an STFT: 1024 points at 44.1/48 kHz (2048 at 88.2/96 kHz), with 75 % overlap.
      - The noise floor of each band is estimated automatically. Bands that don't rise SENS dB above it are reduced by up to REDUCTION dB.
      - SMOOTH smooths the gain over time and frequency, which reduces "musical noise".
      - With REDUCTION at 0 the output is the input exactly, delayed by one frame.
    - **FREEZE:** keeps the current noise estimate. Like any adaptive de-noiser, a note held unchanged for several seconds can start being treated as noise; FREEZE, set after a stretch of pure noise, avoids that.
    - **De-hum:** HUM sets the cut depth at 50 Hz (60 HZ switches to 60 Hz) and at the first HARMONICS harmonics. Every notch is about 4 Hz wide.
    - **Other switches:** LO CUT is a 40 Hz high-pass. DELTA plays what is removed.
    - **Latency:** one STFT frame (1024 samples at 48 kHz, about 21 ms), reported to the DAW.

24. **Lyra LY-3: real-time pitch correction (3U touch screen, added).**
    - **What it's for:** voices and other sources that play one note at a time.
    - **Detection:**
      - YIN on the mono sum, decimated to about 12 kHz, with a 21 ms window every 4 ms.
      - Then a refinement at the full sample rate. The tests show under 3 cents of error from 70 Hz to 1 kHz.
      - RANGE: LOW 55–500 Hz, MID 75–900 Hz, HIGH 140–1400 Hz.
    - **Target note:** the nearest enabled note, with a little hysteresis.
      - There are 12 automatable switches, `n_c` … `n_b`.
      - On the screen, the KEY and SCALE chips set them: chromatic, major, minor, harmonic minor, both pentatonics, blues. Tapping a key on the on-screen keyboard toggles one note.
      - The screen remembers the key and scale you picked. After loading a preset it shows the first match, because A minor and C major share the same notes.
    - **Controls:**
      - RETUNE: how fast it reaches the note; 0 gives the robotic effect.
      - HUMANIZE: makes RETUNE up to 5× slower on sustained notes, so natural vibrato survives.
      - FLEX: leaves notes alone if they are already within N cents.
      - AMOUNT, TRANSPOSE (whole semitones) and A4 REF (430–450 Hz).
    - **Shifting:**
      - It reads a delay line at a different speed. When the read point drifts too far, it jumps exactly one detected period with a short crossfade, so the waveform splices without a seam.
      - Formants move with the shift. That is inaudible for tuning corrections, but large TRANSPOSE amounts sound "chipmunk".
      - With AMOUNT 0 and TRANSPOSE 0 the output is the input exactly, only delayed.
    - **Latency:** fixed at about 14 ms, set by the lowest note of the LOW range.
    - **Screen:** a scrolling pitch graph with the sung pitch in grey and the corrected pitch in colour. Enabled notes are shaded, and the target note is highlighted. The readout shows the input note, its deviation and the correction.

25. **Vega VG-2: harmonizer, voice changer and guitar drop (2U, added).**
    - **Voices:** two shifted voices. PITCH sets voice 1 in whole semitones (±24), FINE adds cents, and VOICE 2 / LEVEL 2 add a harmony. GLIDE sets how long a new interval takes to arrive, for whammy-style bends when PITCH is automated. WIDE detunes L/R by ±8 cents for a doubled sound.
    - **MODE: VOICE**, for singing.
      - Engine: a phase vocoder with peak phase locking (Laroche–Dolson).
      - KEEP FORMANT keeps the vocal tract shape when shifting, using a "true envelope" whose resolution follows the detected note. FORMANT moves that envelope on its own, making the voice bigger or smaller without changing the note. With KEEP FORMANT off, the timbre follows the pitch ("chipmunk" / "giant").
      - Latency: 21 ms (HQ: 43 ms, better on low voices).
    - **MODE: DROP**, for guitar and bass.
      - Engine: a time-domain shifter. It re-reads the signal at another speed, so every note of a chord moves exactly, then splices by correlation (with a sub-sample jump) when the read point leaves its 20 ms window.
      - Latency: 12 ms.
      - Tests: an A major triad lands within 5 cents at −2 and +7.
      - Limitation: an octave down is clean on single notes and power chords. On full triads one note can be up to ~15 cents off, because equal-tempered notes never share a common period.
    - **MODE: ROBOT:** VOICE with all phases at zero, for a monotone robot voice.
    - **Bypass:** with PITCH, FINE and FORMANT at 0 the output is the input exactly, only delayed.
26. **Quasar QR-2: envelope filter, auto-wah and wah pedal (2U, added).**
    - **Filter:** a resonant state-variable filter, band-pass "wah" by default or LOW PASS. RESO sets Q from 0.7 to 16.
    - **ENV:** the input envelope opens the filter. FREQ sets where it starts and RANGE how many octaves it travels (negative values sweep down). SENS is the detector gain and SPEED sets attack and release.
    - **AUTO:** an LFO (RATE, or a tempo division with SYNC) sweeps RANGE octaves from FREQ.
    - **PEDAL:** the FREQ knob becomes the pedal (HEEL → TOE, 200 Hz – 3.2 kHz). Automate it, or map an expression pedal to it from the DAW.
    - **STEREO:** in AUTO the right channel's LFO runs 90° behind; in ENV each channel follows its own envelope.
    - **Meter:** the FREQ position shows where the filter is. No latency.
27. **Sirius SR-1: harmonic exciter and bass enhancer (1U, added).**
    - **Highs:** a 24 dB/oct high-pass at TUNE (1–8 kHz) feeds a harmonic generator, whose output is *added* to the signal.
      - TYPE: EVEN (warm), ODD (edgy) or MIX.
      - DRIVE: the generator works on the band normalised by its own envelope, so the colour does not depend on input level. Tests show the same harmonic ratio at −40 and −10 dBFS.
      - AMOUNT: how much is added.
      - To keep aliasing above 0.4 fs without oversampling, the band is limited to 0.2 fs before shaping.
    - **BASS:** psychoacoustic bass. It generates the 2nd–5th harmonics of everything below 100 Hz (60 Hz with LOW), so the bass is heard on small speakers.
    - **Other controls:** AIR adds +3 dB at 12 kHz. LISTEN plays only what is added. No latency.
28. **Library categories (added).** The rack library in the sidebar is grouped by kind of effect:
    - Dinámica
    - EQ y filtros
    - Saturación y realce
    - Amps y drive
    - Modulación
    - Reverb y delay
    - Afinación y voz
    - Utilidades

    The category is the `group` field in `shared/racks.json`, set by `scripts/add-pitch-filter-racks.py`.

## Open questions for the product owner

- **Plugin codes.** Set to `Hst1` / `Hlst`, plus one per single plugin in `cmake/Units.cmake`. Never change them after the first public release: that breaks existing DAW sessions.
- **Signing.** `packaging/build.ps1` can sign, but no certificate is configured yet. macOS signing and notarization are not configured.
- **Factory presets.** The 9 suite presets and 138 rack presets are reasonable starting points; their exact values should be reviewed by ear.
- **Plugin parameter count.** Growing the pool to 80 parameters per slot changes the DAW parameter list. Sessions saved with the earlier 20-per-slot builds will not recall automation. That doesn't matter before the first release, but don't change the pool size after it.

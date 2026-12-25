# Drum Suite

**Version 0.9.2-alpha.1 — Linux x86_64** · GPL-3.0-or-later

> **Public alpha.** The full seven-page chain is usable, but factory presets
> and final tuning are planned after feedback. Expect parameter/preset changes;
> use it on copies of important sessions.
>
> [Download v0.9.2-alpha.1](https://github.com/tylorismusic-commits/drum-suite/releases/tag/v0.9.2-alpha.1)

A drum channel strip in the Suite visual language. The whole chain is now
working: **Bleed Out → Sample → EQ → Comp → Drive → Clip → Limit**.

![Drum Suite — Bleed Out](docs/kick.png)

## Pages

The chain is fixed, left to right:

```text
Input → BLEED OUT → SAMPLE → EQ → COMP → DRIVE → CLIP → LIMIT → Output
```

- **REAPER embedded UI** — optional TCP/MCP mixer-strip view showing the whole
  signal chain in one tall, scrollable strip with live meters; double-click the
  strip to open the full editor window.

| Page | Status |
|---|---|
| **BLEED OUT** | Working: bypass, Threshold, DeBleed, Ghost + scope; high band follows the gate edge |
| **SAMPLE** | Working: 4-voice loader, gate/transient trigger, pitch, start, reverse, choke, fade |
| **EQ** | Working: low shelf, two peaks, high shelf, HPF/LPF + curve |
| **COMP** | Working: transient shaper + 76 / 2A / VCA models, GR history |
| **DRIVE** | Working: Valve, Console, Bus, Tape, Transformer + auto gain |
| **CLIP** | Working: soft / hard / diode, 1x/2x/4x, ceiling and clip LED |
| **LIMIT** | Working: true-peak safety limiter with lookahead and GR history |

The drum selector across the top chooses the profile: **Kick, Snare, Tom, Hat,
Ride, Room, OH, Bus**. It changes detector focus, gate defaults and sample
category, not the whole preset.

## Bleed Out

The full three-knob de-bleed gate from the standalone Bleed Out:

- **Threshold** — raise until the gate opens on every hit.
- **DeBleed** — high-band attenuation between hits, driven from the drum body.
- **Ghost** — ghost-note amount; the ghost icon toggles ghost mode.
- 2 ms fixed lookahead, profile-automated reduction/decay/attack/saturation.
- Scope with input and gate envelope.

![Drum Suite — Snare ghost mode](docs/snare-ghost.png)

## Sample

The Sample page layers a multisample instrument over the gated drum. Put mono
or stereo WAV files, SFZ instruments, or SF2 soundfonts in:

```text
~/.local/share/drum-suite/samples
```

Drag WAV, SFZ or SF2 files, or a folder, onto the plug-in to copy them into
the sample folder. Relative SFZ sample paths are preserved; name collisions get
a `(2)` suffix, and a file called `instrument.sfz` is renamed from its parent
folder so TCI packs do not overwrite each other.

Each page tab has a lock icon. Lock a page and **RECOMMENDED** leaves that
page's settings untouched while updating the unlocked pages.

The browser shows folders first; click a folder to enter it, `..` to go back.
`.wav`, `.flac`, `.sfz` and `.sf2` files can be loaded. **LOAD ALL WAVS** maps
the current folder as velocity layers; **ZONES** opens the full map editor.

The zone map lists every region and lets you edit start/end, velocity range,
round-robin position/length and root note. **FOLDER VEL** and **FOLDER RR**
rebuild the map from the current folder as velocity layers or round robins.
The selected zone has a waveform view with draggable **START** and **END**
lines, plus the same values as sliders. **SLICE x4** detects four hits in the
selected sample and creates four round-robin slices. Edits are written to `_drum_map.sfz` in the sample folder
so they survive a session reload. The map header shows **PLAYING x / y**, and
the current zone is highlighted while it plays. **FOLDER VEL** follows hit
strength (or MIDI velocity); **FOLDER RR** cycles one zone per hit. Saving a
map no longer resets the round-robin position back to zone one.

The player supports up to 32 voices, SFZ/SF2 key and velocity ranges, round
robins (`seq_length`/`seq_position`), choke groups (`group`/`off_by`), stereo
samples, FLAC/WAV, loop points and per-zone start/end, tuning, pan and volume.
SFZ amplitude envelopes and filters are not implemented yet; the sample plays
as a one-shot. Audio gate triggers are edge-detected, so a held gate fires once
instead of retriggering every sample.

- **Flip Phase** inverts the sample layer without touching the direct signal.
- **Retrigger** sets a hold-off from Off to 500 ms so one hit cannot retrigger
  the sample inside that window.
- **MIDI Note** picks the note that triggers this instance. The default follows
  the drum tab using the GM map: Kick C1 (36), Snare D1 (38), Tom A1 (45),
  Hat F#1 (42), Ride D#2 (51), Room F1 (41), OH C#2 (49), Bus C1 (36).
- **Sample On** enables the layer; loading a file turns it on.
- **Level** and **Direct** balance the sample against the gated direct signal.
- **Pitch** ±24 semitones, **Start** moves the playback start point (shown as
  a marker on the waveform).
- **Reverse**, **Choke**, **Flip Phase** and **Fade** shape the one-shot.
- **Trigger** chooses **Gate** (Bleed Out opens), **Transient** (independent
  input onset detector), **Always** (either audio source) or **MIDI**.
- **Sensitivity** sets the transient threshold.
- **Offset** delays the sample by 0–10 ms for alignment.
- 32 voices; choke is on by default. The waveform badge shows the live voice
  count and trigger LED.
- The sample path is saved in CLAP/LV2 state and reloaded if the file is still
  in place.

The waveform shows the first loaded layer. Audio is loaded from disk at
runtime, not embedded in the plugin state, so a recalled session shows the same
instrument path and reloads it from disk.

### TCI instruments

`tools/tci2sfz/tci2sfz.py` is a standalone Slate Trigger `.tci` → SFZ + WAV
converter with velocity layers and round robins:

```bash
python3 tools/tci2sfz/tci2sfz.py "Snare Z3.tci" -o ~/tci-sfz
python3 tools/tci2sfz/tci2sfz.py /path/to/library -o ~/tci-sfz --bank
```

It uses the MIT-licensed clean-room decoder from `tci2wav`. TCI is a
proprietary Slate/Trigger format and the decoder is unofficial; only use files
you are licensed to use. Stereo TCI attacks may be missing their first ~2 ms
because that part of the format is still undecoded.

![Drum Suite — Sample](docs/sample-page.png)

## EQ

Four bands plus filters, all after the gate and sample layer:

- Low shelf at 80 Hz, low-mid peak at 250 Hz, high-mid peak at 1.2 kHz, high
  shelf at 6 kHz, ±12 dB each.
- HPF 20–500 Hz and LPF 500 Hz–20 kHz.
- The curve is drawn from the same biquad coefficients as the audio path.

![Drum Suite — EQ](docs/eq.png)

## Compressor and transient shaper

The COMP page starts with a stereo-linked transient shaper before the
compressor:

- **Attack** (−100…+100) boosts or softens the leading edge.
- **Sustain** (−100…+100) boosts or reduces the body after the hit.
- **Sens** adjusts the fast/slow envelope detector.
- The transient stage can be bypassed with the **TRANSIENT** switch.

It uses a fast envelope (0.2 ms attack, 40 ms release) and a slow body
envelope (15 ms attack, 180 ms release). Attack and Sustain are bipolar, so
the same knob tightens or thickens the drum.

Three drum-relevant compressor models follow, reusing Comp Suite's DSP:

- **76** — blue-stripe FET peak limiter; fast and aggressive on kick, snare
  and toms.
- **2A** — optical leveler with program-dependent attack and release; the
  Ratio knob becomes the **Limit** switch above 4:1.
- **VCA** — clean, stereo-linked bus compressor for room, overheads and the
  drum bus.

The drum guide sets sensible attack/sustain values per profile; the
RECOMMENDED button restores them.

Controls: Input / Peak Reduction / Threshold (model-dependent), Ratio,
Attack, Release (hidden on 2A), Makeup, Mix and Sidechain HPF. The models use
Comp Suite's output trim, so the default profiles sit within about 2 dB of the
input level. A gain-reduction history runs above the controls, and the output
meters show the post-compressor level.

Each drum profile carries its own compressor model and defaults; selecting a
drum tab therefore changes the compressor as well as the gate.

![Drum Suite — Compressor](docs/comp.png)

## Drive

Five Patina saturation colours, one band, with a live transfer curve:

- **Valve** — even harmonics and a thick low mid.
- **Console** — op-amp edge for snare and tom cut.
- **Bus** — dense, controlled harmonic glue.
- **Tape** — soft top and a round low end.
- **Transformer** — iron weight and low-mid push.

Drive, Character, Tone and Mix shape the stage; **Auto Gain** tracks the input
and output level so parallel drive does not jump. The transfer display uses the
same shaper curve as the audio path.

![Drum Suite — Drive](docs/drive.png)

## Clip

A controllable clipper after the drive stage:

- **Soft** — rounded knee that keeps the hit together.
- **Hard** — flat top for a dense, obvious clip.
- **Diode** — asymmetric clipping with even harmonics.
- Drive pushes into the ceiling; Ceiling sets the output limit (−12…0 dB).
- Mix blends the clipped and dry paths.
- Oversampling **1x / 2x / 4x**. The output is always padded to the same
  45-sample latency, so host delay compensation does not jump when the mode
  changes.
- **Auto Gain** only attenuates, so the ceiling still holds.
- The clip LED holds for 250 ms.

![Drum Suite — Clip](docs/clip.png)

## Limit

The final safety stage is a lookahead limiter:

- Ceiling −12…0 dB, Release 20…1000 ms, Lookahead 0.2…2 ms.
- **True Peak** runs 4× oversampled detection; off falls back to sample peaks.
- Mix blends the limited and dry paths.
- The detector lookahead changes without moving host delay compensation: the
  stage always reports 141 samples (2 ms + the half-band filter).
- Gain-reduction history and a red GR indicator.
- The whole chain reports 282 samples at 48 kHz (gate + clipper + limiter).

![Drum Suite — Limit](docs/limit.png)

## REAPER embedded mixer UI

In REAPER, right-click Drum Suite in the FX list (or its title bar) and choose
**Show embedded UI in MCP** to place a vertical channel strip inline in the
mixer, or **Show embedded UI in TCP** for the track panel.  The strip requests
a tall slot and fills whatever height REAPER makes available.  At normal
mixer-strip width it uses a single-column list with knobs, labels and live
values, plus a right-hand scrollbar; wider embedded areas (140 px+) switch to
the compact 3-column grid with labels below the knobs.  All sections are
stacked in signal order: DRUM PROFILE (eight direct-choice drum buttons),
INPUT/GLOBAL, BLEED OUT, SAMPLE, EQ, COMP, DRIVE, CLIP, LIMIT and OUTPUT.
Direct-choice pills select the drum profile, compressor/drive models, clip
shape, oversampling and sample trigger; selecting a drum also applies that
drum's recommended defaults, and the strip accent follows the selected drum.
The bottom OUTPUT section carries the output fader, L/R output level bars,
compressor GR and limiter GR, with gate/ghost/clip status LEDs and read-only
sample/zone status text.  Drag knobs/faders, wheel to scroll in list mode (or
over empty/scrollbar areas in grid mode) and to nudge knobs in grid mode.
Double-click the strip anywhere to open the full editor in a floating window.

## Per-drum recommended settings

Each drum tab carries a complete guide for the whole strip, not just the gate:
threshold and DeBleed, EQ moves and filters, compressor model and time
constants, drive colour, clip shape, limiter ceiling and sample defaults. The
guide is applied when you pick a drum, so a new mixer starts from a sensible
Kick, Snare, Tom, Hat, Ride, Room, OH or Bus setup instead of a blank channel.

The strip at the bottom of every page names the current target values. Active
continuous knobs also show a translucent recommended arc plus a small gold
target tick. If you change a module and want the starting point back, click
**RECOMMENDED** in the header (or double-click a knob to return that parameter
to the current drum's guide).

## Known limitations

- The sample path is saved, not the audio. If the WAV moves or is deleted,
  the slot recalls empty.
- MIDI sample triggering responds to any note-on because 0.8 has one sample
  slot.
- Trigger offset is positive (0–10 ms); negative pre-trigger is not implemented.
- After an LV2 state recall, the audio sample reloads, but the LV2 editor may
  keep showing the previous sample name until it is reopened.

## Build

Requires CMake 3.16+, a C++20 compiler, Cairo, FreeType, X11 and LV2.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Install for the current user:

```sh
cmake -S . -B build \
  -DCLAP_DIR="$HOME/.clap" \
  -DLV2_DIR="$HOME/.lv2"
cmake --build build -j
cmake --install build
```

## Status

**0.9.0-alpha.4 fixes:** the Bleed Out high band now triggers from the main
gate edge. Sub-threshold snare/hat bleed can no longer open the de-bleed high
band while the visible gate is closed, so the short snare blips on a full-kit
sample are gone. Kick beater click and body are unchanged.

**0.9.0-alpha.3 fixes:** the Sample Trigger labels (Transient / Always) clear
the knob; the diode transfer curve stays inside its box; and typed release,
attack and lookahead values accept real times — typing `60 ms` on Release now
lands at 60 ms instead of maxing the control.

**0.9.0-alpha.2 fixes:** Bleed Out bypass button; input/output and Sample
offset suggestion highlights no longer cover markings; the Sample page knobs
are on a clean 4×2 grid; and dragging a control replaces the footer caption
with its value instead of drawing over it.

The preset bar now has a factory and user bank: save, rename, duplicate,
delete, export and drag-drop import.

0.9.0 adds the transient shaper and completes a regression pass over the
Suite plugins:

- 1040×720 panel with seven page tabs and the eight drum profiles.
- BLEED OUT page fully working (CLAP + LV2), with a module **BYPASS** button.
- SAMPLE page: folder browser, waveform, 4 voices, trigger from the gate,
  pitch/start/reverse/choke/fade and direct/sample balance.
- EQ page: four bands + HPF/LPF with a live curve.
- COMP page: 76, 2A and VCA models with GR history, makeup, mix and sidechain
  HPF; per-profile compressor defaults.
- DRIVE page: Valve, Console, Bus, Tape and Transformer models, transfer curve
  and auto gain; per-profile drive defaults.
- CLIP page: soft/hard/diode shapes, drive, ceiling, mix, 1x/2x/4x
  oversampling, auto gain and a clip LED.
- Fixed 45-sample clipper latency in every oversampling mode.
- LIMIT page: true-peak lookahead limiter, ceiling, release, lookahead, mix,
  GR history and a fixed 141-sample stage latency.
- Every page is inset inside the input/output meter rails.
- Suggested-range arcs on continuous knobs, matching Vocal Suite.
- Sample trigger modes now behave differently: Gate, Transient and Always.
- Sample trigger sensitivity, voice-count badge and start marker.
- Compressor gain staging corrected with the model output trims; default
  profiles now land within about 2 dB of the input level.
- Power now bypasses the whole chain; True Peak actually switches between
  4× detection and sample peaks.
- Recommended button and per-page value bar, using the drum cheat-sheet
  starting points.
- COMP page transient shaper with bipolar Attack/Sustain and per-drum guide
  values.
- Sample path saved in CLAP state and the LV2 state interface; reloaded on
  recall.
- MIDI sample trigger mode, any note-on.
- 0–10 ms trigger offset and sample sensitivity.
- Five full-chain factory presets.
- Every page stays inside the meter rails; the Sample browser is shortened so
  it no longer covers the global Input knob.
- Transient shaper in the COMP page, before the compressor.
- Per-drum transient defaults in the recommended guide.
- All Suite plugin test suites were run as a regression pass.
- Tests: DSP, transient shaper, sample player/trigger modes/MIDI/offset, EQ,
  compressor, drive, clipper, limiter, suggested ranges, state helpers,
  full-chain rates, power bypass, recommended guide, panel loading, layout,
  geometry and TTL.

Next: after this alpha, factory presets, tuning and release QA.

## Licence

GPL-3.0-or-later. See `THIRD_PARTY_NOTICES.md`.

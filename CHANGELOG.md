# Changelog

## 0.9.2-alpha.1 — 2026-12-25

- Added the REAPER embedded TCP/MCP mixer-strip UI (CLAP `cockos.reaper_embedui`
  extension): all 65 parameters in signal order, direct-choice pills for the
  drum profile, compressor/drive models, clip shape, oversampling and sample
  trigger, per-drum accents and recommended guide arcs, output L/R and
  compressor/limiter GR meters, sample/zone status readout, wheel scrolling,
  and double-click to open the floating full editor.
- Initialize `Shared::sampleZone`/`sampleZoneCount` so the embedded status
  readout never observes an indeterminate zone.

## 0.9.0-alpha.12 — 2026-11-20

- Fix a stray hairline across the page-tab row.  `text()` ends with
  `cairo_show_text`, which leaves a current point in the path; the lock icons
  are drawn with `cairo_arc`, which joins that point to the arc, and the
  following `cairo_stroke` drew the join as a line across the tabs.  Widgets
  now start from a clean path.
- Draw the Ghost button outline again (the gradient fill cleared the path
  before the outline stroke).

## 0.9.0-alpha.11 — 2026-11-19

- User preset bank: save, rename, duplicate, delete, export and drag-drop
  import, alongside the factory presets. Sample files are not embedded in a
  preset.
- Preset files live in `~/.config/DrumSuite/presets` and export to
  `~/Documents/Drum Suite Presets`.

## 0.9.0-alpha.10 — 2026-11-19

- Per-page lock icons: RECOMMENDED skips locked pages and updates the rest.
- Zone map: selected-zone waveform with draggable START/END lines, matching the
  single-hit view.
- Added a RETRIGGER control from Off to 500 ms; pulses inside the window are
  ignored.
- Edits/Save preserve the round-robin position and active voices.

## 0.9.0-alpha.9 — 2026-11-18

- Saving a zone map no longer replaces the player state and resets the
  round-robin counter to zone one. Edits/Save preserve the current RR position
  and active voices.
- Added a live **PLAYING x / y** indicator and highlighted playing zone in the
  zone map, plus a `ZONE x/y` badge on the Sample page.
- Clarified the two mapping modes: FOLDER VEL follows velocity, FOLDER RR
  cycles each hit.

## 0.9.0-alpha.8 — 2026-11-18

- Added **Flip Phase** for the sample layer.
- Fixed single-drum SFZ/SF2 instruments falling back to zone one when the
  selected MIDI note was outside their key range. The player now picks the
  nearest key group, preserving round robins and velocity layers.
- Added regression tests for out-of-range round robins and phase inversion.

## 0.9.0-alpha.7 — 2026-11-18

- FLAC support for single samples, WAV folders and SFZ references.
- Recursive sample browser: folders, `..`, and per-folder file lists.
- Zone map editor: per-zone start/end, velocity range, round-robin position and
  length, root note; edits persist to `_drum_map.sfz`.
- FOLDER VEL / FOLDER RR map the current folder as velocity layers or round
  robins.
- SLICE x4 detects four hits and maps them as round robins.
- Audio gate triggers are edge-detected; Transient/Always no longer retrigger
  every sample.
- MIDI ghost velocity no longer overwrites the Ghost amount knob; it scales the
  ghost window separately.

## 0.9.0-alpha.6 — 2026-11-18

- Drag and drop: WAV, SFZ, SF2 files and folders are copied into
  `~/.local/share/drum-suite/samples` (or `$XDG_DATA_HOME/drum-suite/samples`).
- SFZ drops copy the referenced samples with their relative paths; TCI-style
  `instrument.sfz` packs are renamed from their folder.
- Duplicate file names get a numeric suffix instead of overwriting.
- The sample browser refreshes and the dropped instrument loads immediately.
- Added drop tests for SFZ packs, WAVs, folders and name collisions.

## 0.9.0-alpha.5 — 2026-11-18

- Sample page now loads multisample instruments: WAV, SFZ, SF2/SF3 and whole
  WAV folders.
- 32-voice player with key/velocity ranges, round robins, choke groups,
  stereo samples, loop points and per-zone tune/pan/volume.
- **LOAD ALL WAVS** builds a velocity-layered instrument from the sample
  folder; `V01`/`RR1` filename tags are honoured, otherwise files are sorted by
  peak.
- **MIDI Note** selects the trigger note, defaulting to the drum tab's GM note.
  MIDI note-on filtering now uses that note; gate/transient triggers use it for
  zone selection.
- New standalone `tools/tci2sfz` converter: Slate Trigger TCI → SFZ + WAV with
  velocity layers and round robins, using the MIT clean-room decoder.
- Added instrument loader tests (SFZ, SF2, WAV folder, velocity selection) and
  a synthetic TCI converter test.

## 0.9.0-alpha.1 — public alpha — 2026-11-17

- Added a stereo-linked transient shaper before the compressor on the COMP
  page: bipolar Attack and Sustain, sensitivity and bypass.
- Per-drum transient defaults are included in the RECOMMENDED guide.
- New transient attack/sustain test using a decaying drum hit.
- Regression-tested every Suite plugin's ctest target; all pass after
  regenerating the Drum Suite LV2 metadata.
- Updated Drum Suite guides and screenshots.

## 0.8.0 — 2026-11-17

- Added the RECOMMENDED button and per-page recommended-value bar. Values
  follow a rock/metal drum cheat sheet (Hardcore Music Studio-style): 4:1, 3-6 dB GR, fast/medium attack,
  100-300 ms release and drum-specific HPF/tone ranges.
- Sample path is saved in CLAP state and the new LV2 state interface, and is
  reloaded when the preset/project is recalled.
- MIDI trigger mode; any note-on fires the sample.
- 0–10 ms trigger offset.
- Five full-chain factory presets.
- Sample browser shortened and Sample On moved so the browser no longer covers
  the global Input knob and the info line is unobstructed.
- LV2 UI receives the host sample rate for the EQ curve and latency display.
- State formats are versioned for future parameter additions.
- Fixed compressor ratio/attack/release display in the guide.

## Unreleased

- Complete per-drum recommendations for gate, EQ, compressor, drive, clip,
  limiter and sample controls.
- Added a per-drum guide strip on every page, target markers on knobs, and a
  header RECOMMENDED button to restore the current drum's guide.
- Double-click now resets a knob to the selected drum's guide.

## 0.7.0 — 2026-11-17

- Audit pass over every module with a real snare loop.
- Fixed compressor gain staging: Comp Suite model output trims are now applied;
  factory profiles sit within about 2 dB of the input level.
- Compressor primary control is labelled Input / Peak Red / Threshold per model.
- Power now bypasses the whole chain, not only the gate.
- True Peak actually switches 4x detection off; sample-peak mode is distinct.
- Sample trigger modes fixed: Gate, Transient (independent onset detector) and
  Always (either source).
- Added Sample Sensitivity, voice-count badge, trigger LED and start marker.
- Reflowed the Sample page: Sample On moved to the top, four voice controls in
  one row, sensitivity/fade/trigger below, reverse/choke as switches, and a
  taller file browser. The waveform info line is no longer covered by a button.
- Added suggested-range arcs on continuous knobs, matching Vocal Suite.
- Drive bypass no longer leaves a residual auto-gain ramp.
- Added full-chain 44.1/96 kHz and power-bypass tests.

## 0.6.0 — 2026-11-17

- LIMIT page: true-peak lookahead limiter with ceiling, release, lookahead and
  mix.
- 4× oversampled true-peak detection; sample-peak mode when True Peak is off.
- Fixed 141-sample limiter latency (2 ms lookahead + half-band filter); the
  full chain reports 282 samples at 48 kHz.
- Gain-reduction history and GR indicator.
- Page layouts inset so nothing collides with the input/output meters.
- Removed the overlapping OUT label on the drive transfer graph.
- Tests: limiter ceiling, GR, true-peak mode, dry path and chain latency.

## 0.5.0 — 2026-11-17

- CLIP page with Soft, Hard and Diode shapes.
- Drive, Ceiling, Mix, Auto Gain and a 250 ms clip LED.
- 1x / 2x / 4x oversampling with a fixed 45-sample clipper latency in every
  mode.
- Soft and diode shapes use ADAA; hard clip is an exact clamp.
- Per-profile clip defaults.
- Tests: ceiling enforcement, clip LED, shape safety, mix bypass, oversampling
  and reported latency.

## 0.4.0 — 2026-11-17

- DRIVE page with five Patina models: Valve, Console, Bus, Tape and
  Transformer.
- Drive, Character, Tone, Mix and auto gain, plus a transfer-curve display.
- Per-profile drive model and defaults.
- Tests: all five drive models, mix bypass and auto-gain level recovery.

## 0.3.0 — 2026-11-17

- COMP page with 76, 2A and VCA models reused from Comp Suite.
- Threshold, Ratio, Attack, Release, Makeup, Mix and sidechain HPF.
- 2A hides attack/release and turns the ratio control into the Limit switch.
- Gain-reduction history and current GR readout.
- Per-profile compressor model and defaults.
- Global bypass now skips sample, EQ and compressor as well as the gate.
- Presets now apply their drum profile's compressor defaults as well as gate
  defaults.
- LV2 TTL uses valid unit URIs (dB, Hz, percent).
- Tests: all three compressor models, GR reporting, mix bypass and makeup.

## 0.2.0 — 2026-11-17

- Sample page: WAV folder browser, waveform, 4-voice one-shot player.
- Sample trigger from the Bleed Out gate, plus Transient and Always modes.
- Level/Direct balance, pitch, start, reverse, choke and fade.
- EQ page: low shelf, low-mid/high-mid peaks, high shelf, HPF and LPF.
- EQ curve drawn from the same biquad coefficients as the audio path.
- Bypass keeps an exact delayed dry path when the EQ is flat.
- C++20 toolchain (atomic shared_ptr for the sample buffer).
- Tests: sample player, gate trigger, choke/pitch, EQ response and sample
  loading.

## 0.1.0 — 2026-11-17

- First Drum Suite scaffold: CLAP + LV2, 1040×720 panel.
- Seven page tabs: BLEED OUT, SAMPLE, EQ, COMP, DRIVE, CLIP, LIMIT.
- Eight drum profiles: Kick, Snare, Tom, Hat, Ride, Room, OH, Bus.
- Working BLEED OUT page: Threshold, DeBleed, Ghost, ghost icon, scope.
- BLEED OUT DSP reused from the standalone Bleed Out 0.1.0.
- Placeholder pages for the remaining six modules.
- Tests: DSP, panel, layout, geometry and TTL.

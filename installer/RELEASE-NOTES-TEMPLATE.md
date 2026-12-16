# PhlyAudio v1.0.0 — first public release

23 free, open-source audio plug-ins for Windows (VST3, x64).

## What's in it

**Mixing:** Gain · Width · Filter · EQ3 · EQ8 · Comp · Limit · Gate ·
Transient · DeEsser · Meter
**Colour:** Drive · Tape · Crush
**Time/space:** Delay · Verb · Convolve · Chorus · Phaser · Flanger · Pitch
**Big ones:** **PhlyNest** (multiband rack with modulation) ·
**PhlySynth** (8-voice analog synth with arp, step sequencer and an FX chain)

Every plug-in has factory presets, a preset browser, and an idea generator
(**RND / VARY**) — right-click any knob to exclude it from randomisation.

## Install

Run `PhlyAudio-1.0.0-Windows.exe`. It installs the VST3s to
`C:\Program Files\Common Files\VST3` (where every host looks), optionally
the standalone apps, and optionally creates `Documents\PhlyAudio\Presets`
for your own presets. Rescan plug-ins in your DAW afterwards.

Prefer manual install? Copy the `.vst3` folders from the `VST3` zip into
`C:\Program Files\Common Files\VST3`.

## "Unknown publisher" warning

The installer is **not code-signed**, so Windows SmartScreen shows a
warning. That is a reputation notice, not a virus detection. To verify for
yourself:

- VirusTotal scan: <!-- paste link -->
- SHA-256: `<!-- paste hash from make-installer.ps1 -->`
- The full source is here (AGPLv3) — you can build it yourself.

## Known limits

- Windows x64 only. No macOS build.
- VST3 only — no VST2, AU or CLAP.
- Tested in Ableton Live; other hosts should work (all plug-ins pass
  pluginval at strictness 5) but are less tested.

## License

AGPLv3. You can use the plug-ins for anything, including commercial music.
If you distribute modified builds, you must share the source.

---

*Feedback welcome — especially: what's missing, and what feels wrong?*

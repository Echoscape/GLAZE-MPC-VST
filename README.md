# Glaze

**One-knob finishing effects (6 engines × 12 modes, 4 macros) for Akai MPC standalone. It loads UJAM Finisher presets.**

![Glaze](images/main-neo.png)

## Download

### Glaze 1.0.0: one zip per platform

| File | For |
|---|---|
| [Glaze-1.0.0-MPC-Gen1.zip](releases/Glaze-1.0.0-MPC-Gen1.zip) | MPC standalone, 32-bit models (Live, Live II, One, X, Key 61, Force) |
| [Glaze-1.0.0-MPC-Gen2.zip](releases/Glaze-1.0.0-MPC-Gen2.zip) | MPC standalone, 64-bit models (Live 3, One gen2 and newer) |
| [Glaze-1.0.0-Windows-VST3.zip](releases/Glaze-1.0.0-Windows-VST3.zip) | Windows 64-bit DAWs, VST3 |
| [Glaze-1.0.0-Windows-CLAP.zip](releases/Glaze-1.0.0-Windows-CLAP.zip) | Windows 64-bit DAWs, CLAP |

Each zip has an INSTALL.txt. Not sure which MPC zip you need? Install from the ECHOSCAPE Plugin Store, which works on every model.
The Windows versions open the plugin's own MPC touch-screen skin in their window (75% to 200% size): drag knobs (Shift for fine moves), double-click to reset, right-click a stepped control for its list of values.

## Screenshots

**RETRO engine**

![RETRO engine](images/main-retro.png)

**DYNAMO engine**

![DYNAMO engine](images/main-dynamo.png)

**BOOST engine**

![BOOST engine](images/main-boost.png)

**Preset browser**

![Preset browser](images/browse.png)

## Details

One-knob finishing effects for MPC standalone, in the spirit of UJAM's Finisher series, all in one
plugin: **6 engines × 12 modes**, one big **Effect** knob, **4 macro knobs**, and a browser that
loads your **UJAM Finisher `.patch` presets** (NEO, RETRO, DYNAMO, FLUXX, BOOST; MICRO ships no presets).

## Engines

| Engine | Character | Modes |
|---|---|---|
| **NEO** | spread / crush / swirl / shape / polish | Wide Halo, Glass Cloud, Bit Melt, Neon Grit, Spin Cycle, Prism Phase, Laser Sweep, Comb Space, Octave Bloom, Polish, Tape Glow, Freq Drift |
| **RETRO** | vintage filter / drive / age / ambience | Jazz Combo, Found Tape, Phone Line, Fuzz Box, Plate 1974, Echo Chamber, Vibe Pedal, Dawn Chorus, Vinyl Dust, 8-Bit Echo, Tremolo Amp, Wah Pedal |
| **DYNAMO** | tempo-synced rhythmic | Chop 16, Triplet Cuts, Glitch Repeat, Reverse Slices, Step Filter, Pump, Tape Stop, Octave Steps, Dub Echo, Gated Verb, Scratch, Rhythm Pan |
| **FLUXX** | step-sequenced modulation | Lab Sequence, Pitch Lattice, Ring Lab, SID Chirp, Growl Seq, Rotor Seq, Echo Matrix, Formant Talk, Gate Lattice, Theremin, Particle Arp, Mutation |
| **BOOST** | transitions: the big knob *is* the sweep | Riser Verb, Filter Rise, Pitch Rise, Noise Rise, Delay Build, Spin Up, Downsweep, Impact Bomb, Tape Stop Down, Washout, Gate Rush, Crush Down |
| **MICRO** | subtle finishing | Air, Body, Glue, Wide, Warm, Room, Slap, Shine, Thump, Mono Bass, Tilt, Grit |

Every mode is transparent with Effect at 0 and grows as you turn it up. The four macros change per
mode (their names show under the knobs). **Flip** reverses the direction of sweeps (risers become
falls, filters close instead of open). Level is matched automatically, so modes stay near your input level.
Rhythmic modes follow the MPC tempo and song position.

## Loading UJAM presets

Copy the Finisher folders (`FIN-NEO`, `FIN-RETRO`, `FIN-DYNAMO`, `FIN-FLUXX`, `FIN-BOOST`, each with its
`Presets` folder) to **one** of these places on your MPC drive:

1. `<drive>/UJAM/`  (simplest)
2. `<drive>/VST Sound Banks/UJAM/`  (same layout as your computer)
3. `<plugin folder>/Content/UJAM/`

Only the `.patch` files are needed (not the engine files). Then, on the **PRESETS** tab, pick a Bank and
turn Folder / Preset. Each preset sets Engine, Mode, Effect, the 4 macros, Input, Output and Flip.

**How the presets are translated:** a preset stores its settings plus the *name* of a mode that lives
inside UJAM's encrypted engine. Glaze doesn't have (and doesn't touch) those engines. It reads the
settings and matches the mode name, plus the preset's folder, to the closest Glaze mode by keyword
(for example "Clouds" → Glass Cloud, "Auto Acid" → Step Filter, "SiD vs. PoKEY" → SID Chirp).
Presets come out with the same intent, but they won't sound identical to the originals. The
loaded preset shows its original mode name in brackets.

## Pages

| Tab | Contents | Q-Links (columns, top to bottom) |
|---|---|---|
| **GLAZE** | engine selector, big Effect knob, 12-mode grid, 4 macros, Input / Output / Mix, Flip, preset browser | Effect, Mode, Engine, Flip · Macro 1–4 · Input, Output, Mix · Bank, Folder, Preset |
| **PRESETS** | bank buttons, big Folder / Preset browser, loaded preset + mode, macros, Effect, Flip | Bank, Folder, Preset, Effect · Macro 1–4 · Input, Output, Mix, Flip · Engine, Mode |

**MPC Sample Knob FX:** knobs = Effect, Macro 1, Macro 2; SHIFT + knobs = Mode, Engine, Macro 3.

## Parameters

Output, Engine, Mode, Effect, Macro 1–4, Input, Mix, Flip, Bank, Folder, Preset, plus six read-only
display parameters (loaded preset, mode name, macro names) that are not automatable.

## CPU

About 0.5–1 % of a desktop core. Expect a few percent to ~10 % of one MPC core depending on the
mode (reverb + pitch modes cost most).

## Caveats

- Mode and macro names on screen use read-only parameters the plugin updates. If a name ever looks
  stale on hardware, touching any knob refreshes it.
- HaloDisplay rings and the 12-button mode grid use widgets the SDK marks "less tested" on hardware.
- Preset translation is approximate by design (see above).

## Support ECHOSCAPE

If you enjoy this, you can support ECHOSCAPE and find more music and plugins here:

- **Bandcamp:** [thumper1.bandcamp.com](https://thumper1.bandcamp.com/)
- **Ko-fi:** [ko-fi.com/jamiestarrmusic](https://ko-fi.com/jamiestarrmusic)

## Licence

Code MIT. Artwork generated by `tools/make_skin.py` (original). UJAM, Finisher and the product names
are UJAM's trademarks. Glaze is not affiliated with UJAM and contains none of UJAM's code or audio.
It only reads preset files you own.

## Requirements

- MPC OS 3.10.1 or newer.
- On the MPC, go to **Preferences → Enhancements (Beta)** and turn on **Enable Enhancements** and
  **External Plugin Support**.
- On the **MPC Sample**, it runs as a Knob FX: firmware v1.4.0+, then **MIDI Config → Dev
  Enhancements (Beta) → Custom Plug-In Support**.

## Building from source

These are plugins for Akai's MPC plugin builder SDK.

1. Copy this repository's contents into `plugins/Glaze/` inside the SDK.
2. Build with `python3 tools/build.py "plugins/Glaze"`.
3. Package with `python3 tools/package.py "plugins/Glaze"`.

The skin is generated by `tools/make_skin.py`, and `tools/preview.py` renders the mock-ups in
`images/`.

## About

Made by **ECHOSCAPE**: [thumpermusic.us](https://www.thumpermusic.us/)

UJAM and Finisher are trademarks of UJAM Music Technology GmbH, and Akai and MPC are trademarks of inMusic Brands. Glaze is an independent project that reads Finisher preset files you already own. It isn't affiliated with or endorsed by either company, and it contains none of their code or content.

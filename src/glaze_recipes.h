// glaze_recipes.h - the 72 modes of Glaze: 6 engines x 12 recipes.
//
// SPDX-License-Identifier: MIT
//
// A recipe is a list of assignments to the internal targets of glaze_dsp.h:
//
//     target = base + e * Effect^curve + m * Macro[mac]        (then clamped to 0..1)
//
// Effect (the big knob) is 0..1 and every recipe is (nearly) transparent at 0.
// Macro 1..4 are 0..1. Each recipe names its macros (shown under the four small knobs).
// `keywords` are used to match mode names found in third-party preset files to the
// closest recipe (see glaze_presets.h). Names are original to Glaze.

#ifndef GLAZE_RECIPES_H
#define GLAZE_RECIPES_H

#include "glaze_dsp.h"

namespace glaze {

struct Assign { int t; float base, e; int mac; float m; float curve; };
struct Recipe
{
    const char* name;
    const char* macro[4];
    const char* keywords;
    uint32_t seed;
    Assign a[14];
};

#define A(t, base, e, mac, m) { t, base, e, mac, m, 1.0f }
#define AC(t, base, e, mac, m, c) { t, base, e, mac, m, c }
#define END { -1, 0, 0, -1, 0, 1 }

constexpr int kEngines = 6, kModes = 12;
static const char* const kEngineNames[kEngines] = { "NEO", "RETRO", "DYNAMO", "FLUXX", "BOOST", "MICRO" };

static const Recipe kRecipes[kEngines][kModes] = {
// ================================================================== NEO: spread / crush / swirl / shape / polish
{
 { "Wide Halo", {"Width", "Shine", "Space", "Detune"}, "spread wide huge halo big hair inflat infinity sweet lead widen 10 mile", 11,
   { A(T_WIDTH,0.5f,0.35f,0,0.15f), A(T_MTYPE,0.0f,0,-1,0), A(T_MMIX,0,0.55f,3,0.4f), A(T_MDEPTH,0.2f,0.3f,3,0.4f), A(T_MRATE,0.15f,0,-1,0),
     A(T_AIR,0,0.3f,1,0.5f), A(T_VMIX,0,0.25f,2,0.5f), A(T_VSIZE,0.6f,0,-1,0), A(T_VDEC,0.45f,0,2,0.3f), END } },
 { "Glass Cloud", {"Shimmer", "Tone", "Size", "Echo"}, "cloud cotton candy angel heaven shimmer glass airy dream", 12,
   { A(T_VMIX,0,0.6f,-1,0), A(T_VSIZE,0.4f,0,2,0.6f), A(T_VDEC,0.5f,0.3f,-1,0), A(T_SHIM,0,0.2f,0,0.8f), A(T_VDAMP,0.7f,0,1,-0.6f),
     A(T_DMIX,0,0.15f,3,0.5f), A(T_DTIME,0.6f,0,-1,0), A(T_DFB,0.45f,0,-1,0), A(T_DPP,1,0,-1,0), A(T_WIDTH,0.5f,0.2f,-1,0), END } },
 { "Bit Melt", {"Bits", "Rate", "Filter", "Space"}, "crush bit chip cheap lofi 8bit super lofi pieces coin console beat crusher trippy", 13,
   { AC(T_BITS,0,0.5f,0,0.8f,1.3f), AC(T_SRR,0,0.45f,1,0.5f,1.5f), A(T_CUT,1.0f,-0.35f,2,-0.4f), A(T_WET,0.6f,0.4f,-1,0), A(T_VMIX,0,0,3,0.6f), END } },
 { "Neon Grit", {"Drive", "Tone", "Character", "Low Cut"}, "distroy distortion screamer brutal grit dirty stack amp fuzz scream dirt destroy", 14,
   { AC(T_DRIVE,0,0.85f,0,0.15f,1.2f), A(T_DTYPE,0.0f,0,2,0.99f), A(T_TILT,0.5f,0.05f,1,0.4f), A(T_CUT,1.0f,-0.1f,1,-0.25f), A(T_LOW,0.5f,0,3,-0.4f), A(T_COMP,0,0.3f,-1,0), END } },
 { "Spin Cycle", {"Speed", "Depth", "Drive", "Space"}, "rotary swirl eggbeater jet spin vibrato rotor organ leslie", 15,
   { A(T_MTYPE,0.85f,0,-1,0), A(T_MMIX,0,0.9f,-1,0), A(T_MRATE,0.25f,0.3f,0,0.5f), A(T_MDEPTH,0.3f,0.4f,1,0.3f), A(T_DRIVE,0,0.15f,2,0.4f), A(T_VMIX,0,0.12f,3,0.4f), END } },
 { "Prism Phase", {"Rate", "Feedback", "Echo", "Width"}, "phaser phazor razor jetplane prism", 16,
   { A(T_MTYPE,0.45f,0,-1,0), A(T_MMIX,0,0.9f,-1,0), A(T_MRATE,0.15f,0.15f,0,0.5f), A(T_MDEPTH,0.6f,0.4f,-1,0), A(T_MFB,0.2f,0.3f,1,0.5f),
     A(T_DMIX,0,0.15f,2,0.4f), A(T_DTIME,0.5f,0,-1,0), A(T_DFB,0.4f,0,-1,0), A(T_WIDTH,0.5f,0.1f,3,0.3f), END } },
 { "Laser Sweep", {"Rate", "Reso", "Range", "Drive"}, "filter sweep x-filter multimode dual peak wah synth wah gator laser", 17,
   { A(T_FTYPE,0.3f,0,-1,0), A(T_CUT,0.55f,0,-1,0), A(T_FMOD,0,0.7f,2,0.3f), A(T_FSHAPE,0.0f,0,-1,0), A(T_FRATE,0.4f,0,0,0.5f),
     A(T_RES,0.3f,0.3f,1,0.4f), A(T_DRIVE,0,0.1f,3,0.5f), AC(T_WET,0,1.0f,-1,0,0.5f), END } },
 { "Comb Space", {"Tune", "Feedback", "Space", "Motion"}, "comb flange flanger space station metal ring boot submarine", 18,
   { A(T_MTYPE,0.25f,0,-1,0), A(T_MMIX,0,0.85f,-1,0), A(T_MDEPTH,0.1f,0.2f,0,0.6f), A(T_MFB,0.3f,0.4f,1,0.3f), A(T_MRATE,0.05f,0,3,0.4f),
     A(T_VMIX,0,0.25f,2,0.5f), A(T_VDEC,0.6f,0,-1,0), END } },
 { "Octave Bloom", {"Interval", "Blend", "Space", "Tone"}, "octave sub additive grain interval harmon fifth pitch freq shift frequency", 19,
   { A(T_PMIX,0,0.55f,1,0.4f), A(T_PITCH,0.25f,0,0,0.5f), A(T_VMIX,0,0.25f,2,0.5f), A(T_VSIZE,0.6f,0,-1,0), A(T_TILT,0.5f,0,3,0.4f), END } },
 { "Polish", {"Punch", "Air", "Low", "Width"}, "finisher boost omni bus drums beats bass guitar vocals phatur fat polish hot", 20,
   { A(T_COMP,0,0.6f,0,0.3f), A(T_AIR,0,0.4f,1,0.5f), A(T_LOW,0.5f,0.08f,2,0.3f), A(T_DRIVE,0,0.2f,-1,0), A(T_WIDTH,0.5f,0.1f,3,0.3f), END } },
 { "Tape Glow", {"Wow", "Saturate", "Age", "Hiss"}, "tape overdub warm cushion phonograph vintage", 21,
   { A(T_TAPE,0,0.5f,0,0.5f), A(T_DRIVE,0,0.25f,1,0.4f), A(T_DTYPE,0.3f,0,-1,0), A(T_AGE,0,0.3f,2,0.5f), A(T_NOISE,0,0.1f,3,0.6f), END } },
 { "Freq Drift", {"Detune", "Speed", "Space", "Width"}, "detune drift doubler chorus stereo synth widen micro", 22,
   { A(T_PMIX,0,0.35f,-1,0), A(T_PITCH,0.5f,0.004f,0,0.01f), A(T_MTYPE,0.0f,0,-1,0), A(T_MMIX,0,0.6f,-1,0), A(T_MRATE,0.1f,0,1,0.5f), A(T_MDEPTH,0.4f,0.3f,-1,0),
     A(T_VMIX,0,0.15f,2,0.4f), A(T_WIDTH,0.5f,0.25f,3,0.2f), END } },
},
// ================================================================== RETRO: filter / distortion / age / modulation / ambience
{
 { "Jazz Combo", {"Drive", "Tone", "Spring", "Body"}, "jazz amp combo fender tube organizer hot driven grunge", 31,
   { A(T_DRIVE,0,0.45f,0,0.4f), A(T_DTYPE,0.3f,0,-1,0), A(T_CUT,1.0f,-0.2f,1,-0.3f), A(T_VMIX,0,0.2f,2,0.5f), A(T_VSIZE,0.2f,0,-1,0), A(T_VDEC,0.35f,0,-1,0), A(T_LOW,0.5f,0.05f,3,0.3f), END } },
 { "Found Tape", {"Wow", "Age", "Hiss", "Drive"}, "found footage cassette tape nostalgia retrofy memory ghost", 32,
   { A(T_TAPE,0,0.7f,0,0.3f), A(T_AGE,0,0.5f,1,0.4f), A(T_NOISE,0,0.2f,2,0.6f), A(T_DRIVE,0,0.2f,3,0.4f), A(T_DTYPE,0.3f,0,-1,0), END } },
 { "Phone Line", {"Band", "Crush", "Drive", "Static"}, "phone telephone radio speaker on the phone cut highs mono sm58", 33,
   { A(T_FTYPE,0.3f,0,-1,0), A(T_CUT,0.62f,0,0,0.25f), A(T_RES,0.2f,0,-1,0), A(T_BITS,0,0.2f,1,0.75f), A(T_DRIVE,0,0.3f,2,0.4f), A(T_WET,0,1.0f,-1,0), A(T_NOISE,0,0,3,1.0f), END } },
 { "Fuzz Box", {"Fuzz", "Tone", "Gate", "Level"}, "fuzz sizzle fisheye heartbreak bushes distortion", 34,
   { AC(T_DRIVE,0,0.9f,0,0.1f,0.8f), A(T_DTYPE,0.6f,0,-1,0), A(T_CUT,1.0f,-0.25f,1,-0.3f), A(T_COMP,0,0.2f,-1,0), A(T_NGATE,0,0,2,1.0f), A(T_LOW,0.5f,0,3,0.2f), END } },
 { "Plate 1974", {"Decay", "Tone", "Predelay", "Width"}, "plate reverb dark plate mortgage highschool romantics room ambience", 35,
   { A(T_VMIX,0,0.55f,-1,0), A(T_VSIZE,0.45f,0,2,0.3f), A(T_VDEC,0.3f,0.2f,0,0.5f), A(T_VDAMP,0.6f,0,1,-0.5f), A(T_WIDTH,0.5f,0.1f,3,0.3f), END } },
 { "Echo Chamber", {"Time", "Repeats", "Wobble", "Room"}, "echo tape echo used delay slapback chamber bay", 36,
   { A(T_DMIX,0,0.5f,-1,0), A(T_DTIME,0.45f,0,0,0.3f), A(T_DFB,0.2f,0.3f,1,0.4f), A(T_DTONE,0.35f,0,-1,0), A(T_TAPE,0,0.2f,2,0.6f), A(T_VMIX,0,0.15f,3,0.4f), END } },
 { "Vibe Pedal", {"Speed", "Depth", "Feedback", "Mix"}, "phaser vibe legalize phaser dizzy moving vowels underwater", 37,
   { A(T_MTYPE,0.45f,0,-1,0), A(T_MMIX,0,0.7f,3,0.3f), A(T_MRATE,0.1f,0.1f,0,0.5f), A(T_MDEPTH,0.5f,0.3f,1,0.2f), A(T_MFB,0.2f,0,2,0.6f), END } },
 { "Dawn Chorus", {"Speed", "Depth", "Tone", "Width"}, "chorus legend dawn good vibes dolby wing chair beach", 38,
   { A(T_MTYPE,0.0f,0,-1,0), A(T_MMIX,0,0.8f,-1,0), A(T_MRATE,0.12f,0,0,0.4f), A(T_MDEPTH,0.3f,0.3f,1,0.3f), A(T_TILT,0.5f,0,2,0.3f), A(T_WIDTH,0.5f,0.2f,3,0.2f), END } },
 { "Vinyl Dust", {"Crackle", "Wow", "Tone", "Hiss"}, "vinyl record old record dust crackle fizzy bubble", 39,
   { A(T_AGE,0,0.7f,0,0.3f), A(T_TAPE,0,0.25f,1,0.4f), A(T_CUT,1.0f,-0.15f,2,-0.3f), A(T_NOISE,0,0.15f,3,0.5f), END } },
 { "8-Bit Echo", {"Bits", "Time", "Repeats", "Rate"}, "few bits delay gameboy bit sampler worlds first malvern", 40,
   { A(T_BITS,0,0.45f,0,0.55f), A(T_SRR,0,0.3f,3,0.5f), A(T_DMIX,0,0.45f,-1,0), A(T_DTIME,0.5f,0,1,0.3f), A(T_DFB,0.3f,0.2f,2,0.4f), END } },
 { "Tremolo Amp", {"Speed", "Depth", "Drive", "Spring"}, "tremolo trem amp wurly litzer wur two grand surf", 41,
   { A(T_GATE,0,0.7f,1,0.3f), A(T_GPAT,0,0,-1,0), A(T_GRATE,0.55f,0,0,0.3f), A(T_DRIVE,0,0.25f,2,0.4f), A(T_DTYPE,0.3f,0,-1,0), A(T_VMIX,0,0.15f,3,0.4f), END } },
 { "Wah Pedal", {"Sweep", "Reso", "Speed", "Drive"}, "wah talkbox talk box stevland scanning resonate magic eye", 42,
   { A(T_FTYPE,0.3f,0,-1,0), A(T_CUT,0.4f,0.3f,0,0.3f), A(T_RES,0.5f,0.2f,1,0.3f), A(T_FMOD,0,0.6f,-1,0), A(T_FSHAPE,0.9f,0,2,-0.9f), A(T_FRATE,0.5f,0,2,0.3f), A(T_DRIVE,0,0.1f,3,0.4f), END } },
},
// ================================================================== DYNAMO: rhythmic, tempo-synced
{
 { "Chop 16", {"Pattern", "Rate", "Smooth", "Space"}, "chop cut mutes 16ths 16 vs 32 friendly 32nds hihat cautious mild chops", 51,
   { A(T_GATE,0,1.0f,-1,0), A(T_GPAT,0.3f,0,0,0.7f), A(T_GRATE,0.66f,0,1,0.25f), A(T_VMIX,0,0.15f,3,0.4f), A(T_GSM,0,0,2,1.0f), END } },
 { "Triplet Cuts", {"Pattern", "Rate", "Filter", "Space"}, "triplet three over four triplediddle triplet vibe", 52,
   { A(T_GATE,0,1.0f,-1,0), A(T_GPAT,0.1f,0,0,0.8f), A(T_GRATE,0.6f,0,1,0.2f), A(T_CUT,1.0f,0,2,-0.4f), A(T_VMIX,0,0.15f,3,0.4f), END } },
 { "Glitch Repeat", {"Chance", "Reverse", "Filter", "Crush"}, "glitch occasional buffer stutter repeat confuser scatter hyper", 53,
   { A(T_STUT,0,0.9f,0,0.3f), A(T_REV,0,0.1f,1,0.6f), A(T_CUT,1.0f,0,2,-0.4f), A(T_BITS,0,0,3,0.85f), END } },
 { "Reverse Slices", {"Chance", "Space", "Tone", "Echo"}, "reverse reverser reverserize blanket rewind instant", 54,
   { A(T_REV,0,0.8f,0,0.2f), A(T_VMIX,0,0.2f,1,0.5f), A(T_TILT,0.5f,0,2,0.4f), A(T_DMIX,0,0.1f,3,0.4f), A(T_DTIME,0.6f,0,-1,0), A(T_DFB,0.35f,0,-1,0), END } },
 { "Step Filter", {"Steps", "Reso", "Rate", "Drive"}, "step filter stepfilter cutoff acid auto acid funky cutoffer filter groove sweeper", 55,
   { A(T_CUT,0.45f,0,-1,0), A(T_FMOD,0,0.9f,0,0.1f), A(T_FSHAPE,0.75f,0,-1,0), A(T_RES,0.35f,0.3f,1,0.3f), A(T_FRATE,0.66f,0,2,0.2f), A(T_DRIVE,0,0.15f,3,0.5f), A(T_SRATE,0,0,2,1.0f), END } },
 { "Pump", {"Depth", "Shape", "Rate", "Low"}, "pump duck sidechain breathing filterducker pumping", 56,
   { A(T_DUCK,0,0.65f,0,0.35f), A(T_CUT,1.0f,0,1,-0.3f), A(T_LOW,0.5f,0,3,0.3f), A(T_SRATE,0,0,2,1.0f), END } },
 { "Tape Stop", {"Length", "Wobble", "Filter", "Space"}, "tape stop turntable time machine varispeed slowmotion speed", 57,
   { A(T_TSTOP,0,0.7f,0,0.3f), A(T_SCR,0,0,1,0.4f), A(T_CUT,1.0f,0,2,-0.4f), A(T_VMIX,0,0.12f,3,0.4f), END } },
 { "Octave Steps", {"Steps", "Blend", "Rate", "Space"}, "octave octaves almost random jumper ascending majors fifth fifths", 58,
   { A(T_PMIX,0,0.7f,1,0.3f), A(T_PSEQ,0,0.8f,0,0.2f), A(T_PITCH,0.5f,0,-1,0), A(T_VMIX,0,0.15f,3,0.4f), A(T_SRATE,0,0,2,1.0f), END } },
 { "Dub Echo", {"Time", "Feedback", "Tone", "Space"}, "dub echo delay echos funkiest dotted mirage magic delay dichotomy indecisive", 59,
   { A(T_DMIX,0,0.55f,-1,0), A(T_DTIME,0.45f,0,0,0.3f), A(T_DFB,0.3f,0.35f,1,0.3f), A(T_DTONE,0.3f,0,2,0.5f), A(T_DPP,1,0,-1,0), A(T_VMIX,0,0.1f,3,0.4f), END } },
 { "Gated Verb", {"Pattern", "Size", "Rate", "Tone"}, "gate reverb gatereverb space spaces sequenced spaces stepped reverb bouncing", 60,
   { A(T_VMIX,0,0.6f,-1,0), A(T_VSIZE,0.5f,0,1,0.4f), A(T_VDEC,0.7f,0,-1,0), A(T_GATE,0,0.8f,-1,0), A(T_GPAT,0.4f,0,0,0.5f), A(T_GRATE,0.6f,0,2,0.2f), A(T_TILT,0.5f,0,3,0.4f), END } },
 { "Scratch", {"Amount", "Rate", "Filter", "Crush"}, "scratch scratcher scratches breathing turntable dj", 61,
   { A(T_SCR,0,0.8f,0,0.2f), A(T_CUT,1.0f,0,2,-0.3f), A(T_BITS,0,0,3,0.85f), A(T_SRATE,0,0,1,1.0f), END } },
 { "Rhythm Pan", {"Depth", "Rate", "Gate", "Width"}, "autopan pan panner pitched autopanner omnidirectional stereo ghost", 62,
   { A(T_PAN,0,0.9f,0,0.1f), A(T_GRATE,0.5f,0,1,0.3f), A(T_GATE,0,0,2,0.6f), A(T_WIDTH,0.5f,0.1f,3,0.3f), END } },
},
// ================================================================== FLUXX: sequenced modulation, sci-fi lab
{
 { "Lab Sequence", {"Steps", "Reso", "Rate", "Echo"}, "sequence sequencer sequalizer modulation lab assembly line arpeggionics", 71,
   { A(T_CUT,0.5f,0,-1,0), A(T_FMOD,0,0.8f,0,0.2f), A(T_FSHAPE,0.75f,0,-1,0), A(T_FRATE,0.66f,0,2,0.2f), A(T_RES,0.4f,0.2f,1,0.3f), A(T_DMIX,0,0.2f,3,0.5f), A(T_DTIME,0.55f,0,-1,0), A(T_DFB,0.4f,0,-1,0), A(T_SRATE,0,0,2,1.0f), END } },
 { "Pitch Lattice", {"Steps", "Blend", "Rate", "Space"}, "pitch arp arpeggio interval chord stimulant life crystals", 72,
   { A(T_PMIX,0,0.6f,1,0.3f), A(T_PSEQ,0,0.9f,0,0.1f), A(T_VMIX,0,0.2f,3,0.4f), A(T_DMIX,0,0.1f,-1,0), A(T_DTIME,0.6f,0,2,0.2f), END } },
 { "Ring Lab", {"Freq", "Steps", "Tone", "Space"}, "ring modulator rectifier tesla alien technology signals improbability", 73,
   { A(T_RING,0,0.8f,-1,0), A(T_RFREQ,0.25f,0.2f,0,0.5f), A(T_PSEQ,0,0,1,1.0f), A(T_TILT,0.5f,0,2,0.4f), A(T_VMIX,0,0.15f,3,0.5f), END } },
 { "SID Chirp", {"Bits", "Steps", "Rate", "Echo"}, "sid pokey atari 4bit chip blips chitz 8bit game", 74,
   { A(T_BITS,0,0.35f,0,0.8f), A(T_SRR,0.1f,0.3f,-1,0), A(T_PMIX,0,0.4f,-1,0), A(T_PSEQ,0,0.6f,1,0.4f), A(T_FRATE,0.66f,0,2,0.2f), A(T_DMIX,0,0.15f,3,0.5f), A(T_DTIME,0.6f,0,-1,0), A(T_SRATE,0,0,2,1.0f), END } },
 { "Growl Seq", {"Growl", "Drive", "Rate", "Reso"}, "growl growler abyssal creature evil dark matter", 75,
   { A(T_FTYPE,0.3f,0,-1,0), A(T_CUT,0.35f,0.2f,0,0.3f), A(T_FMOD,0,0.6f,-1,0), A(T_FSHAPE,0.75f,0,-1,0), A(T_FRATE,0.6f,0,2,0.2f), A(T_DRIVE,0.1f,0.5f,1,0.4f), A(T_RES,0.5f,0,3,0.4f), A(T_SRATE,0,0,2,1.0f), END } },
 { "Rotor Seq", {"Speed", "Depth", "Steps", "Drive"}, "rotation rotary heavy rotation hydraulix regenerator", 76,
   { A(T_MTYPE,0.85f,0,-1,0), A(T_MMIX,0,0.85f,-1,0), A(T_MRATE,0.2f,0.3f,0,0.5f), A(T_MDEPTH,0.3f,0.3f,1,0.3f), A(T_GATE,0,0,2,0.5f), A(T_GPAT,0.6f,0,-1,0), A(T_DRIVE,0,0.1f,3,0.5f), END } },
 { "Echo Matrix", {"Time", "Feedback", "Steps", "Tone"}, "echo echo ville delay contrast echos multiverse", 77,
   { A(T_DMIX,0,0.55f,-1,0), A(T_DTIME,0.55f,0,0,0.3f), A(T_DFB,0.35f,0.3f,1,0.3f), A(T_DPP,1,0,-1,0), A(T_GATE,0,0,2,0.6f), A(T_GPAT,0.25f,0,-1,0), A(T_DTONE,0.4f,0,3,0.5f), END } },
 { "Formant Talk", {"Vowel", "Steps", "Rate", "Drive"}, "formant talking vowel voice speech talk box", 78,
   { A(T_FORM,0,0.85f,-1,0), A(T_FVOW,0.2f,0,0,0.8f), A(T_PSEQ,0,0,1,1.0f), A(T_DRIVE,0,0.15f,3,0.5f), A(T_SRATE,0,0,2,1.0f), A(T_FMOVE,1.0f,0,-1,0), END } },
 { "Gate Lattice", {"Pattern", "Filter", "Rate", "Space"}, "gate incision fragmentator corrupted data impurity chop", 79,
   { A(T_GATE,0,0.95f,-1,0), A(T_GPAT,0.5f,0,0,0.5f), A(T_CUT,0.8f,0,1,-0.4f), A(T_FMOD,0,0.4f,-1,0), A(T_FSHAPE,0.6f,0,-1,0), A(T_GRATE,0.66f,0,2,0.2f), A(T_VMIX,0,0.15f,3,0.4f), END } },
 { "Theremin", {"Depth", "Speed", "Pitch", "Space"}, "theremin automatic spooky ghost polterguised cosmic whistles", 80,
   { A(T_MTYPE,0.65f,0,-1,0), A(T_MMIX,0,0.9f,-1,0), A(T_MDEPTH,0.3f,0.4f,0,0.3f), A(T_MRATE,0.3f,0,1,0.4f), A(T_PMIX,0,0,2,0.6f), A(T_PITCH,0.5f,0,2,0.25f), A(T_VMIX,0,0.3f,3,0.5f), END } },
 { "Particle Arp", {"Steps", "Shimmer", "Rate", "Size"}, "particles stardust floating dimension gravitational waves kepler expanding universe big view", 81,
   { A(T_PMIX,0,0.5f,-1,0), A(T_PSEQ,0,0.8f,0,0.2f), A(T_VMIX,0,0.4f,-1,0), A(T_SHIM,0,0.2f,1,0.6f), A(T_VSIZE,0.5f,0,3,0.5f), A(T_DMIX,0,0.15f,-1,0), A(T_DTIME,0.6f,0,2,0.2f), END } },
 { "Mutation", {"Chaos", "Rate", "Crush", "Space"}, "mutation random stereo mutation polite mutation mad scientist schroedinger instability", 82,
   { A(T_CUT,0.6f,0,-1,0), A(T_FMOD,0,0.7f,0,0.3f), A(T_FSHAPE,0.6f,0,-1,0), A(T_FRATE,0.6f,0,1,0.3f), A(T_STUT,0,0.3f,0,0.3f), A(T_BITS,0,0,2,1.0f), A(T_VMIX,0,0.15f,3,0.4f), END } },
},
// ================================================================== BOOST: transitions (the big knob is the sweep)
{
 { "Riser Verb", {"Size", "Rise", "Shimmer", "Tone"}, "riser rise filter verb reverb verb swell looped verb airy reverb snippet", 91,
   { AC(T_VMIX,0,0.8f,-1,0,1.4f), A(T_VSIZE,0.4f,0.3f,0,0.3f), A(T_VDEC,0.5f,0.4f,-1,0), A(T_CUT,1.0f,0,-1,0), A(T_FTYPE,0.7f,0,-1,0), AC(T_CUT,0.0f,0.7f,1,0.2f,2.0f),
     A(T_SHIM,0,0.1f,2,0.9f), A(T_TILT,0.5f,0.15f,3,0.3f), END } },
 { "Filter Rise", {"Reso", "Range", "Drive", "Space"}, "filter tumble undecided powerplant whats next higher one floor", 92,
   { A(T_FTYPE,0.0f,0,-1,0), AC(T_CUT,0.15f,0.85f,1,0.1f,1.2f), A(T_RES,0.3f,0.4f,0,0.3f), A(T_DRIVE,0,0.3f,2,0.5f), A(T_VMIX,0,0.3f,3,0.5f), END } },
 { "Pitch Rise", {"Range", "Blend", "Space", "Echo"}, "pitch higher up slide blackhole speed ramp time riser takeoff rocket", 93,
   { A(T_PMIX,0,0.9f,1,0.1f), AC(T_PITCH,0.5f,0.25f,0,0.25f,1.6f), A(T_VMIX,0,0.4f,2,0.4f), A(T_DMIX,0,0.2f,3,0.5f), A(T_DTIME,0.65f,0,-1,0), A(T_DFB,0.4f,0,-1,0), END } },
 { "Noise Rise", {"Noise", "Sweep", "Space", "Filter"}, "noise classic noise rise jet cruise helicopter disappearance suction", 94,
   { AC(T_RISER,0,0.7f,0,0.3f,1.5f), AC(T_NOISE,0,0.4f,-1,0,1.5f), A(T_FTYPE,0.7f,0,-1,0), AC(T_CUT,0.0f,0.5f,1,0.4f,1.5f), A(T_VMIX,0,0.4f,2,0.4f), A(T_TILT,0.5f,0,3,0.4f), END } },
 { "Delay Build", {"Feedback", "Speed", "Filter", "Space"}, "delay delays attack of delays buffer delays trip triplets crescendo", 95,
   { AC(T_DMIX,0,0.8f,-1,0,1.2f), A(T_DFB,0.3f,0.6f,0,0.2f), AC(T_DTIME,0.55f,0.3f,1,0.15f,1.5f), A(T_DPP,1,0,-1,0), A(T_DTONE,0.6f,0,2,-0.4f), A(T_VMIX,0,0.3f,3,0.5f), END } },
 { "Spin Up", {"Speed", "Depth", "Drive", "Space"}, "rotary speed down hammond glide phasing siphon lfo hurryup speeding lfos", 96,
   { A(T_MTYPE,0.85f,0,-1,0), A(T_MMIX,0,0.9f,-1,0), AC(T_MRATE,0.1f,0.85f,0,0.05f,1.3f), A(T_MDEPTH,0.3f,0.4f,1,0.3f), A(T_DRIVE,0,0.2f,2,0.4f), A(T_VMIX,0,0.3f,3,0.4f), END } },
 { "Downsweep", {"Depth", "Drop", "Space", "Reso"}, "down downsweep drop sub drops grumble down soft sweep wobble away fall", 97,
   { AC(T_CUT,1.0f,-0.85f,1,-0.1f,0.8f), A(T_RES,0.2f,0.2f,3,0.4f), A(T_PMIX,0,0.6f,0,0.3f), AC(T_PITCH,0.5f,-0.25f,0,0,1.5f), A(T_VMIX,0,0.3f,2,0.5f), END } },
 { "Impact Bomb", {"Size", "Low", "Crush", "Tone"}, "impact bomb reverb bomb hulk smash blitz electro thunder jump scare stun", 98,
   { AC(T_VMIX,0,0.9f,-1,0,0.7f), A(T_VSIZE,0.6f,0.3f,0,0.1f), A(T_VDEC,0.6f,0.3f,-1,0), A(T_LOW,0.5f,0.25f,1,0.2f), A(T_BITS,0,0.15f,2,1.0f), A(T_CUT,1.0f,-0.3f,3,-0.3f), END } },
 { "Tape Stop Down", {"Length", "Wobble", "Filter", "Space"}, "tape start tape stop power down vinyl break stop & start time freeze", 99,
   { AC(T_TSTOP,0,0.6f,0,0.6f,0.8f), A(T_WET,0,5.0f,-1,0), A(T_SCR,0,0,1,0.4f), A(T_CUT,1.0f,-0.3f,2,-0.3f), A(T_VMIX,0,0.2f,3,0.5f), END } },
 { "Washout", {"Size", "Echo", "Shimmer", "Tone"}, "washout washy wash echo chamber fluffy cloud delayed verb unsorted", 100,
   { AC(T_VMIX,0,0.9f,-1,0,1.2f), A(T_VSIZE,0.6f,0.3f,0,0.1f), A(T_VDEC,0.6f,0.35f,-1,0), A(T_DMIX,0,0.4f,1,0.4f), A(T_DFB,0.5f,0.3f,-1,0), A(T_SHIM,0,0.2f,2,0.6f), A(T_TILT,0.5f,0,3,0.4f), AC(T_WET,1.0f,0,-1,0,1), END } },
 { "Gate Rush", {"Pattern", "Start", "Filter", "Space"}, "chop chops chatter arcade glitch out marching gate rush techno tapper", 101,
   { A(T_GATE,0,1.0f,-1,0), A(T_GPAT,0.0f,0,0,0.6f), AC(T_GRATE,0.35f,0.6f,1,0.1f,1.3f), A(T_CUT,1.0f,0,2,-0.4f), A(T_VMIX,0,0.2f,3,0.4f), END } },
 { "Crush Down", {"Bits", "Rate", "Filter", "Space"}, "crush crushed dusty dirt grit groove junkyard rattle grimy", 102,
   { AC(T_BITS,0,0.5f,0,0.7f,1.2f), AC(T_SRR,0,0.7f,1,0.3f,1.4f), A(T_CUT,1.0f,-0.2f,2,-0.3f), A(T_VMIX,0,0.2f,3,0.4f), END } },
},
// ================================================================== MICRO: subtle finishing touches
{
 { "Air", {"Air", "Sparkle", "Width", "Tone"}, "air shine top bright sparkle", 111,
   { A(T_AIR,0,0.8f,0,0.2f), A(T_TILT,0.5f,0.1f,1,0.2f), A(T_WIDTH,0.5f,0.05f,2,0.3f), A(T_DRIVE,0,0,3,0.2f), END } },
 { "Body", {"Low", "Warmth", "Punch", "Tone"}, "body low end warmth bass thick fat", 112,
   { A(T_LOW,0.5f,0.3f,0,0.1f), A(T_DRIVE,0,0.25f,1,0.3f), A(T_DTYPE,0.3f,0,-1,0), A(T_COMP,0,0.2f,2,0.4f), A(T_TILT,0.5f,0,3,0.3f), END } },
 { "Glue", {"Squeeze", "Drive", "Air", "Low"}, "glue compress compressor bus vintage compression ambient compressor", 113,
   { A(T_COMP,0,0.8f,0,0.2f), A(T_DRIVE,0,0.15f,1,0.4f), A(T_AIR,0,0.1f,2,0.4f), A(T_LOW,0.5f,0,3,0.3f), END } },
 { "Wide", {"Width", "Depth", "Mono Lows", "Air"}, "wide stereo width ultrawide spread", 114,
   { A(T_WIDTH,0.5f,0.25f,0,0.3f), A(T_MTYPE,0.0f,0,-1,0), A(T_MMIX,0,0.3f,1,0.3f), A(T_MDEPTH,0.2f,0,-1,0), A(T_AIR,0,0.1f,3,0.4f), A(T_BMONO,0,0,2,1.0f), END } },
 { "Warm", {"Saturate", "Wow", "Age", "Low"}, "warm tape saturation analog wandering analogness", 115,
   { A(T_DRIVE,0,0.4f,0,0.3f), A(T_DTYPE,0.3f,0,-1,0), A(T_TAPE,0,0.15f,1,0.4f), A(T_AGE,0,0.15f,2,0.4f), A(T_LOW,0.5f,0.05f,3,0.2f), END } },
 { "Room", {"Size", "Decay", "Tone", "Width"}, "room small room drum room had room", 116,
   { A(T_VMIX,0,0.35f,-1,0), A(T_VSIZE,0.1f,0,0,0.4f), A(T_VDEC,0.15f,0.1f,1,0.4f), A(T_VDAMP,0.5f,0,2,-0.4f), A(T_WIDTH,0.5f,0,3,0.3f), END } },
 { "Slap", {"Time", "Repeats", "Tone", "Width"}, "slap slapback small delay one dot", 117,
   { A(T_DMIX,0,0.35f,-1,0), A(T_DTIME,0.62f,0,0,0.3f), A(T_DFB,0.05f,0,1,0.5f), A(T_DTONE,0.1f,0,2,0.9f), A(T_DPP,0,0,3,1.0f), END } },
 { "Shine", {"Speed", "Depth", "Air", "Width"}, "chorus shine old chorus mild", 118,
   { A(T_MTYPE,0.0f,0,-1,0), A(T_MMIX,0,0.4f,-1,0), A(T_MRATE,0.1f,0,0,0.3f), A(T_MDEPTH,0.2f,0.1f,1,0.3f), A(T_AIR,0,0.15f,2,0.4f), A(T_WIDTH,0.5f,0.1f,3,0.2f), END } },
 { "Thump", {"Punch", "Low", "Drive", "Tone"}, "thump punch kick transient drums pack a punch", 119,
   { A(T_COMP,0,0.5f,0,0.3f), A(T_LOW,0.5f,0.2f,1,0.2f), A(T_DRIVE,0,0.2f,2,0.4f), A(T_TILT,0.5f,0,3,0.3f), END } },
 { "Mono Bass", {"Focus", "Low", "Drive", "Air"}, "mono bass center focus", 120,
   { A(T_WIDTH,0.5f,-0.35f,0,-0.15f), A(T_LOW,0.5f,0.15f,1,0.2f), A(T_DRIVE,0,0.15f,2,0.4f), A(T_AIR,0,0,3,0.4f), END } },
 { "Tilt", {"Tilt", "Low", "Air", "Drive"}, "tilt tone eq brighter darker", 121,
   { A(T_TILT,0.5f,0.3f,0,-0.6f), A(T_LOW,0.5f,0,1,0.3f), A(T_AIR,0,0,2,0.5f), A(T_DRIVE,0,0,3,0.4f), END } },
 { "Grit", {"Bits", "Rate", "Drive", "Tone"}, "grit lofi a little lofi crunch", 122,
   { A(T_BITS,0,0.25f,0,0.85f), A(T_SRR,0,0.15f,1,0.3f), A(T_DRIVE,0,0.2f,2,0.4f), A(T_TILT,0.5f,0,3,0.3f), END } },
},
};

// The modes above whose 1.0 version had a control that did nothing (or next to nothing). Projects saved by 1.0 keep using
// these until another mode or preset is picked, so they sound the same as they did.
struct Classic { int engine, mode; Assign a[14]; };
static const Classic kClassic[] = {
 { 0, 2, { AC(T_BITS,0,0.75f,0,0.25f,1.3f), AC(T_SRR,0,0.45f,1,0.5f,1.5f), A(T_CUT,1.0f,-0.35f,2,-0.4f), A(T_WET,0.6f,0.4f,3,0.0f), END } },   // Bit Melt
 { 1, 2, { A(T_FTYPE,0.3f,0,-1,0), A(T_CUT,0.62f,0,0,0.25f), A(T_RES,0.2f,0,-1,0), A(T_BITS,0,0.25f,1,0.4f), A(T_DRIVE,0,0.3f,2,0.4f), A(T_WET,0,1.0f,3,0), END } },   // Phone Line
 { 1, 3, { AC(T_DRIVE,0,0.9f,0,0.1f,0.8f), A(T_DTYPE,0.6f,0,-1,0), A(T_CUT,1.0f,-0.25f,1,-0.3f), A(T_COMP,0,0.2f,2,0.4f), A(T_LOW,0.5f,0,3,0.2f), END } },   // Fuzz Box
 { 1, 9, { A(T_BITS,0,0.55f,0,0.3f), A(T_SRR,0,0.3f,3,0.5f), A(T_DMIX,0,0.45f,-1,0), A(T_DTIME,0.5f,0,1,0.3f), A(T_DFB,0.3f,0.2f,2,0.4f), END } },   // 8-Bit Echo
 { 2, 0, { A(T_GATE,0,1.0f,-1,0), A(T_GPAT,0.3f,0,0,0.7f), A(T_GRATE,0.66f,0,1,0.25f), A(T_VMIX,0,0.15f,3,0.4f), END } },   // Chop 16
 { 2, 2, { A(T_STUT,0,0.9f,0,0.3f), A(T_REV,0,0.1f,1,0.6f), A(T_CUT,1.0f,0,2,-0.4f), A(T_BITS,0,0,3,0.6f), END } },   // Glitch Repeat
 { 2, 4, { A(T_CUT,0.45f,0,-1,0), A(T_FMOD,0,0.9f,0,0.1f), A(T_FSHAPE,0.75f,0,-1,0), A(T_RES,0.35f,0.3f,1,0.3f), A(T_FRATE,0.66f,0,2,0.2f), A(T_DRIVE,0,0.15f,3,0.5f), END } },   // Step Filter
 { 2, 5, { A(T_DUCK,0,0.85f,0,0.15f), A(T_CUT,1.0f,0,1,-0.3f), A(T_LOW,0.5f,0,3,0.3f), END } },   // Pump
 { 2, 7, { A(T_PMIX,0,0.7f,1,0.3f), A(T_PSEQ,0,0.8f,0,0.2f), A(T_PITCH,0.5f,0,-1,0), A(T_VMIX,0,0.15f,3,0.4f), END } },   // Octave Steps
 { 2, 10, { A(T_SCR,0,0.8f,0,0.2f), A(T_CUT,1.0f,0,2,-0.3f), A(T_BITS,0,0,3,0.5f), END } },   // Scratch
 { 3, 0, { A(T_CUT,0.5f,0,-1,0), A(T_FMOD,0,0.8f,0,0.2f), A(T_FSHAPE,0.75f,0,-1,0), A(T_FRATE,0.66f,0,2,0.2f), A(T_RES,0.4f,0.2f,1,0.3f), A(T_DMIX,0,0.2f,3,0.5f), A(T_DTIME,0.55f,0,-1,0), A(T_DFB,0.4f,0,-1,0), END } },   // Lab Sequence
 { 3, 3, { A(T_BITS,0,0.6f,0,0.3f), A(T_SRR,0.1f,0.3f,-1,0), A(T_PMIX,0,0.4f,-1,0), A(T_PSEQ,0,0.6f,1,0.4f), A(T_FRATE,0.66f,0,2,0.2f), A(T_DMIX,0,0.15f,3,0.5f), A(T_DTIME,0.6f,0,-1,0), END } },   // SID Chirp
 { 3, 4, { A(T_FTYPE,0.3f,0,-1,0), A(T_CUT,0.35f,0.2f,0,0.3f), A(T_FMOD,0,0.6f,-1,0), A(T_FSHAPE,0.75f,0,-1,0), A(T_FRATE,0.6f,0,2,0.2f), A(T_DRIVE,0.1f,0.5f,1,0.4f), A(T_RES,0.5f,0,3,0.4f), END } },   // Growl Seq
 { 3, 7, { A(T_FORM,0,0.85f,-1,0), A(T_FVOW,0.2f,0,0,0.8f), A(T_PSEQ,0,0,1,1.0f), A(T_DRIVE,0,0.15f,3,0.5f), END } },   // Formant Talk
 { 3, 11, { A(T_CUT,0.6f,0,-1,0), A(T_FMOD,0,0.7f,0,0.3f), A(T_FSHAPE,0.6f,0,-1,0), A(T_FRATE,0.6f,0,1,0.3f), A(T_STUT,0,0.3f,0,0.3f), A(T_BITS,0,0,2,0.5f), A(T_VMIX,0,0.15f,3,0.4f), END } },   // Mutation
 { 4, 0, { AC(T_VMIX,0,0.8f,-1,0,1.4f), A(T_VSIZE,0.4f,0.3f,0,0.3f), A(T_VDEC,0.5f,0.4f,-1,0), A(T_CUT,1.0f,0,-1,0), A(T_FTYPE,0.7f,0,-1,0), AC(T_CUT,0.0f,0.7f,1,0.2f,2.0f), A(T_SHIM,0,0.3f,2,0.5f), A(T_TILT,0.5f,0.15f,3,0.3f), END } },   // Riser Verb
 { 4, 7, { AC(T_VMIX,0,0.9f,-1,0,0.7f), A(T_VSIZE,0.6f,0.3f,0,0.1f), A(T_VDEC,0.6f,0.3f,-1,0), A(T_LOW,0.5f,0.25f,1,0.2f), A(T_BITS,0,0.2f,2,0.5f), A(T_CUT,1.0f,-0.3f,3,-0.3f), END } },   // Impact Bomb
 { 4, 8, { AC(T_TSTOP,0,1.0f,-1,0,0.8f), A(T_SCR,0,0,1,0.4f), A(T_CUT,1.0f,-0.3f,2,-0.3f), A(T_VMIX,0,0.2f,3,0.5f), END } },   // Tape Stop Down
 { 4, 11, { AC(T_BITS,0,0.85f,0,0.15f,1.2f), AC(T_SRR,0,0.7f,1,0.3f,1.4f), A(T_CUT,1.0f,-0.2f,2,-0.3f), A(T_VMIX,0,0.2f,3,0.4f), END } },   // Crush Down
 { 5, 3, { A(T_WIDTH,0.5f,0.45f,0,0.05f), A(T_MTYPE,0.0f,0,-1,0), A(T_MMIX,0,0.3f,1,0.3f), A(T_MDEPTH,0.2f,0,-1,0), A(T_AIR,0,0.1f,3,0.4f), END } },   // Wide
 { 5, 6, { A(T_DMIX,0,0.35f,-1,0), A(T_DTIME,0.62f,0,0,0.3f), A(T_DFB,0.05f,0,1,0.5f), A(T_DTONE,0.5f,0,2,0.4f), A(T_DPP,0,0,3,1.0f), END } },   // Slap
 { 5, 11, { A(T_BITS,0,0.35f,0,0.3f), A(T_SRR,0,0.15f,1,0.3f), A(T_DRIVE,0,0.2f,2,0.4f), A(T_TILT,0.5f,0,3,0.3f), END } },   // Grit
};
inline const Assign* classicAssigns(int e, int m) { for (const Classic& c : kClassic) if (c.engine == e && c.mode == m) return c.a; return kRecipes[e][m].a; }

#undef A
#undef AC
#undef END

// Evaluate a recipe into target values.
inline void evalRecipe(const Assign* assigns, float effect, const float macros[4], bool flip, float* t)
{
    neutralTargets(t);
    bool wetSet = false;
    for (int i = 0; i < 14 && assigns[i].t >= 0; ++i)
    {
        const Assign& a = assigns[i];
        float e = a.e;
        if (flip && (a.t == T_CUT || a.t == T_PITCH || a.t == T_GRATE || a.t == T_DTIME || a.t == T_MRATE)) e = -e;
        const float ec = a.curve == 1.0f ? effect : std::pow(effect, a.curve);
        float v = a.base + e * ec + (a.mac >= 0 ? a.m * macros[a.mac] : 0.0f);
        t[a.t] = clamp01(v);
        if (a.t == T_WET) wetSet = true;
    }
    // recipes without an explicit WET: inline processing fades in with the big knob
    if (!wetSet)
    {
        const bool sendOnly = (t[T_DRIVE] == 0 && t[T_BITS] == 0 && t[T_SRR] == 0 && t[T_CUT] >= 0.999f && t[T_FMOD] == 0
                               && t[T_PMIX] == 0 && t[T_MMIX] == 0 && t[T_GATE] == 0 && t[T_RING] == 0 && t[T_FORM] == 0);
        t[T_WET] = sendOnly ? 1.0f : clamp01(effect * 4.0f);
    }
}

// Deterministic 16-step sequence for a recipe (used by step filter / pitch / ring / formant).
inline void recipeSteps(const Recipe& r, float* steps)
{
    Rng g; g.s = r.seed * 2654435761u + 7u;
    for (int i = 0; i < 16; ++i) steps[i] = g.next();
    steps[0] = 0.0f;                 // downbeat lands on the root / closed position
}

} // namespace glaze

#endif

// glaze_factory.h - the 72 built-in presets: 12 for each engine, named after the job they do.
//
// SPDX-License-Identifier: MIT
//
// A preset is a mode, the Amount and the mode's four controls (0..100), and Flip. tools/make_skin.py reads the names
// from this file, so the page always shows what the code loads.

#ifndef GLAZE_FACTORY_H
#define GLAZE_FACTORY_H

#include "glaze_recipes.h"

namespace glaze {

constexpr int kFactory = 12;
struct FactoryPreset { const char* name; int mode; float amount, m[4]; bool flip; };

static const FactoryPreset kPresets[kEngines][kFactory] = {
{ // NEO
 { "Stadium lead",    0, 75, { 80, 60, 45, 40 }, false },
 { "Vocal halo",      0, 45, { 50, 70, 35, 20 }, false },
 { "Cathedral glass", 1, 70, { 75, 60, 85, 20 }, false },
 { "Soft shimmer",    1, 40, { 35, 45, 55, 30 }, false },
 { "Melted drums",    2, 60, { 40, 45, 35, 50 }, false },
 { "Neon bass",       3, 55, { 45, 40, 30, 10 }, false },
 { "Warped keys",     4, 60, { 45, 55, 20, 35 }, false },
 { "Slow prism",      5, 70, { 15, 60, 25, 60 }, false },
 { "Laser hats",      6, 65, { 70, 60, 55, 15 }, false },
 { "Metal room",      7, 60, { 40, 70, 60, 20 }, false },
 { "Octave choir",    8, 70, { 100, 60, 75, 60 }, false },
 { "Worn cassette",  10, 65, { 45, 55, 40, 25 }, false },
},
{ // RETRO
 { "Smoky club",      0, 55, { 40, 55, 55, 50 }, false },
 { "Attic tape",      1, 75, { 60, 65, 35, 40 }, false },
 { "Lofi keys",       1, 45, { 35, 45, 15, 25 }, false },
 { "Phone verse",     2, 85, { 40, 25, 75, 50 }, false },
 { "Garage fuzz",     3, 60, { 60, 50, 30, 45 }, false },
 { "Snare plate",     4, 55, { 35, 40, 25, 60 }, false },
 { "Tape slap",       5, 50, { 75, 20, 25, 20 }, false },
 { "Dub chamber",     5, 75, { 35, 70, 45, 55 }, false },
 { "Swirly guitar",   6, 70, { 35, 65, 50, 60 }, false },
 { "Sunrise chorus",  7, 65, { 30, 60, 55, 70 }, false },
 { "Dusty loop",      8, 70, { 60, 35, 50, 30 }, false },
 { "Handheld echo",   9, 60, { 45, 50, 50, 35 }, false },
},
{ // DYNAMO
 { "Trance gate",     0, 100, { 35, 50, 40, 45 }, false },
 { "Broken chop",     0, 85, { 80, 50, 30, 20 }, false },
 { "Triplet stabs",   1, 90, { 45, 70, 30, 35 }, false },
 { "Beat repeat",     2, 65, { 50, 20, 25, 10 }, false },
 { "Glitch storm",    2, 95, { 90, 60, 40, 45 }, false },
 { "Rewind dream",    3, 70, { 60, 60, 50, 45 }, false },
 { "Acid steps",      4, 85, { 70, 75, 60, 45 }, false },
 { "House pump",      5, 75, { 50, 20, 50, 55 }, false },
 { "Bar-end brake",   6, 60, { 40, 15, 20, 25 }, false },
 { "Octave jumps",    7, 75, { 70, 45, 50, 30 }, false },
 { "Dub siren",       8, 70, { 50, 65, 55, 40 }, false },
 { "Table scratch",  10, 60, { 45, 50, 25, 25 }, false },
},
{ // FLUXX
 { "Test lab",        0, 80, { 60, 60, 50, 45 }, false },
 { "Crystal arp",     1, 75, { 70, 55, 45, 60 }, false },
 { "Robot radio",     2, 60, { 35, 50, 45, 25 }, false },
 { "Alien bells",     2, 80, { 75, 70, 65, 60 }, false },
 { "Arcade boss",     3, 70, { 50, 65, 55, 40 }, false },
 { "Swamp bass",      4, 70, { 35, 55, 40, 60 }, false },
 { "Chopper lift",    5, 70, { 60, 55, 60, 25 }, false },
 { "Echo maze",       6, 70, { 40, 60, 55, 50 }, false },
 { "Talking synth",   7, 75, { 40, 80, 50, 30 }, false },
 { "Haunted wire",    9, 65, { 55, 45, 30, 70 }, false },
 { "Stardust",       10, 70, { 60, 75, 50, 80 }, false },
 { "Mad scientist",  11, 80, { 75, 60, 40, 40 }, false },
},
{ // BOOST: the big dial is the build, so these start part of the way up
 { "Big room riser",  0, 60, { 70, 50, 50, 55 }, false },
 { "Filter build",    1, 55, { 55, 60, 30, 35 }, false },
 { "Closing filter",  1, 60, { 40, 50, 25, 40 }, true },
 { "Rocket pitch",    2, 65, { 70, 50, 45, 30 }, false },
 { "White noise lift",3, 65, { 60, 60, 50, 60 }, false },
 { "Echo pile-up",    4, 65, { 55, 40, 30, 45 }, false },
 { "Rotor launch",    5, 60, { 60, 55, 35, 45 }, false },
 { "Falling floor",   6, 60, { 60, 45, 50, 45 }, false },
 { "Impact hall",     7, 70, { 80, 65, 15, 40 }, false },
 { "Power cut",       8, 80, { 50, 20, 35, 35 }, false },
 { "Snare rush",     10, 75, { 15, 55, 25, 35 }, false },
 { "Bit collapse",   11, 65, { 55, 55, 35, 30 }, false },
},
{ // MICRO
 { "Vocal air",       0, 55, { 55, 45, 25, 10 }, false },
 { "Full body",       1, 55, { 50, 45, 35, 40 }, false },
 { "Mix glue",        2, 45, { 40, 25, 35, 45 }, false },
 { "Wide pads",       3, 70, { 70, 45, 50, 40 }, false },
 { "Warm bus",        4, 50, { 35, 20, 25, 50 }, false },
 { "Drum room",       5, 60, { 45, 35, 50, 55 }, false },
 { "Vocal slap",      6, 50, { 45, 25, 55, 60 }, false },
 { "Clean shine",     7, 55, { 30, 40, 55, 50 }, false },
 { "Kick thump",      8, 65, { 60, 55, 30, 40 }, false },
 { "Tight low end",   9, 65, { 60, 50, 35, 30 }, false },
 { "Darker mix",     10, 30, { 80, 50, 15, 20 }, false },
 { "Light grit",     11, 45, { 35, 25, 45, 50 }, false },
},
};

} // namespace glaze

#endif

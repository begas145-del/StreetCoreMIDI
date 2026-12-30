#pragma once
#include "Theory.h"
#include <vector>

namespace sc {

struct Settings
{
    Style style = Style::GangstaLead;
    int   root = 0;                       // 0 = C ... 11 = B
    Scale scale = Scale::NaturalMinor;
    double bpm = 95.0;
    int   beatsNum = 4, beatsDen = 4;
    int   bars = 4;                       // 1, 2, 4, 8
    float density = 0.5f, tension = 0.4f;
    float humanVel = 0.3f, humanTime = 0.25f;
    float swing = 0.15f, variation = 0.35f;
    int   variant = 0;                    // 0 = A, 1 = B, 2 = C
    int   inversion = 0, octave = 0;      // -2..2
    bool  reharm = false;
    uint32_t seed = 1;
    uint32_t mutation = 0;                // cuantas veces se pulso Mutate
};

struct Note
{
    int start = 0, length = kStep;        // ticks
    int pitch = 60, velocity = 100;
    int glideFrom = -1;                   // nota desde la que se sugiere glide
    int chord = -1;                       // indice del acorde (-1 en melodia)
};

struct Pattern
{
    std::vector<Note> notes;
    int lengthTicks = kPPQ * 16;
};

int ticksPerBar (const Settings&);
Pattern generate (const Settings&);

} // namespace sc

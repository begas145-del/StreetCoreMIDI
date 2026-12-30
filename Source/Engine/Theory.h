#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace sc {

constexpr int kPPQ  = 960;        // ticks por negra
constexpr int kStep = kPPQ / 4;   // semicorchea

enum class Style { GangstaLead = 0, Trap, Hyperpop, Nightcore };
enum class Scale { NaturalMinor = 0, HarmonicMinor, Phrygian, Dorian, Major,
                   Mixolydian, Lydian, PhrygianDominant, Count };

inline const std::array<int, 7>& scaleSteps (Scale s)
{
    static const std::array<std::array<int, 7>, (size_t) Scale::Count> t {{
        {0,2,3,5,7,8,10}, {0,2,3,5,7,8,11}, {0,1,3,5,7,8,10}, {0,2,3,5,7,9,10},
        {0,2,4,5,7,9,11}, {0,2,4,5,7,9,10}, {0,2,4,6,7,9,11}, {0,1,4,5,7,8,10} }};
    return t[(size_t) s];
}

inline bool isMajorLike (Scale s)
{
    return s == Scale::Major || s == Scale::Mixolydian
        || s == Scale::Lydian || s == Scale::PhrygianDominant;
}

// Semitonos desde la tonica para un grado cualquiera (puede ser negativo o > 6).
inline int degreeToSemis (Scale s, int degree)
{
    int oct = degree >= 0 ? degree / 7 : -((-degree + 6) / 7);
    return oct * 12 + scaleSteps (s)[(size_t) (degree - oct * 7)];
}

// RNG propio (SplitMix64): la misma seed suena igual en cualquier compilador.
struct Rng
{
    uint64_t state;
    explicit Rng (uint64_t seed, uint64_t stream = 0)
        : state (seed * 0x9E3779B97F4A7C15ULL ^ (stream + 1) * 0xD1B54A32D192ED03ULL) {}
    uint64_t next()
    {
        uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    float uni()               { return (float) (next() >> 40) / 16777216.0f; }
    bool  chance (float p)    { return uni() < p; }
    int   range (int lo, int hi) { return lo + (int) (next() % (uint64_t) (hi - lo + 1)); } // inclusivo
};

} // namespace sc

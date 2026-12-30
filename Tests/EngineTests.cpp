#include "../Source/Engine/Generator.h"
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace sc;

#define CHECK(c) do { if (! (c)) { std::printf ("FALLO linea %d: %s\n", __LINE__, #c); std::exit (1); } } while (0)

static bool same (const Pattern& a, const Pattern& b)
{
    if (a.notes.size() != b.notes.size()) return false;
    for (size_t i = 0; i < a.notes.size(); ++i)
    {
        const auto& x = a.notes[i]; const auto& y = b.notes[i];
        if (x.start != y.start || x.length != y.length || x.pitch != y.pitch || x.velocity != y.velocity) return false;
    }
    return true;
}

int main()
{
    long total = 0;
    const int bars[] { 1, 2, 4, 8 };
    const int meters[][2] { {4,4}, {3,4}, {6,8} };
    for (int it = 0; it < 30000; ++it)
    {
        Rng r ((uint64_t) it, 7);
        Settings s;
        s.style = (Style) r.range (0, 3); s.scale = (Scale) r.range (0, 7); s.root = r.range (0, 11);
        s.bars = bars[r.range (0, 3)]; const int m = r.range (0, 2);
        s.beatsNum = meters[m][0]; s.beatsDen = meters[m][1];
        s.bpm = r.range (60, 220); s.density = r.uni(); s.tension = r.uni(); s.swing = r.uni();
        s.humanTime = r.uni(); s.humanVel = r.uni(); s.variation = r.uni();
        s.variant = r.range (0, 2); s.inversion = r.range (-2, 2); s.octave = r.range (-2, 2);
        s.reharm = r.chance (0.5f); s.seed = (uint32_t) r.next(); s.mutation = (uint32_t) r.range (0, 12);

        const auto p = generate (s);
        CHECK (! p.notes.empty());
        CHECK (same (p, generate (s)));                       // reproducible
        int end[128] {}; int prev = 0;
        for (const auto& n : p.notes)
        {
            CHECK (n.pitch >= 0 && n.pitch <= 127);
            CHECK (n.velocity >= 1 && n.velocity <= 127);
            CHECK (n.start >= prev && n.length > 0 && n.start + n.length < p.lengthTicks);
            CHECK (n.start >= end[n.pitch]);                  // sin solapes del mismo tono
            end[n.pitch] = n.start + n.length; prev = n.start;
        }
        total += (long) p.notes.size();
    }
    // Cada estilo, variante, mutacion y seed deben producir algo distinto.
    for (int st = 0; st < 4; ++st)
    {
        Settings s; s.style = (Style) st; s.seed = 1234;
        const auto a = generate (s);
        auto b = s; b.variant = 1;  CHECK (! same (a, generate (b)));
        auto c = s; c.variant = 2;  CHECK (! same (a, generate (c)));
        auto d = s; d.mutation = 1; CHECK (! same (a, generate (d)));
        auto e = s; e.seed = 99;    CHECK (! same (a, generate (e)));
        std::printf ("estilo %d: %zu notas\n", st, a.notes.size());
    }
    std::printf ("OK: 30000 combinaciones, %ld notas revisadas\n", total);
}

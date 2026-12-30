#include "Generator.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sc {
namespace {

// Streams independientes: mover Humanize no cambia las notas,
// y mover Density no cambia la progresion.
enum Stream : uint64_t { kHarmony = 1, kRhythm, kPitch, kVariant, kMutate = 100, kHuman = 10000 };

int stepsPerBar (const Settings& s) { return ticksPerBar (s) / kStep; }

int clampPitch (int p, int lo, int hi)
{
    while (p < lo) p += 12;
    while (p > hi) p -= 12;
    return std::clamp (p, 0, 127);
}

void add (std::vector<Note>& v, int start, int len, int pitch, int vel, int chord = -1)
{
    Note n;
    n.start = start; n.length = std::max (len, kStep / 4);
    n.pitch = std::clamp (pitch, 0, 127); n.velocity = std::clamp (vel, 1, 127); n.chord = chord;
    v.push_back (n);
}

// ===================== 1. GANGSTA RAP: lead G-Funk =====================
struct Cell { int step, degree, len; bool approach; };

std::vector<Cell> makeMotif (const Settings& s, Rng& rr, Rng& rp)
{
    const int steps = stepsPerBar (s);
    // Peso de cada semicorchea: 1, "a" del 1, "y" del 2, 3, etc.
    static const float w[16] { 1.f,.10f,.35f,.75f, .30f,.15f,.80f,.20f, .70f,.10f,.75f,.55f, .35f,.15f,.60f,.25f };
    std::vector<int> on;
    for (int i = 0; i < steps; ++i)
        if (rr.uni() < w[i % 16] * (0.35f + 0.9f * s.density))
            on.push_back (i);
    if (on.empty() || on.front() != 0) on.insert (on.begin(), 0);
    if (on.size() < 3) { on.push_back (steps * 3 / 8); on.push_back (steps * 5 / 8); }
    std::sort (on.begin(), on.end());
    on.erase (std::unique (on.begin(), on.end()), on.end());

    // Vocabulario: 1, b3, 4, 5, b7 (con la escala menor) y algun grado de color.
    static const int core[]  { 0, 2, 3, 4, 6, 7 };
    static const int color[] { 1, 5, 8, 9 };
    int idx = rp.range (1, 3);
    std::vector<Cell> m;
    for (size_t i = 0; i < on.size(); ++i)
    {
        const int next = i + 1 < on.size() ? on[i + 1] : steps;
        const float r = rp.uni();
        if      (r < 0.34f) {}                                    // repite nota: motivo insistente
        else if (r < 0.62f) idx = std::max (0, idx - 1);
        else if (r < 0.90f) idx = std::min (5, idx + 1);
        else                idx = rp.range (0, 5);
        int deg = core[idx];
        if (rp.chance (s.tension * 0.30f)) deg = color[rp.range (0, 3)];
        const bool app = i > 0 && on[i] - on[i - 1] >= 2 && rp.chance (0.08f + s.tension * 0.45f);
        m.push_back ({ on[i], deg, std::min (next - on[i], 8), app });
    }
    return m;
}

void gangsta (const Settings& s, std::vector<Note>& out)
{
    Rng rr (s.seed, kRhythm), rp (s.seed, kPitch), rh (s.seed, kHarmony);
    const auto motif = makeMotif (s, rr, rp);
    const int barT = ticksPerBar (s), steps = stepsPerBar (s);
    const int base = 72 + s.root - (s.root > 6 ? 12 : 0);
    const int answerShift = rh.chance (0.5f) ? 1 : -1;

    for (int bar = 0; bar < s.bars; ++bar)
    {
        // Frase de 4: A  A'  A  B(turnaround). Con 1 compas, B es la 2a mitad.
        const int pos = bar % 4;
        const bool answer = pos == 1;
        const bool turn   = pos == 3 || (s.bars == 2 && bar == 1) || bar == s.bars - 1;
        for (size_t i = 0; i < motif.size(); ++i)
        {
            Cell c = motif[i];
            const bool tail = c.step >= steps / 2;
            if (answer && tail) c.degree += answerShift;
            if (s.reharm && pos == 2) c.degree += 2;                    // misma celula una 3a arriba
            if (turn && s.bars > 1 && c.step >= steps * 3 / 4) continue; // hueco para resolver
            const int t = bar * barT + c.step * kStep;
            const int pitch = clampPitch (base + degreeToSemis (s.scale, c.degree), 67, 88);
            const int vel = c.step % 4 == 0 ? 108 : 92;
            if (c.approach && t >= kStep)                               // cromatismo desde abajo
            {
                if (! out.empty() && out.back().start + out.back().length > t - kStep)
                    out.back().length = std::max (kStep / 2, t - kStep - out.back().start);
                add (out, t - kStep, kStep, pitch - 1, 72);
            }
            add (out, t, c.len * kStep - kStep / 6, pitch, vel);
            if (c.approach && t >= kStep) out.back().glideFrom = pitch - 1;
        }
        if (turn && s.bars > 1)
        {
            const int step = steps * 3 / 4;
            const int target = clampPitch (base + degreeToSemis (s.scale, bar == s.bars - 1 ? 0 : 4), 67, 88);
            add (out, bar * barT + step * kStep, (steps - step) * kStep, target, 112);
            out.back().glideFrom = target - 2;
        }
    }
    // Portamento en saltos cortos: la nota anterior se solapa con la siguiente.
    for (size_t i = 1; i < out.size(); ++i)
    {
        auto& a = out[i - 1]; auto& b = out[i];
        const int jump = std::abs (b.pitch - a.pitch), gap = b.start - (a.start + a.length);
        if (jump > 0 && jump <= 5 && gap <= kStep / 2 && (b.glideFrom >= 0 || rr.chance (0.30f)))
        {
            b.glideFrom = a.pitch;
            a.length = b.start - a.start + kStep / 4;
        }
    }
}

// ===================== Armonia compartida =====================
struct Chord { int degree; int start, length; };

int fifthSemis (Scale s, int d) { return degreeToSemis (s, d + 4) - degreeToSemis (s, d); }

std::vector<Chord> progression (const Settings& s)
{
    using P = std::array<int, 4>;
    static const P trapMin[]  { {0,5,6,4}, {0,0,5,4}, {0,3,5,4}, {0,5,3,6}, {0,1,0,6} };
    static const P trapMaj[]  { {5,3,0,4}, {0,0,3,4}, {5,4,3,3}, {0,2,3,4} };
    static const P hyperMin[] { {5,6,2,0}, {0,2,5,6}, {5,6,0,0}, {3,6,2,5} };
    static const P hyperMaj[] { {3,4,2,5}, {0,4,5,3}, {3,0,4,5}, {3,2,5,4} };
    static const P nightMin[] { {0,5,2,6}, {5,6,0,0}, {0,3,6,2}, {5,6,4,0} };
    static const P nightMaj[] { {5,3,0,4}, {0,4,5,3}, {3,4,2,5}, {3,4,5,0} };

    Rng r (s.seed, kHarmony);
    const bool maj = isMajorLike (s.scale);
    P p;
    if (s.style == Style::Trap)          p = maj ? trapMaj[r.range (0, 3)]  : trapMin[r.range (0, 4)];
    else if (s.style == Style::Hyperpop) p = maj ? hyperMaj[r.range (0, 3)] : hyperMin[r.range (0, 3)];
    else                                 p = maj ? nightMaj[r.range (0, 3)] : nightMin[r.range (0, 3)];

    if (s.reharm || s.variant == 2)      // sustitucion por acorde a distancia de 3a
    {
        Rng rv (s.seed, kVariant + 50);
        const int i = rv.range (1, 3);
        p[(size_t) i] = (p[(size_t) i] + (rv.chance (0.5f) ? 2 : 5)) % 7;
    }

    const int barT = ticksPerBar (s), total = barT * s.bars;
    // Hyperpop cambia cada medio compas; loops cortos tambien, para que haya movimiento.
    const int span = (s.style == Style::Hyperpop || s.bars < 4) ? barT / 2 : (s.bars == 8 ? barT * 2 : barT);
    std::vector<Chord> out;
    for (int i = 0; i * span < total; ++i)
    {
        int d = p[(size_t) (i % 4)];
        if (s.tension < 0.6f && fifthSemis (s.scale, d) == 6) d = (d + 5) % 7; // evita disminuidos
        out.push_back ({ d, i * span, span });
    }
    if (s.style == Style::Nightcore)     // cadencia "lift": el ultimo acorde empuja de vuelta
    {
        int d = maj ? 4 : 6;
        if (fifthSemis (s.scale, d) == 6) d = 3;
        out.back().degree = d;
    }
    return out;
}

enum class Colour { Triad, Sus2, Sus4, Add9, Seventh, Ninth, Cluster };

std::vector<int> buildChord (const Settings& s, int degree, Colour c)
{
    const int r = degreeToSemis (s.scale, degree);
    auto iv = [&] (int k) { return degreeToSemis (s.scale, degree + k) - r; };
    const bool flat9 = iv (1) == 1;                     // b9/b2: solo con mucha tension
    const bool dark = s.tension > 0.7f;
    if ((c == Colour::Sus2 || c == Colour::Add9 || c == Colour::Cluster) && flat9 && ! dark) c = Colour::Triad;
    if (c == Colour::Sus4 && iv (3) != 5 && ! dark) c = Colour::Triad;

    std::vector<int> n;
    switch (c)
    {
        case Colour::Triad:   n = { 0, iv(2), iv(4) }; break;
        case Colour::Sus2:    n = { 0, iv(1), iv(4) }; break;
        case Colour::Sus4:    n = { 0, iv(3), iv(4) }; break;
        case Colour::Add9:    n = { 0, iv(2), iv(4), iv(8) }; break;
        case Colour::Seventh: n = { 0, iv(2), iv(4), iv(6) }; break;
        case Colour::Ninth:   n = { 0, iv(2), iv(4), iv(6) }; if (! flat9 || dark) n.push_back (iv(8)); break;
        case Colour::Cluster: n = { 0, iv(1), iv(2), iv(4), iv(6) }; break;
    }
    for (auto& x : n) x += r + s.root;
    return n;
}

// Elige inversion y octava cercanas al centro del acorde anterior (voice leading).
std::vector<int> voice (std::vector<int> pcs, int target, int extraInv)
{
    std::vector<int> best; double bestD = 1e9;
    for (int inv = 0; inv < (int) pcs.size(); ++inv)
        for (int oct = 24; oct <= 96; oct += 12)
        {
            std::vector<int> v;
            for (int i = 0; i < (int) pcs.size(); ++i)
                v.push_back (pcs[(size_t) i] + oct + (i < inv ? 12 : 0));
            double mean = 0; for (int x : v) mean += x;
            const double d = std::abs (mean / (double) v.size() - target);
            if (d < bestD) { bestD = d; best = v; }
        }
    std::sort (best.begin(), best.end());
    for (int i = 0; i < std::abs (extraInv); ++i)
    {
        if (extraInv > 0) best.front() += 12; else best.back() -= 12;
        std::sort (best.begin(), best.end());
    }
    return best;
}

void hit (std::vector<Note>& out, const std::vector<int>& pitches, int start, int len, int vel, int chord, int strum)
{
    for (int i = 0; i < (int) pitches.size(); ++i)
        add (out, start + i * strum, len - i * strum, pitches[(size_t) i], vel - (i == 0 ? 0 : 6), chord);
}

struct RHit { int step, len; };

// ===================== 2. TRAP: acordes oscuros sincopados =====================
void trap (const Settings& s, std::vector<Note>& out)
{
    static const std::vector<RHit> pats[] {
        { {0,16} },                                       // pad sostenido
        { {0,6}, {6,10} },
        { {0,6}, {6,4}, {10,6} },
        { {0,3}, {3,3}, {6,4}, {10,6} },
        { {0,3}, {3,3}, {6,2}, {8,3}, {11,3}, {14,2} } };
    Rng rr (s.seed, kRhythm), rp (s.seed, kPitch);
    const auto chords = progression (s);
    const int level = std::clamp ((int) std::lround (s.density * 4.0f), 0, 4);
    const int altLevel = std::clamp (level + (rr.chance (0.5f) ? 1 : -1), 0, 4);

    for (int i = 0; i < (int) chords.size(); ++i)
    {
        const auto& c = chords[(size_t) i];
        Colour col = Colour::Triad;
        const float x = rp.uni();
        if (x < s.tension * 0.35f)      col = Colour::Ninth;
        else if (x < s.tension * 0.70f) col = Colour::Add9;
        else if (x < 0.25f + s.tension * 0.60f) col = rp.chance (0.5f) ? Colour::Sus2 : Colour::Sus4;

        auto v = voice (buildChord (s, c.degree, col), 62, s.inversion);
        v.insert (v.begin(), clampPitch (s.root + degreeToSemis (s.scale, c.degree) + 48, 43, 54)); // raiz grave
        const auto& pat = pats[i % 2 == 1 ? altLevel : level];
        const int span = c.length / kStep;
        for (const auto& h : pat)
        {
            if (h.step >= span) break;
            hit (out, v, c.start + h.step * kStep, std::min (h.len, span - h.step) * kStep - 30,
                 h.step == 0 ? 100 : 84, i, 12);
        }
    }
}

// ===================== 3. HYPERPOP: brillo maximalista =====================
void hyperpop (const Settings& s, std::vector<Note>& out)
{
    static const std::vector<RHit> pats[] {
        { {0,4}, {4,4} },
        { {0,3}, {3,3}, {6,2} },
        { {0,2}, {3,2}, {6,1}, {7,1} },
        { {0,1}, {2,1}, {3,2}, {5,1}, {6,1}, {7,1} } };
    Rng rr (s.seed, kRhythm), rp (s.seed, kPitch);
    const auto chords = progression (s);
    for (int i = 0; i < (int) chords.size(); ++i)
    {
        const auto& c = chords[(size_t) i];
        const float x = rp.uni();
        const Colour col = x < s.tension * 0.5f ? Colour::Cluster
                         : x < 0.55f ? Colour::Add9
                         : x < 0.85f ? Colour::Seventh : Colour::Ninth;
        const int lift = (i % 4 >= 2) ? 3 : 0;                  // sube el registro a mitad de frase
        auto v = voice (buildChord (s, c.degree, col), 74 + lift, s.inversion + 1);
        v.push_back (v.front() + 12);                           // doblaje brillante
        std::sort (v.begin(), v.end());
        v.erase (std::unique (v.begin(), v.end()), v.end());

        int level = std::clamp ((int) (s.density * 3.99f) + (rr.chance (0.3f) ? 1 : 0), 0, 3);
        const int span = c.length / kStep;
        for (const auto& h : pats[level])
        {
            if (h.step >= span) break;
            // anticipacion: el acorde entra una semicorchea antes
            const int push = (h.step == 0 && i % 4 == 2 && s.density > 0.3f) ? kStep : 0;
            hit (out, v, c.start + h.step * kStep - push,
                 std::min (h.len, span - h.step) * kStep + push - 40, h.step % 4 == 0 ? 116 : 100, i, 0);
        }
        if (i % 4 == 3 && s.density > 0.45f)                    // stutter de fin de frase (fusas)
        {
            const int from = c.start + c.length - 2 * kStep;
            out.erase (std::remove_if (out.begin(), out.end(), [&] (const Note& n)
                       { return n.chord == i && n.start >= from; }), out.end());
            for (auto& n : out)
                if (n.chord == i) n.length = std::min (n.length, from - n.start);
            for (int k = 0; k < 4; ++k)
                hit (out, v, from + k * kStep / 2, kStep / 2 - 30, 80 + k * 14, i, 0);
        }
    }
}

// ===================== 4. NIGHTCORE: pad + arpegio ascendente + lift =====================
void nightcore (const Settings& s, std::vector<Note>& out)
{
    Rng rr (s.seed, kRhythm), rp (s.seed, kPitch);
    const auto chords = progression (s);
    const bool stabs = s.density > 0.66f;
    // A tempos altos las semicorcheas se vuelven ruido: se pasa a corcheas salvo densidad alta.
    const int arp = (s.density < 0.35f || (s.bpm > 165 && s.density < 0.75f)) ? 2 : 1;
    const bool fold = rr.chance (0.5f);                         // 1-3-5-8  o  1-5-8-10
    for (int i = 0; i < (int) chords.size(); ++i)
    {
        const auto& c = chords[(size_t) i];
        const bool last = i == (int) chords.size() - 1;
        const Colour col = rp.chance (s.tension * 0.8f) ? Colour::Add9 : Colour::Triad;
        auto pad = voice (buildChord (s, c.degree, col), 60, s.inversion);
        if (last)                                               // sus4 -> resolucion
        {
            auto sus = voice (buildChord (s, c.degree, Colour::Sus4), 60, s.inversion);
            hit (out, sus, c.start, c.length / 2, 88, i, 0);
            hit (out, pad, c.start + c.length / 2, c.length / 2 - 20, 100, i, 0);
        }
        else if (stabs)
            for (int step = 0; step < c.length / kStep; step += 4)
                hit (out, pad, c.start + (step + 2) * kStep, 2 * kStep - 40, 96, i, 0); // contratiempo
        else
            hit (out, pad, c.start, c.length - 20, 82, i, 0);

        auto tri = voice (buildChord (s, c.degree, Colour::Triad), 72, 0);
        std::vector<int> ladder;
        for (int o = 0; o < 3; ++o) for (int p : tri) ladder.push_back (p + o * 12);
        if (! fold) ladder.erase (ladder.begin() + 1);
        const int count = c.length / (arp * kStep);
        for (int k = 0; k < count; ++k)
        {
            const int cycle = 8 / arp;                          // reinicia la subida cada 2 beats
            int idx = k % cycle + (last ? (k * 3) / std::max (1, count) : 0);
            idx = std::min (idx, (int) ladder.size() - 1);
            add (out, c.start + k * arp * kStep, arp * kStep - 30,
                 clampPitch (ladder[(size_t) idx], 67, 103), 78 + 4 * (k % cycle) + (k % cycle == 0 ? 14 : 0), i);
        }
    }
}

// ===================== Variantes, mutacion, groove =====================
int scaleStep (const Settings& s, int pitch, int dir)
{
    for (int p = pitch + dir; p > 0 && p < 127; p += dir)
    {
        const int pc = ((p - s.root) % 12 + 12) % 12;
        for (int x : scaleSteps (s.scale)) if (x == pc) return p;
    }
    return pitch;
}

// Una operacion de mutacion sobre un "golpe" (nota suelta o acorde completo).
void mutateOnce (const Settings& s, std::vector<Note>& notes, Rng& r, int fromTick, int total)
{
    std::vector<int> starts;
    for (const auto& n : notes) if (n.start >= fromTick && n.start > 0) starts.push_back (n.start);
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    if (starts.empty()) return;
    const int at = starts[(size_t) r.range (0, (int) starts.size() - 1)];
    const bool melody = s.style == Style::GangstaLead;
    const int op = r.range (0, 4);

    if (op == 3 && starts.size() > 3)                           // silencio
    {
        notes.erase (std::remove_if (notes.begin(), notes.end(),
                     [&] (const Note& n) { return n.start == at; }), notes.end());
        return;
    }
    std::vector<Note> extra;
    bool top = true;
    for (auto& n : notes)
    {
        if (n.start != at) continue;
        switch (op)
        {
            case 0:                                             // ritmo: adelanta 1/16
                n.start -= kStep; n.length += kStep; break;
            case 1:                                             // divide en dos
                if (n.length >= 2 * kStep - 60)
                {
                    Note b = n; b.start = n.start + n.length / 2; b.length = n.length / 2;
                    b.velocity = std::max (1, n.velocity - 14); b.glideFrom = -1;
                    n.length /= 2; extra.push_back (b);
                }
                break;
            case 2:                                             // melodia: grado vecino / acorde: inversion
                if (melody) n.pitch = std::clamp (scaleStep (s, n.pitch, r.chance (0.5f) ? 1 : -1), 60, 93);
                else if (top) { n.pitch += n.pitch < 72 ? 12 : -12; top = false; }
                break;
            default:                                            // acento / octava
                if (melody && n.pitch + 12 <= 93) n.pitch += 12;
                n.velocity = std::min (127, n.velocity + 16); break;
        }
    }
    notes.insert (notes.end(), extra.begin(), extra.end());
    for (auto& n : notes) n.start = std::clamp (n.start, 0, total - 1);
}

void applyVariantsAndMutations (const Settings& s, std::vector<Note>& notes, int total)
{
    if (s.variant > 0)          // B: cambia la 2a mitad.  C: cambia mas, desde el principio.
    {
        Rng r (s.seed, kVariant + (uint64_t) s.variant);
        const int ops = 1 + (int) (s.variation * (float) (s.bars * (s.variant == 1 ? 2 : 3)));
        for (int i = 0; i < ops; ++i)
            mutateOnce (s, notes, r, s.variant == 1 ? total / 2 : 0, total);
    }
    for (uint32_t m = 1; m <= s.mutation; ++m)                  // historial acumulativo y reproducible
    {
        Rng r (s.seed, kMutate + m);
        const int ops = 1 + (int) (s.variation * (float) (s.bars + 2));
        for (int i = 0; i < ops; ++i) mutateOnce (s, notes, r, 0, total);
    }
}

void groove (const Settings& s, std::vector<Note>& notes, int total)
{
    for (auto& n : notes)
    {
        Rng r (s.seed, kHuman + (uint64_t) n.start * 131 + (uint64_t) n.pitch);
        const int slot = (n.start + kStep / 2) / kStep;
        if (slot % 2 == 1) n.start += (int) (s.swing * (float) kStep * 0.34f);
        n.start += (int) ((r.uni() * 2.f - 1.f) * s.humanTime * 40.f);
        n.velocity += (int) ((r.uni() * 2.f - 1.f) * s.humanVel * 22.f);
        n.velocity = std::clamp (n.velocity, 1, 127);
        n.start = std::clamp (n.start, 0, total - kStep / 4);
    }
}

// Garantiza MIDI limpio: nada fuera del loop ni dos notas iguales solapadas.
void sanitise (std::vector<Note>& v, int total)
{
    std::sort (v.begin(), v.end(), [] (const Note& a, const Note& b)
               { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    int lastIdx[128]; std::fill (lastIdx, lastIdx + 128, -1);
    for (int i = 0; i < (int) v.size(); ++i)
    {
        auto& n = v[(size_t) i];
        n.length = std::max (1, std::min (n.length, total - 1 - n.start));
        const int prev = lastIdx[n.pitch];
        if (prev >= 0)
        {
            auto& p = v[(size_t) prev];
            if (p.start + p.length >= n.start) p.length = std::max (0, n.start - p.start - 1);
        }
        lastIdx[n.pitch] = i;
    }
    v.erase (std::remove_if (v.begin(), v.end(), [] (const Note& n) { return n.length <= 0; }), v.end());
}

} // namespace

int ticksPerBar (const Settings& s) { return kPPQ * 4 * s.beatsNum / s.beatsDen; }

Pattern generate (const Settings& s)
{
    Pattern p;
    p.lengthTicks = ticksPerBar (s) * s.bars;
    switch (s.style)
    {
        case Style::GangstaLead: gangsta (s, p.notes); break;
        case Style::Trap:        trap (s, p.notes); break;
        case Style::Hyperpop:    hyperpop (s, p.notes); break;
        case Style::Nightcore:   nightcore (s, p.notes); break;
    }
    applyVariantsAndMutations (s, p.notes, p.lengthTicks);
    for (auto& n : p.notes) n.pitch = std::clamp (n.pitch + 12 * s.octave, 0, 127);
    if (s.octave != 0) for (auto& n : p.notes) if (n.glideFrom >= 0) n.glideFrom += 12 * s.octave;
    groove (s, p.notes, p.lengthTicks);
    sanitise (p.notes, p.lengthTicks);
    return p;
}

} // namespace sc

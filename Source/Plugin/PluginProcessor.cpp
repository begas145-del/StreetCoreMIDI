#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PreviewSynth.h"
#include <algorithm>
#include <cmath>

using juce::String;

juce::AudioProcessorValueTreeState::ParameterLayout StreetCoreProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto choice = [&] (const char* id, const char* name, StringArray c, int def)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def)); };
    auto knob = [&] (const char* id, const char* name, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f, 0.01f), def)); };
    auto integer = [&] (const char* id, const char* name, int lo, int hi, int def)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    auto toggle = [&] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    choice ("style", "Estilo", { "Gangsta Rap (Melodia)", "Trap (Acordes)", "Hyperpop (Acordes)", "Nightcore (Acordes)" }, 0);
    choice ("root", "Tonalidad", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    choice ("scale", "Escala", { "Menor natural", "Menor armonica", "Frigia", "Dorica", "Mayor",
                                 "Mixolidia", "Lidia", "Frigia dominante" }, 0);
    choice ("meter", "Compas", { "4/4", "3/4", "6/8" }, 0);
    choice ("bars", "Loop", { "1 compas", "2 compases", "4 compases", "8 compases" }, 2);
    choice ("variant", "Variante", { "A", "B", "C" }, 0);
    choice ("glide", "Glide", { "Sin glide", "Legato (solape)", "Pitch bend" }, 1);
    integer ("bpm", "BPM", 60, 220, 95);
    knob ("density", "Densidad", 0.5f);
    knob ("tension", "Tension", 0.4f);
    knob ("humvel", "Hum. Velocity", 0.3f);
    knob ("humtime", "Hum. Timing", 0.25f);
    knob ("swing", "Swing", 0.15f);
    knob ("variation", "Variacion", 0.35f);
    integer ("inversion", "Inversion", -2, 2, 0);
    integer ("octave", "Octava", -2, 2, 0);
    toggle ("reharm", "Rearmonizar", false);
    toggle ("monitor", "Sonido de prueba", true);
    return l;
}

static const char* const kWatched[] { "style", "root", "scale", "meter", "bars", "variant", "glide", "bpm", "density",
                                      "tension", "humvel", "humtime", "swing", "variation", "inversion", "octave", "reharm" };

StreetCoreProcessor::StreetCoreProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto* id : kWatched) apvts.addParameterListener (id, this);
    for (int i = 0; i < 12; ++i) synth.addVoice (new PreviewVoice());
    synth.addSound (new PreviewSound());
    seed = (uint32_t) juce::Random::getSystemRandom().nextInt ({ 1, 1000000 });
    regenerate();
    startTimerHz (30);
}

StreetCoreProcessor::~StreetCoreProcessor()
{
    stopTimer();
    for (auto* id : kWatched) apvts.removeParameterListener (id, this);
}

sc::Settings StreetCoreProcessor::readSettings() const
{
    sc::Settings s;
    s.style = (sc::Style) (int) value ("style");
    s.root = (int) value ("root");
    s.scale = (sc::Scale) (int) value ("scale");
    const int m = (int) value ("meter");
    s.beatsNum = m == 0 ? 4 : (m == 1 ? 3 : 6);
    s.beatsDen = m == 2 ? 8 : 4;
    s.bars = 1 << (int) value ("bars");
    const double h = hostBpm.load();
    s.bpm = h > 0.0 ? h : (double) value ("bpm");
    s.density = value ("density");     s.tension = value ("tension");
    s.humanVel = value ("humvel");     s.humanTime = value ("humtime");
    s.swing = value ("swing");         s.variation = value ("variation");
    s.variant = (int) value ("variant");
    s.inversion = (int) value ("inversion");
    s.octave = (int) value ("octave");
    s.reharm = value ("reharm") > 0.5f;
    s.seed = seed.load();              s.mutation = mutation.load();
    return s;
}

void StreetCoreProcessor::regenerate()
{
    const juce::ScopedLock sl (buildLock);
    const auto s = readSettings();
    auto r = std::make_shared<Rendered>();
    r->pattern = sc::generate (s);
    r->bpm = s.bpm; r->num = s.beatsNum; r->den = s.beatsDen;

    auto& notes = r->pattern.notes;
    const int glide = (int) value ("glide");
    if (s.style == sc::Style::GangstaLead && glide != 1)    // sin legato: recortar solapes
        for (size_t i = 0; i + 1 < notes.size(); ++i)
            notes[i].length = std::max (1, std::min (notes[i].length, notes[i + 1].start - notes[i].start - 1));

    for (const auto& n : notes)
    {
        r->events.push_back ({ n.start, 2, n.pitch, n.velocity });
        r->events.push_back ({ n.start + n.length, 0, n.pitch, 0 });
        if (s.style == sc::Style::GangstaLead && glide == 2 && n.glideFrom >= 0)
        {
            const int diff = n.glideFrom - n.pitch;          // rango de bend estandar: +-2 st
            if (diff != 0 && std::abs (diff) <= 2)
            {
                const int ramp = std::min (n.length, sc::kStep / 2);
                for (int k = 0; k <= 6; ++k)
                    r->events.push_back ({ n.start + ramp * k / 6, 1, 0,
                                           juce::jlimit (0, 16383, 8192 + diff * 4096 * (6 - k) / 6) });
            }
        }
    }
    std::stable_sort (r->events.begin(), r->events.end(), [] (const Ev& a, const Ev& b)
                      { return a.tick != b.tick ? a.tick < b.tick : a.type < b.type; });

    std::shared_ptr<const Rendered> done = r;
    retained.erase (std::remove_if (retained.begin(), retained.end(),
                    [] (const std::shared_ptr<const Rendered>& p) { return p.use_count() == 1; }), retained.end());
    retained.push_back (done);
    const juce::SpinLock::ScopedLockType lock (swapLock);
    pending = done;
}

std::shared_ptr<const Rendered> StreetCoreProcessor::getRendered() const
{
    const juce::SpinLock::ScopedLockType lock (swapLock);
    return pending;
}

void StreetCoreProcessor::timerCallback()
{
    const auto r = getRendered();
    const double h = hostBpm.load();
    if (h > 0.0 && std::abs (h - r->bpm) > 0.5) dirty = true;
    if (dirty.exchange (false)) regenerate();
}

void StreetCoreProcessor::generateNew()
{
    seed = (uint32_t) juce::Random::getSystemRandom().nextInt ({ 1, 1000000 });
    mutation = 0; muted = false; regenerate();
}
void StreetCoreProcessor::mutate()          { ++mutation; muted = false; regenerate(); }
void StreetCoreProcessor::resetMutations()  { mutation = 0; regenerate(); }
void StreetCoreProcessor::setSeed (uint32_t s) { seed = s; mutation = 0; regenerate(); }
void StreetCoreProcessor::togglePlay()      { muted = false; preview = ! preview.load(); }
void StreetCoreProcessor::panic()           { preview = false; muted = true; panicRequest = true; }

void StreetCoreProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    synth.setCurrentPlaybackSampleRate (sampleRate);
}

bool StreetCoreProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void StreetCoreProcessor::flush (juce::MidiBuffer& midi, int sample)
{
    bool any = false;
    for (int p = 0; p < 128; ++p)
        if (active[p]) { midi.addEvent (juce::MidiMessage::noteOff (1, p), sample); active[p] = false; any = true; }
    if (any) midi.addEvent (juce::MidiMessage::pitchWheel (1, 8192), sample);
}

void StreetCoreProcessor::schedule (juce::MidiBuffer& midi, double start, double end, int numSamples)
{
    const double len = current->pattern.lengthTicks;
    for (auto loop = (juce::int64) std::floor (start / len); (double) loop * len < end; ++loop)
        for (const auto& e : current->events)
        {
            const double t = (double) loop * len + e.tick;
            if (t < start || t >= end) continue;
            const int pos = juce::jlimit (0, numSamples - 1, (int) ((t - start) / (end - start) * numSamples));
            if (e.type == 2)
            {
                if (active[e.pitch]) midi.addEvent (juce::MidiMessage::noteOff (1, e.pitch), pos);
                midi.addEvent (juce::MidiMessage::noteOn (1, e.pitch, (juce::uint8) e.value), pos);
                active[e.pitch] = true;
            }
            else if (e.type == 0)
            {
                if (active[e.pitch]) midi.addEvent (juce::MidiMessage::noteOff (1, e.pitch), pos);
                active[e.pitch] = false;
            }
            else
                midi.addEvent (juce::MidiMessage::pitchWheel (1, e.value), pos);
        }
}

void StreetCoreProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = audio.getNumSamples();
    audio.clear();
    midi.clear();                       // no se reenvia el MIDI de entrada
    if (n == 0) return;

    bool changed = false;
    {
        const juce::SpinLock::ScopedTryLockType lock (swapLock);
        if (lock.isLocked() && pending != current) { current = pending; changed = true; }
    }

    bool hostPlaying = false; double hostTick = 0.0, bpm = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) { hostPlaying = pos->getIsPlaying(); hostTick = *q * sc::kPPQ; }
        }
    // El Standalone no tiene host: manda el knob de BPM.
    hostBpm = wrapperType == wrapperType_Standalone ? 0.0 : bpm;
    if (bpm <= 0.0 || wrapperType == wrapperType_Standalone) bpm = value ("bpm");

    if (hostPlaying && ! wasHostPlaying) muted = false;
    wasHostPlaying = hostPlaying;

    if (panicRequest.exchange (false))
    {
        flush (midi, 0);
        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        midi.addEvent (juce::MidiMessage::pitchWheel (1, 8192), 0);
        synth.allNotesOff (0, false);
    }

    const bool running = current != nullptr && ! muted.load() && (hostPlaying || preview.load());
    if (running)
    {
        const double ticks = (double) n / sr * bpm / 60.0 * sc::kPPQ;
        double start = hostPlaying ? hostTick : (wasRunning ? internalTick : 0.0);
        const bool jumped = ! wasRunning || std::abs (start - expectedTick) > sc::kStep / 4.0;
        const double end = start + ticks;
        // Bloques contiguos: el redondeo del host no debe saltarse ni repetir eventos.
        if (! jumped) start = expectedTick;
        if (changed || jumped)
            flush (midi, 0);            // cambio de patron o salto de posicion
        schedule (midi, start, end, n);
        internalTick = expectedTick = end;
        const double len = current->pattern.lengthTicks;
        playhead = (float) (std::fmod (std::fmod (start, len) + len, len) / len);
    }
    else
    {
        if (wasRunning) flush (midi, 0);
        playhead = -1.0f;
    }
    wasRunning = running;

    if (value ("monitor") > 0.5f) synth.renderNextBlock (audio, midi, 0, n);
    else                          synth.allNotesOff (0, false);
}

void StreetCoreProcessor::processBlockBypassed (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear(); midi.clear();
    flush (midi, 0);
    synth.allNotesOff (0, false);
    wasRunning = false;
}

bool StreetCoreProcessor::writeMidiFile (const juce::File& file) const
{
    const auto r = getRendered();
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / r->bpm)), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (r->num, r->den), 0.0);
    for (const auto& e : r->events)
    {
        auto m = e.type == 2 ? juce::MidiMessage::noteOn (1, e.pitch, (juce::uint8) e.value)
               : e.type == 0 ? juce::MidiMessage::noteOff (1, e.pitch)
                             : juce::MidiMessage::pitchWheel (1, e.value);
        seq.addEvent (m, (double) e.tick);
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), (double) r->pattern.lengthTicks);
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (sc::kPPQ);
    mf.addTrack (seq);
    file.deleteFile();
    juce::FileOutputStream os (file);
    return os.openedOk() && mf.writeTo (os, 0);
}

juce::File StreetCoreProcessor::writeTempMidi() const
{
    static const char* names[] { "GFunk", "Trap", "Hyperpop", "Nightcore" };
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("StreetCoreMIDI");
    dir.createDirectory();
    auto f = dir.getChildFile (String (names[(int) value ("style")]) + "_" + apvts.getParameter ("root")->getCurrentValueAsText()
                               + "_seed" + String (getSeed()) + "_m" + String (getMutation())
                               + "_" + apvts.getParameter ("variant")->getCurrentValueAsText() + ".mid");
    return writeMidiFile (f) ? f : juce::File();
}

void StreetCoreProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto state = apvts.copyState();
    state.setProperty ("seed", (juce::int64) seed.load(), nullptr);
    state.setProperty ("mutation", (juce::int64) mutation.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, out);
}

void StreetCoreProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            seed = (uint32_t) (juce::int64) state.getProperty ("seed", 1);
            mutation = (uint32_t) juce::jlimit ((juce::int64) 0, (juce::int64) 256,
                                                (juce::int64) state.getProperty ("mutation", 0));
            apvts.replaceState (state);
            regenerate();
        }
}

juce::AudioProcessorEditor* StreetCoreProcessor::createEditor() { return new StreetCoreEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()        { return new StreetCoreProcessor(); }

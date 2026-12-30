// Simula un host: comprueba que cada nota MIDI que se enciende tambien se apaga.
#include "../Source/Plugin/PluginProcessor.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(c) do { if (! (c)) { std::printf ("FALLO linea %d: %s\n", __LINE__, #c); std::exit (1); } } while (0)

struct Host : juce::AudioPlayHead
{
    double ppq = 0.0; bool playing = true; double bpm = 140.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i;
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    StreetCoreProcessor proc;
    Host host;
    proc.setPlayHead (&host);
    proc.prepareToPlay (44100.0, 512);
    juce::AudioBuffer<float> audio (2, 512);
    bool on[128] {}; int ons = 0; float peak = 0.0f;

    auto run = [&] (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            proc.processBlock (audio, midi);
            peak = juce::jmax (peak, audio.getMagnitude (0, 512));
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn())  { on[m.getNoteNumber()] = true; ++ons; }
                if (m.isNoteOff()) on[m.getNoteNumber()] = false;
            }
            if (host.playing) host.ppq += 512.0 / 44100.0 * host.bpm / 60.0;
        }
    };
    auto sounding = [&] { int c = 0; for (bool x : on) c += x; return c; };
    auto set = [&] (const char* id, float v)
    { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };

    for (int style = 0; style < 4; ++style)
    {
        set ("style", (float) style); set ("glide", 2.0f); proc.regenerate();
        host.playing = false; run (1);                       // stop + play quita el mute de Panic
        host.ppq = 0.0; host.playing = true; ons = 0;
        const int notes = (int) proc.getRendered()->pattern.notes.size();
        const double loopBeats = proc.getRendered()->pattern.lengthTicks / 960.0;
        run ((int) std::ceil (3.0 * loopBeats / host.bpm * 60.0 * 44100.0 / 512.0));
        CHECK (ons >= 3 * notes && ons <= 3 * notes + 8);   // 3 vueltas completas, sin perdidas
        proc.mutate(); run (20);                             // cambiar patron en marcha
        host.ppq = 1.37; run (20);                           // salto de posicion
        host.playing = false; run (4);
        CHECK (sounding() == 0);                             // stop: nada colgado
        host.playing = true; run (30); proc.panic(); run (4);
        CHECK (sounding() == 0);
        std::printf ("estilo %d OK (%d notas por loop)\n", style, notes);
    }
    CHECK (peak > 0.01f && peak < 1.0f);

    // Guardar/cargar estado y exportar MIDI
    juce::MemoryBlock state; proc.getStateInformation (state);
    StreetCoreProcessor other; other.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (other.getSeed() == proc.getSeed() && other.getMutation() == proc.getMutation());
    const auto file = proc.writeTempMidi();
    CHECK (file.existsAsFile());
    juce::MidiFile mf; juce::FileInputStream in (file); CHECK (mf.readFrom (in));
    int fileOns = 0;
    for (auto* e : *mf.getTrack (0)) fileOns += e->message.isNoteOn() ? 1 : 0;
    CHECK (fileOns == (int) proc.getRendered()->pattern.notes.size());
    std::printf ("OK: transporte, panic, estado y export MIDI (pico audio %.2f)\n", peak);
}

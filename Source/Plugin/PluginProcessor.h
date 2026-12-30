#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Engine/Generator.h"
#include <atomic>
#include <memory>

// Evento MIDI listo para el hilo de audio. type: 0 = note off, 1 = pitch bend, 2 = note on
struct Ev { int tick, type, pitch, value; };

struct Rendered
{
    sc::Pattern pattern;
    std::vector<Ev> events;   // ordenados por tick (off -> bend -> on)
    double bpm = 95.0;
    int num = 4, den = 4;
};

class StreetCoreProcessor : public juce::AudioProcessor,
                            private juce::AudioProcessorValueTreeState::Listener,
                            private juce::Timer
{
public:
    StreetCoreProcessor();
    ~StreetCoreProcessor() override;

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override               { return true; }
    const juce::String getName() const override   { return "StreetCore MIDI"; }
    bool acceptsMidi() const override             { return true; }
    bool producesMidi() const override            { return true; }
    double getTailLengthSeconds() const override  { return 0.5; }
    int getNumPrograms() override                 { return 1; }
    int getCurrentProgram() override              { return 0; }
    void setCurrentProgram (int) override         {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- acciones de la UI (hilo de mensajes) ---
    void generateNew();
    void mutate();
    void resetMutations();
    void setSeed (uint32_t);
    void togglePlay();
    void panic();
    void regenerate();
    bool writeMidiFile (const juce::File&) const;
    juce::File writeTempMidi() const;

    std::shared_ptr<const Rendered> getRendered() const;
    uint32_t getSeed() const      { return seed.load(); }
    uint32_t getMutation() const  { return mutation.load(); }
    bool isPreviewing() const     { return preview.load(); }
    float getPlayhead() const     { return playhead.load(); }   // 0..1, o -1 parado

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    sc::Settings readSettings() const;
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void parameterChanged (const juce::String&, float) override { dirty = true; }
    void timerCallback() override;

    void flush (juce::MidiBuffer&, int sample);
    void schedule (juce::MidiBuffer&, double startTick, double endTick, int numSamples);

    std::atomic<uint32_t> seed { 1 }, mutation { 0 };
    std::atomic<bool> dirty { false }, preview { false }, muted { false }, panicRequest { false };
    std::atomic<double> hostBpm { 0.0 };
    std::atomic<float> playhead { -1.0f };

    juce::CriticalSection buildLock;                        // solo hilos no-audio
    mutable juce::SpinLock swapLock;
    std::shared_ptr<const Rendered> pending;
    std::vector<std::shared_ptr<const Rendered>> retained;  // evita liberar memoria en el hilo de audio
    std::shared_ptr<const Rendered> current;                // solo hilo de audio

    bool active[128] {};
    bool wasRunning = false, wasHostPlaying = false;
    double internalTick = 0.0, expectedTick = 0.0, sr = 44100.0;
    juce::Synthesiser synth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StreetCoreProcessor)
};

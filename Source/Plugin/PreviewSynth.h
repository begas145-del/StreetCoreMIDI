#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Sierra filtrada muy simple: solo para escuchar ideas sin rutear otro sinte.
struct PreviewSound : juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

class PreviewVoice : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound*) override { return true; }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int wheel) override
    {
        hz = juce::MidiMessage::getMidiNoteInHertz (note);
        pitchWheelMoved (wheel);
        phase = 0.0; lp = 0.0f; level = velocity * 0.09f;
        env.setSampleRate (getSampleRate());
        env.setParameters ({ 0.004f, 0.25f, 0.6f, 0.08f });
        env.noteOn();
    }
    void stopNote (float, bool tail) override
    {
        if (tail) env.noteOff();
        else { env.reset(); clearCurrentNote(); }
    }
    void pitchWheelMoved (int w) override { bend = std::pow (2.0, (w - 8192) / 8192.0 * 2.0 / 12.0); }
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        for (int i = start; i < start + num; ++i)
        {
            const double inc = hz * bend / getSampleRate();
            phase += inc; if (phase >= 1.0) phase -= 1.0;
            double saw = 2.0 * phase - 1.0;                        // PolyBLEP anti-aliasing
            if (phase < inc)            { const double t = phase / inc;         saw -= t + t - t * t - 1.0; }
            else if (phase > 1.0 - inc) { const double t = (phase - 1.0) / inc; saw -= t * t + t + t + 1.0; }
            lp += 0.35f * ((float) saw - lp);
            const float s = lp * level * env.getNextSample();
            for (int c = 0; c < out.getNumChannels(); ++c) out.addSample (c, i, s);
            if (! env.isActive()) { clearCurrentNote(); break; }
        }
    }
    using juce::SynthesiserVoice::renderNextBlock;

private:
    double hz = 440.0, phase = 0.0, bend = 1.0;
    float level = 0.0f, lp = 0.0f;
    juce::ADSR env;
};

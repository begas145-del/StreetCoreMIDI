#pragma once
#include "PluginProcessor.h"

class PianoRollView : public juce::Component
{
public:
    explicit PianoRollView (StreetCoreProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    StreetCoreProcessor& proc;
};

// Arrastra desde aqui a la Playlist, al Channel Rack o al Piano Roll.
class DragZone : public juce::Component
{
public:
    explicit DragZone (StreetCoreProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;
private:
    StreetCoreProcessor& proc;
    bool dragging = false;
};

class StreetCoreEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StreetCoreEditor (StreetCoreProcessor&);
    ~StreetCoreEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Combo { juce::Label label; juce::ComboBox box; std::unique_ptr<APVTS::ComboBoxAttachment> att; };
    struct Knob  { juce::Label label; juce::Slider slider; std::unique_ptr<APVTS::SliderAttachment> att; };

    void timerCallback() override;
    void exportFile();

    StreetCoreProcessor& proc;
    juce::LookAndFeel_V4 look;
    Combo combos[7];
    Knob knobs[9];
    juce::ToggleButton reharm { "Rearmonizar" }, monitor { "Sonido de prueba" };
    std::unique_ptr<APVTS::ButtonAttachment> reharmAtt, monitorAtt;
    juce::TextButton generate { "GENERATE" }, mutateB { "MUTATE" }, reset { "Reset mut." },
                     play { "PLAY" }, panicB { "PANIC" }, exportB { "Export .MID" };
    juce::Label seedLabel, info;
    juce::TextEditor seedBox;
    PianoRollView roll;
    DragZone drag;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StreetCoreEditor)
};

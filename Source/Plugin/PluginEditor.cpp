#include "PluginEditor.h"
#include <algorithm>

using juce::Colour;
using juce::String;

namespace {
const Colour kBg { 0xff101014 }, kPanel { 0xff1b1b22 }, kAccent { 0xffb14bff }, kGold { 0xffffc43d }, kText { 0xffe8e6ee };
}

void PianoRollView::paint (juce::Graphics& g)
{
    g.setColour (kPanel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    const auto r = proc.getRendered();
    const auto& notes = r->pattern.notes;
    if (notes.empty()) return;

    int lo = 127, hi = 0;
    for (const auto& n : notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    lo -= 2; hi += 2;
    const float w = (float) getWidth(), h = (float) getHeight(), row = h / (float) (hi - lo + 1);
    const float len = (float) r->pattern.lengthTicks;
    const int beat = sc::kPPQ * 4 / r->den, bar = beat * r->num;

    for (int t = 0; t < r->pattern.lengthTicks; t += beat)
    {
        g.setColour (juce::Colours::white.withAlpha (t % bar == 0 ? 0.22f : 0.07f));
        g.fillRect ((float) t / len * w, 0.0f, 1.0f, h);
    }
    for (const auto& n : notes)
    {
        g.setColour ((n.glideFrom >= 0 ? kGold : kAccent).withAlpha (0.45f + 0.55f * (float) n.velocity / 127.0f));
        g.fillRoundedRectangle ((float) n.start / len * w, (float) (hi - n.pitch) * row,
                                std::max (2.0f, (float) n.length / len * w - 1.0f), std::max (2.0f, row - 1.0f), 2.0f);
    }
    const float ph = proc.getPlayhead();
    if (ph >= 0.0f) { g.setColour (juce::Colours::white); g.fillRect (ph * w, 0.0f, 2.0f, h); }
}

void DragZone::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (kGold.withAlpha (isMouseOver() ? 0.25f : 0.12f));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (kGold);
    g.drawRoundedRectangle (b, 6.0f, 1.5f);
    g.drawText ("ARRASTRA EL MIDI", getLocalBounds(), juce::Justification::centred);
}

void DragZone::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5) return;
    const auto f = proc.writeTempMidi();
    if (! f.existsAsFile()) return;
    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

StreetCoreEditor::StreetCoreEditor (StreetCoreProcessor& p)
    : AudioProcessorEditor (&p), proc (p), roll (p), drag (p)
{
    look.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
    look.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    look.setColour (juce::Slider::thumbColourId, kGold);
    look.setColour (juce::TextButton::buttonColourId, kPanel);
    look.setColour (juce::Label::textColourId, kText);
    setLookAndFeel (&look);

    const char* comboIds[]   { "style", "root", "scale", "meter", "bars", "variant", "glide" };
    const char* comboNames[] { "Estilo", "Tonalidad", "Escala", "Compas", "Loop", "Variante", "Glide (lead)" };
    for (int i = 0; i < 7; ++i)
    {
        auto& c = combos[i];
        c.label.setText (comboNames[i], juce::dontSendNotification);
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (comboIds[i])))
            c.box.addItemList (param->choices, 1);
        c.att = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, comboIds[i], c.box);
        addAndMakeVisible (c.label); addAndMakeVisible (c.box);
    }
    const char* knobIds[]   { "bpm", "density", "tension", "humvel", "humtime", "swing", "variation", "inversion", "octave" };
    const char* knobNames[] { "BPM", "Densidad", "Tension", "Hum. Vel", "Hum. Time", "Swing", "Variacion", "Inversion", "Octava" };
    for (int i = 0; i < 9; ++i)
    {
        auto& k = knobs[i];
        k.label.setText (knobNames[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
        k.att = std::make_unique<APVTS::SliderAttachment> (proc.apvts, knobIds[i], k.slider);
        addAndMakeVisible (k.label); addAndMakeVisible (k.slider);
    }
    reharmAtt  = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "reharm", reharm);
    monitorAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "monitor", monitor);

    generate.setColour (juce::TextButton::buttonColourId, kAccent.darker (0.3f));
    panicB.setColour (juce::TextButton::buttonColourId, Colour (0xff8a2433));
    generate.onClick = [this] { proc.generateNew(); };
    mutateB.onClick  = [this] { proc.mutate(); };
    reset.onClick    = [this] { proc.resetMutations(); };
    play.onClick     = [this] { proc.togglePlay(); };
    panicB.onClick   = [this] { proc.panic(); };
    exportB.onClick  = [this] { exportFile(); };

    seedLabel.setText ("Seed", juce::dontSendNotification);
    seedBox.setInputRestrictions (9, "0123456789");
    seedBox.onReturnKey = [this] { proc.setSeed ((uint32_t) seedBox.getText().getLargeIntValue()); seedBox.giveAwayKeyboardFocus(); };

    for (auto* c : std::initializer_list<juce::Component*> { &reharm, &monitor, &generate, &mutateB, &reset, &play,
                                                            &panicB, &exportB, &seedLabel, &seedBox, &info, &roll, &drag })
        addAndMakeVisible (c);

    setSize (900, 600);
    startTimerHz (30);
}

StreetCoreEditor::~StreetCoreEditor() { setLookAndFeel (nullptr); }

void StreetCoreEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kAccent);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("STREETCORE MIDI", 16, 8, 320, 34, juce::Justification::centredLeft);
}

void StreetCoreEditor::resized()
{
    auto a = getLocalBounds().reduced (16);
    auto header = a.removeFromTop (30);
    monitor.setBounds (header.removeFromRight (160));
    reharm.setBounds (header.removeFromRight (130));
    a.removeFromTop (8);

    auto row = a.removeFromTop (48);
    const int widths[] { 200, 84, 160, 76, 118, 68, 162 };
    for (int i = 0; i < 7; ++i)
    {
        auto c = row.removeFromLeft (widths[i]).reduced (3, 0);
        combos[i].label.setBounds (c.removeFromTop (20));
        combos[i].box.setBounds (c);
    }
    a.removeFromTop (8);

    auto kr = a.removeFromTop (100);
    const int kw = kr.getWidth() / 9;
    for (auto& k : knobs)
    {
        auto c = kr.removeFromLeft (kw);
        k.label.setBounds (c.removeFromTop (18));
        k.slider.setBounds (c);
    }
    a.removeFromTop (8);

    auto bottom = a.removeFromBottom (40);
    a.removeFromBottom (8);
    info.setBounds (a.removeFromBottom (20));
    roll.setBounds (a);

    generate.setBounds (bottom.removeFromLeft (130).reduced (3));
    mutateB.setBounds (bottom.removeFromLeft (100).reduced (3));
    reset.setBounds (bottom.removeFromLeft (90).reduced (3));
    play.setBounds (bottom.removeFromLeft (80).reduced (3));
    panicB.setBounds (bottom.removeFromLeft (80).reduced (3));
    seedLabel.setBounds (bottom.removeFromLeft (44));
    seedBox.setBounds (bottom.removeFromLeft (80).reduced (3, 6));
    drag.setBounds (bottom.removeFromRight (160).reduced (3));
    exportB.setBounds (bottom.removeFromRight (100).reduced (3));
}

void StreetCoreEditor::timerCallback()
{
    play.setButtonText (proc.isPreviewing() ? "STOP" : "PLAY");
    if (! seedBox.hasKeyboardFocus (true))
        seedBox.setText (String (proc.getSeed()), false);
    const auto r = proc.getRendered();
    info.setText (String ((int) r->pattern.notes.size()) + " notas  |  mutacion " + String (proc.getMutation())
                  + "  |  " + String (r->bpm, 1) + " BPM  |  amarillo = glide", juce::dontSendNotification);
    roll.repaint();
}

void StreetCoreEditor::exportFile()
{
    const auto temp = proc.writeTempMidi();
    chooser = std::make_unique<juce::FileChooser> ("Guardar MIDI",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (temp.getFileName()), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::warnAboutOverwriting,
        [temp] (const juce::FileChooser& fc)
        {
            const auto dest = fc.getResult();
            if (dest != juce::File() && ! temp.copyFileTo (dest.withFileExtension ("mid")))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                        "StreetCore MIDI", "No se pudo guardar el archivo.");
        });
}

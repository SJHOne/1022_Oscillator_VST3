#pragma once
#include "Processor.h"

struct PanelLook : juce::LookAndFeel_V4
{
    PanelLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

/** The large round dial, with the increment scale across its foot. Drag round it, use the wheel (Shift for the
    five-to-one vernier), or double-click to type a frequency. */
class DialView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DialView (OscillatorProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    float angleAt (juce::Point<float>) const;
    void turn (double by);
    OscillatorProcessor& processor;
    juce::RangedAudioParameter& dial;
    float last = 0; double position = 0; bool turning = false;
    std::unique_ptr<juce::TextEditor> entry;
};

class MeterView : public juce::Component
{
public:
    explicit MeterView (OscillatorProcessor& p) : processor (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    OscillatorProcessor& processor;
};

class OscillatorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OscillatorEditor (OscillatorProcessor&);
    ~OscillatorEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Knob { juce::Slider slider; std::unique_ptr<State::SliderAttachment> link; juce::StringArray marks; int size = 0; };
    struct Menu { juce::ComboBox box; std::unique_ptr<State::ComboBoxAttachment> link; };
    struct Toggle { juce::ToggleButton button; std::unique_ptr<State::ButtonAttachment> link; };
    struct Caption { juce::String text; juce::Rectangle<int> area; float size; bool light; };

    void timerCallback() override;
    void paintFront (juce::Graphics&);
    void panelKnob (const char* id, const juce::String& caption, juce::Point<int> centre, int size, juce::StringArray marks, const juce::String& foot = {});
    void panelSwitch (const char* id, const juce::String& caption, juce::Point<int> centre, const char* style);
    void addition (const char* id, const juce::String& caption, juce::Rectangle<int> area);
    void words (const juce::String&, juce::Rectangle<int>, float size, bool light = false);

    OscillatorProcessor& processor;
    PanelLook look;
    juce::Component content; juce::Image background;
    DialView dial;
    MeterView meter;
    juce::ComboBox presets;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Menu> menus;
    juce::OwnedArray<Toggle> toggles;
    std::vector<Caption> captions;
    std::vector<std::pair<juce::String, int>> headings;
    int notesSeen = 0, glow = 0, keyboardY = 0;
    juce::TooltipWindow tips { this };
};

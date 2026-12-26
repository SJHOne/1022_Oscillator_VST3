#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

/** Built twice: as an instrument, with optional side-chains for Ext. Mod. and the compressor, and as an effect,
    where the track itself goes to both of those sockets. */
class OscillatorProcessor : public juce::AudioProcessor, private juce::VST3ClientExtensions
{
public:
    static constexpr bool instrument = JucePlugin_IsSynth;

    OscillatorProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    /** It sounds with nothing going in, so a host must never put it to sleep for want of input. */
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }

    static juce::StringArray presetNames();
    /** Sets every control, from the window. */
    void usePreset (int);

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> shownHz { 0 }, shownDial { 0 }, shownMeter { 0 }, shownReduction { 0 };
    std::atomic<int> notesHeard { 0 }, lastNote { -1 };       // for the lamp that shows MIDI arriving

private:
    static BusesProperties makeBuses();
    bool getPluginHasMainInput() const override { return ! instrument; }     // so that both sockets are offered as side-chains
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    bool on (const char* id) const { return value (id) > 0.5f; }
    bfo::Params readParams (double bpm) const;
    void midi (const juce::MidiMessage&, const bfo::Params&);

    bfo::Engine engine;
    bool wasPlaying = false;
    int64_t expected = 0;
};

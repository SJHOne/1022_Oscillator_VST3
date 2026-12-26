#include "Processor.h"
#include "Editor.h"
using namespace juce;

static const std::array<double, 9> wobbleBeats { 4, 3, 2, 1.5, 1, 0.75, 0.5, 1.0 / 3, 0.25 };

AudioProcessor::BusesProperties OscillatorProcessor::makeBuses()
{
    const auto b = BusesProperties().withOutput ("Output", AudioChannelSet::stereo());
    if (instrument) return b.withInput ("Ext. Mod.", AudioChannelSet::mono(), false).withInput ("Compressor", AudioChannelSet::mono(), false);
    return b.withInput ("Input", AudioChannelSet::stereo());
}

static AudioProcessorValueTreeState::ParameterLayout makeParameters()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto number = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit, int places)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, r, def,
            AudioParameterFloatAttributes().withLabel (unit)
                .withStringFromValueFunction ([places] (float v, int) { return places > 0 ? String (v, places) : String (roundToInt (v)); })));
    };
    auto toggle = [&] (const char* id, const char* name, bool def) { layout.add (std::make_unique<AudioParameterBool> (ParameterID (id, 1), name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def) { layout.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), name, items, def)); };
    auto even = [] (float lo, float hi) { return NormalisableRange<float> (lo, hi); };
    // Equal turns give equal ratios, as on the main scale.
    auto ratio = [] (float lo, float hi)
    {
        return NormalisableRange<float> (lo, hi,
            [] (float a, float b, float x) { return a * std::pow (b / a, x); },
            [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
    };

    // The front panel.
    number ("dial", "Frequency", ratio (20, 20000), 1000, "c/s", 1);
    number ("increment", "Frequency Increment", even (-50, 50), 0, "c/s", 1);
    choice ("modfreq", "Modulation Frequency", { "Off", "Ext. Mod.", "1", "1.6", "2.5", "4", "6.3", "10", "16", "25" }, 0);
    choice ("deviation", "Frequency Deviation", { "0", "10", "16", "25", "40", "63", "100", "160", "250" }, 0);
    choice ("compspeed", "Compressor Speed", { "Off", "30", "100", "300", "1000" }, 0);
    number ("compvolts", "Compressor Voltage", even (0, 10), 10, "", 1);
    number ("level", "Output Level", even (0, 10), 8, "", 1);
    StringArray steps; for (int db = -100; db <= 0; db += 10) steps.add (String (db) + " dB");
    choice ("attenuator", "Attenuator", steps, 8);
    toggle ("stop", "Oscillator Stop", false);
    toggle ("reference", "1000 c/s Reference", false);
    toggle ("scan", "Automatic Scanning", false);

    // Additions.
    choice ("keys", "Keyboard", { "Ignored", "Plays notes", "Turns the dial" }, OscillatorProcessor::instrument ? 1 : 2);
    number ("glide", "Glide", NormalisableRange<float> (0, 5, 0, 0.3f), 0, "s", 2);
    number ("gate", "Start and Stop Time", NormalisableRange<float> (0.001f, 1, 0, 0.3f), 0.005f, "s", 3);
    choice ("shape", "Wobble Shape", { "Saw up", "Saw down", "Sine", "Triangle" }, 0);
    choice ("clock", "Wobble Timing", { "Panel", "Free", "Tempo" }, 0);
    number ("rate", "Free Rate", ratio (0.05f, 50), 4, "c/s", 2);
    choice ("beats", "Beats per Wobble", { "4", "3", "2", "1 1/2", "1", "3/4", "1/2", "1/3", "1/4" }, 4);
    toggle ("follow", "Deviation Follows Note", false);
    toggle ("restart", "Wobble Starts with Key", false);
    number ("scanto", "Scan To", ratio (20, 20000), 20000, "c/s", 0);
    number ("scantime", "Scan Time", ratio (0.05f, 120), 4, "s", 2);
    choice ("scanmode", "Scan Mode", { "Once", "Repeat", "There and back" }, 2);
    toggle ("onplay", "Restart on Play", true);
    toggle ("hum", "Hum and Noise", false);
    return layout;
}

OscillatorProcessor::OscillatorProcessor() : AudioProcessor (makeBuses()), state (*this, nullptr, "Oscillator1022", makeParameters()) {}

bool OscillatorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto fits = [] (const AudioChannelSet& s) { return s == AudioChannelSet::mono() || s == AudioChannelSet::stereo(); };
    if (! fits (l.getMainOutputChannelSet())) return false;
    for (auto& s : l.inputBuses) if (! fits (s) && ! (instrument && s.isDisabled())) return false;
    return true;
}

void OscillatorProcessor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); wasPlaying = false; }

bfo::Params OscillatorProcessor::readParams (double bpm) const
{
    bfo::Params p;
    p.dial = value ("dial"); p.increment = value ("increment");
    const int m = (int) value ("modfreq"), clock = (int) value ("clock");
    p.source = m == 0 ? bfo::Source::off : m == 1 ? bfo::Source::external : bfo::Source::internal;
    p.rate = clock == 1 ? value ("rate") : clock == 2 ? bpm / 60 / wobbleBeats[(size_t) value ("beats")] : bfo::wobbleRates[(size_t) jmax (0, m - 2)];
    p.deviation = bfo::deviations[(size_t) value ("deviation")];
    p.shape = (bfo::Shape) (int) value ("shape");
    p.follow = on ("follow"); p.restartWithKey = on ("restart");
    p.scan = on ("scan"); p.scanMode = (bfo::ScanMode) (int) value ("scanmode"); p.scanTo = value ("scanto"); p.scanSeconds = value ("scantime");
    p.compressorSpeed = bfo::compressorSpeeds[(size_t) value ("compspeed")]; p.compressorVoltage = value ("compvolts") / 10;
    p.keys = (bfo::Keys) (int) value ("keys"); p.glide = value ("glide"); p.gate = value ("gate");
    p.stop = on ("stop"); p.reference = on ("reference"); p.hum = on ("hum");
    p.level = value ("level") / 10;
    p.attenuator = std::pow (10.0, ((int) value ("attenuator") - 10) / 2.0);
    return p;
}

void OscillatorProcessor::midi (const MidiMessage& m, const bfo::Params& p)
{
    if (m.isNoteOn()) { lastNote = m.getNoteNumber(); ++notesHeard; }
    if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), p);
    else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), p);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    else if (m.isPitchWheel()) engine.pitchBend ((m.getPitchWheelValue() - 8192) / 8192.0 * 2);
}

void OscillatorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& messages)
{
    ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    double bpm = 120;
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
        {
            bpm = jmax (1.0, position->getBpm().orFallback (120.0));
            const bool playing = position->getIsPlaying();
            const auto now = position->getTimeInSamples();
            // On starting, and on any jump, so that the same place always sounds the same.
            if (playing && on ("onplay") && (! wasPlaying || (now && std::abs (*now - expected) > 1))) engine.restart();
            wasPlaying = playing; expected = now.orFallback (0) + total;
        }
    const auto p = readParams (bpm);

    auto socket = [&] (int bus) -> std::array<const float*, 2>
    {
        if (bus >= getBusCount (true)) return {};
        const auto b = getBusBuffer (buffer, true, bus);
        const int n = b.getNumChannels();
        return { n > 0 ? b.getReadPointer (0) : nullptr, n > 1 ? b.getReadPointer (1) : nullptr };
    };
    auto heard = [] (const std::array<const float*, 2>& s, int i)
    { return s[0] == nullptr ? 0.0 : s[1] == nullptr ? (double) s[0][i] : 0.5 * ((double) s[0][i] + s[1][i]); };
    const auto external = socket (0), control = instrument ? socket (1) : external;

    auto out = getBusBuffer (buffer, false, 0);
    auto next = messages.begin();
    for (int i = 0; i < total; ++i)
    {
        for (; next != messages.end() && (*next).samplePosition <= i; ++next) midi ((*next).getMessage(), p);
        // The inputs share memory with the outputs, so both are read before anything is written.
        const double e = heard (external, i), c = heard (control, i);
        const auto y = (float) engine.next (p, e, c);
        for (int ch = 0; ch < out.getNumChannels(); ++ch) out.setSample (ch, i, y);
    }
    for (; next != messages.end(); ++next) midi ((*next).getMessage(), p);
    messages.clear();

    shownHz = (float) engine.shownFrequency(); shownDial = (float) engine.shownDial();
    shownMeter = (float) engine.shownMeter(); shownReduction = (float) engine.shownReduction();
}

void OscillatorProcessor::getStateInformation (MemoryBlock& block)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, block);
}

void OscillatorProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType())) state.replaceState (ValueTree::fromXml (*xml));
}

// Each preset starts from the default of every control and lists only what differs, as shown on the panel.
struct Preset { const char* name; std::vector<std::pair<const char*, double>> values; };
static const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all {
        { "Test tone", {} },
        { "Science fiction alarm", { { "dial", 700 }, { "modfreq", 5 }, { "deviation", 8 }, { "restart", 1 } } },
        { "Falling alarm", { { "dial", 900 }, { "modfreq", 4 }, { "deviation", 8 }, { "shape", 1 }, { "restart", 1 } } },
        { "Room warble", { { "dial", 500 }, { "modfreq", 7 }, { "deviation", 4 }, { "shape", 3 } } },
        { "One turn of the wrist", { { "dial", 60 }, { "scan", 1 }, { "scanto", 9000 }, { "scantime", 3 }, { "restart", 1 } } },
        { "Through zero", { { "dial", 110 }, { "modfreq", 2 }, { "deviation", 8 }, { "shape", 3 } } },
        { "Clicks near zero", { { "dial", 20 }, { "increment", -14 }, { "modfreq", 3 }, { "deviation", 1 } } },
        { "Sliding keys", { { "keys", 1 }, { "glide", 0.35 }, { "gate", 0.03 }, { "modfreq", 6 }, { "deviation", 1 }, { "shape", 2 } } },
        { "Ducked by the input", { { "dial", 440 }, { "compspeed", 3 } } },
        { "Shaken by the input", { { "dial", 600 }, { "modfreq", 1 }, { "deviation", 8 } } } };
    return all;
}
StringArray OscillatorProcessor::presetNames() { StringArray n; for (auto& p : presets()) n.add (p.name); return n; }
void OscillatorProcessor::usePreset (int index)
{
    if (! isPositiveAndBelow (index, (int) presets().size())) return;
    const auto& chosen = presets()[(size_t) index].values;
    for (auto* raw : getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (raw))
        {
            float v = p->getDefaultValue();
            for (auto& [id, plain] : chosen) if (p->getParameterID() == id) v = p->convertTo0to1 ((float) plain);
            if (std::abs (v - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
        }
}

AudioProcessorEditor* OscillatorProcessor::createEditor() { return new OscillatorEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OscillatorProcessor(); }

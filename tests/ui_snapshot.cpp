// Draws the window to a PNG, turns the dial with pretend mouse events, tries every preset and reports processing cost. Usage: ui_snapshot out.png [scale [on]]
#include "../plugin/Processor.h"
#include <cstdio>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> base (createPluginFilter());
    auto& p = static_cast<OscillatorProcessor&> (*base);
    AudioBuffer<float> b (jmax (p.getTotalNumInputChannels(), 2), 256);
    const auto names = OscillatorProcessor::presetNames();
    for (int k = names.size(); --k >= 0;)
    {
        p.usePreset (k == 0 ? 1 : k); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
        MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, 69, 1.0f), 0);
        float peak = 0; const auto t0 = Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 1875; ++i) { b.clear(); p.processBlock (b, m); peak = jmax (peak, b.getMagnitude (0, 256)); }
        if (k > 0) std::printf ("%-24s peak %.3f, CPU %.2f%% of one core at 48 kHz\n", names[k].toRawUTF8(), peak, (Time::getMillisecondCounterHiRes() - t0) / 100);
    }
    int failures = 0;
    {
        std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
        Component* dial = nullptr;
        for (auto* c : e->getChildComponent (0)->getChildren()) if (c->getTitle() == "Frequency") dial = c;
        if (dial == nullptr) { std::printf ("FAIL  no dial\n"); return 1; }
        auto hz = [&] { return p.state.getRawParameterValue ("dial")->load(); };
        auto expect = [&] (float want, const char* what) { const bool ok = std::abs (hz() / want - 1) < 0.01f; failures += ! ok; std::printf ("%s  %s: %.1f, want %.1f\n", ok ? "ok  " : "FAIL", what, hz(), want); };
        auto event = [&] (Point<float> at, int mods) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys (mods), 1, 0, 0, 0, 0, dial, dial, Time(), at, Time(), 1, true); };
        const auto centre = dial->getLocalBounds().toFloat().getCentre();
        auto place = [&] (float degrees) { return centre.getPointOnCircumference (100, degreesToRadians (degrees)); };
        auto drag = [&] (float from, float to, int mods) { dial->mouseDown (event (place (from), mods)); for (int i = 1; i <= 10; ++i) dial->mouseDrag (event (place (from + (to - from) * (float) i / 10), mods)); dial->mouseUp (event (place (to), mods)); };
        auto set = [&] (float v) { auto* q = p.state.getParameter ("dial"); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        // A third of the 220 degree scale is one decade.
        set (100); drag (-40, -40 + 220.0f / 3, ModifierKeys::leftButtonModifier); expect (1000, "dragged a third of the way round");
        set (100); drag (170, 170 + 220.0f / 3, ModifierKeys::leftButtonModifier); expect (1000, "the same across the foot of the dial");
        set (100); drag (-40, -40 + 220.0f / 3, ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier); expect (158.5f, "five times finer with Shift");
        set (15000); drag (0, 100, ModifierKeys::leftButtonModifier); expect (20000, "stops at the top");
        set (100); dial->mouseWheelMove (event (centre, 0), { 0, 1, false, false, false }); expect (141.3f, "the wheel");
        const auto words = p.state.getParameter ("scanto")->getText (p.state.getParameter ("scanto")->convertTo0to1 (12345.6f), 64); const bool ok = words == "12346"; failures += ! ok;
        std::printf ("%s  whole numbers are written whole: %s\n", ok ? "ok  " : "FAIL", words.toRawUTF8());
        p.usePreset (1);
    }
    if (argc > 1)
    {
        if (argc > 3)          // everything that has an "on", with the compressor working
        {
            for (auto* id : { "scan", "reference", "stop", "follow", "hum" }) p.state.getParameter (id)->setValueNotifyingHost (1);
            p.state.getParameter ("compspeed")->setValueNotifyingHost (1); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
            for (int i = 0; i < 400; ++i) { MidiBuffer m; for (int ch = 0; ch < b.getNumChannels(); ++ch) for (int s = 0; s < 256; ++s) b.setSample (ch, s, std::sin ((float) s * 0.196f)); if (i == 399) m.addEvent (MidiMessage::noteOn (1, 60, 1.0f), 0); p.processBlock (b, m); }
        }
        std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
        if (argc > 2) { const double s = String (argv[2]).getDoubleValue(); e->setSize (roundToInt (960 * s), roundToInt (800 * s)); }
        File f (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[1]))); f.deleteFile();
        FileOutputStream out (f); PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), out);
    }
    return failures;
}

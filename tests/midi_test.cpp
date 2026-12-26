// The keyboard, with every control left as it is when the plugin is first loaded. Usage: midi_test plugin.vst3 instrument|effect
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
using namespace juce;
struct Head : AudioPlayHead
{
    int64 at = 0; bool on = false;
    Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setTimeInSamples (at); p.setBpm (120.0); p.setPpqPosition ((double) at / 24000); p.setIsPlaying (on); return p; }
};
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init; if (argc < 3) return 2;
    const bool instrument = String (argv[2]) == "instrument"; int failures = 0; String error;
    VST3PluginFormat format; OwnedArray<PluginDescription> found; format.findAllTypesForFile (found, String::fromUTF8 (argv[1])); if (found.isEmpty()) return 1;
    const char* const names[] = { "as loaded", "side-chains on", "song playing", "all-notes-off alongside", "channel 10", "very soft key", "all-notes-off just after" };
    for (int mode = 0; mode < 7; ++mode)
    {
        auto p = format.createInstanceFromDescription (*found[0], 48000, 512, error); if (p == nullptr) return 1;
        Head head; head.on = mode == 2; p->setPlayHead (&head); if (mode == 1) p->enableAllBuses();
        p->setRateAndBufferSizeDetails (48000, 512); p->prepareToPlay (48000, 512);
        AudioBuffer<float> b (jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
        if (! std::isinf (p->getTailLengthSeconds())) { ++failures; std::printf ("FAIL  says that it stops without input\n"); }
        const int channel = mode == 4 ? 10 : 1; float before = 0, during = 0, after = 0, last = 0; int rising = 0;
        for (int k = 0; k < 300; ++k)
        {
            b.clear(); MidiBuffer m;
            if (k == 100) { if (mode == 3) m.addEvent (MidiMessage::allNotesOff (1), 0); m.addEvent (MidiMessage::noteOn (channel, 57, mode == 5 ? 0.01f : 0.8f), 20); }
            if (k == 200) { m.addEvent (MidiMessage::noteOff (channel, 57), 0); if (mode == 6) m.addEvent (MidiMessage::allNotesOff (1), 1); }
            p->processBlock (b, m); head.at += 512; const float x = b.getMagnitude (0, 0, 512);
            (k < 100 ? before : k < 200 ? during : after) = jmax (k < 100 ? before : k < 200 ? during : k > 202 ? after : 0.0f, k > 199 && k < 203 ? 0.0f : x);
            if (k >= 120 && k < 200) for (int s = 0; s < 512; ++s) { const float y = b.getSample (0, s); rising += last < 0 && y >= 0; last = y; }
        }
        const double hz = rising * 48000.0 / (80 * 512); const bool ok = std::abs (hz - 220) < 2 && during > 0.05f && (instrument ? before == 0 && after == 0 : before > 0.05f && after > 0.05f);
        failures += ! ok; std::printf ("%s  %-24s before %.3f, held %.3f at %.0f c/s, after %.3f\n", ok ? "ok  " : "FAIL", names[mode], before, during, hz, after);
        p->setPlayHead (nullptr); p->releaseResources();
    }
    std::printf ("\n%d failure(s)\n", failures); return failures != 0;
}

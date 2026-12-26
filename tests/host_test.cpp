// Loads a built VST3 through JUCE's plugin host. Usage: host_test plugin.vst3 instrument|effect
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
using namespace juce;

static int failures = 0;
static void check (bool ok, const String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}
struct Song : AudioPlayHead
{
    int64 at = 0; bool playing = true;
    Optional<PositionInfo> getPosition() const override
    { PositionInfo p; p.setTimeInSamples (at); p.setBpm (120.0); p.setPpqPosition ((double) at / 24000); p.setIsPlaying (playing); return p; }
};

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 3) return 2;
    const bool instrument = String (argv[2]) == "instrument";
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile (found, String::fromUTF8 (argv[1]));
    check (found.size() == 1, "scans");
    if (found.isEmpty()) return 1;
    check (found[0]->isInstrument == instrument, "is listed as an " + String (argv[2]));
    String error;
    auto plugin = format.createInstanceFromDescription (*found[0], 48000, 512, error);
    check (plugin != nullptr, "loads " + error);
    if (plugin == nullptr) return 1;
    check (plugin->getBusCount (true) == (instrument ? 2 : 1), "input buses: " + String (plugin->getBusCount (true)));
    auto parameter = [&] (const String& name) -> AudioProcessorParameter*
    {
        for (auto* p : plugin->getParameters()) if (p->getName (64) == name) return p;
        check (false, "parameter missing: " + name); return nullptr;
    };
    auto set = [&] (const String& name, float v) { if (auto* p = parameter (name)) p->setValue (v); };
    Song song; plugin->setPlayHead (&song);
    if (instrument) plugin->enableAllBuses();

    // Feeds each input bus its own steady level and returns the left output.
    auto play = [&] (int total, int block, std::array<float, 2> in, bool notes)
    {
        plugin->releaseResources(); plugin->setRateAndBufferSizeDetails (48000, 512); plugin->prepareToPlay (48000, 512);
        song.at = 0; std::vector<float> y;
        AudioBuffer<float> store (jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 512);
        while ((int) y.size() < total)
        {
            const int n = jmin (block, total - (int) y.size()); AudioBuffer<float> b (store.getArrayOfWritePointers(), store.getNumChannels(), n);
            b.clear(); MidiBuffer m;
            for (int bus = 0; bus < plugin->getBusCount (true); ++bus)
            { auto s = plugin->getBusBuffer (b, true, bus); for (int c = 0; c < s.getNumChannels(); ++c) FloatVectorOperations::fill (s.getWritePointer (c), in[(size_t) bus], n); }
            if (notes) for (int k = 0; k < 8; ++k)
            {
                const int on = 101 + k * 4001, off = on + 3001, start = (int) y.size();
                if (on >= start && on < start + n) m.addEvent (MidiMessage::noteOn (1, 60 + k, 1.0f), on - start);
                if (off >= start && off < start + n) m.addEvent (MidiMessage::noteOff (1, 60 + k), off - start);
            }
            plugin->processBlock (b, m);
            y.insert (y.end(), b.getReadPointer (0), b.getReadPointer (0) + n); song.at += n;
        }
        return y;
    };
    auto crossings = [] (const std::vector<float>& y, size_t from) { int n = 0; for (size_t i = from + 1; i < y.size(); ++i) n += y[i - 1] < 0 && y[i] >= 0; return (double) n * 48000 / (double) (y.size() - from); };
    auto peak = [] (const std::vector<float>& y, size_t from) { float m = 0; for (size_t i = from; i < y.size(); ++i) m = jmax (m, std::abs (y[i])); return m; };

    set ("Keyboard", 0.5f);
    const auto a = play (40000, 512, {}, true), b = play (40000, 512, {}, true), c = play (40000, 37, {}, true);
    check (peak (a, 0) > 0.07f && peak (a, 0) < 0.09f, "notes sound, at a safe level: " + String (peak (a, 0)));
    check (a[50] == 0 && a[3700] == 0, "and stop");
    check (a == b, "two renders are identical");
    float worst = 0; for (size_t i = 0; i < a.size(); ++i) worst = jmax (worst, std::abs (a[i] - c[i]));
    check (worst < 1e-6f, "block size makes no difference: " + String (worst, 9));

    set ("Keyboard", 0); check (std::abs (crossings (play (96000, 512, {}, false), 48000) - 1000) <= 1, "dial at 1000");
    set ("Modulation Frequency", 1.0f / 9); set ("Frequency Deviation", 1);
    double hz = crossings (play (96000, 512, { 1, 0 }, false), 48000); check (std::abs (hz - 1250) <= 1, "Ext. Mod. raises it to " + String (hz));
    set ("Modulation Frequency", 0);
    set ("Compressor Speed", 1);
    const auto ducked = play (96000, 512, { instrument ? 0.0f : 1.0f, 1 }, false);
    check (peak (ducked, 48000) < 0.001f && peak (ducked, 48000) > 0, "the compressor input turns it down: " + String (peak (ducked, 48000), 6));
    if (instrument) check (peak (play (96000, 512, { 1, 0 }, false), 48000) > 0.07f, "the two sockets are separate");
    set ("Compressor Speed", 0);

    // With the song stopped, and with it playing. While it plays, a change only arrives with the next block of sound, so one is run.
    for (bool run : { false, true })
    {
        MemoryBlock saved; song.playing = run; play (512, 512, {}, false);
        set ("Frequency Increment", 0.75f); if (run) play (512, 512, {}, false);
        plugin->getStateInformation (saved);
        set ("Frequency Increment", 0.25f); if (run) play (512, 512, {}, false);
        plugin->setStateInformation (saved.getData(), (int) saved.getSize());
        if (auto* p = parameter ("Frequency Increment"))
            check (std::abs (p->getValue() - 0.75f) < 0.001f, String ("settings are saved and restored, ") + (run ? "playing" : "stopped") + ": " + String (p->getValue(), 4));
    }
    plugin->setPlayHead (nullptr); plugin->releaseResources();
    std::printf ("\n%d failure(s)\n", failures);
    return failures != 0;
}

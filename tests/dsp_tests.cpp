// The oscillator against the figures in the 1022's instruction manual. Everything is measured from the sound itself unless it says otherwise.
#include "Engine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <string>
using namespace bfo;

static int failures = 0;
static void check (bool ok, const std::string& what, double got = 0, double want = 0)
{
    std::printf ("%s  %s  (got %.6g, want %.6g)\n", ok ? "ok  " : "FAIL", what.c_str(), got, want);
    if (! ok) ++failures;
}
static void near (double got, double want, double tol, const std::string& what) { check (std::abs (got - want) <= tol, what, got, want); }
static std::string num (double x) { char b[32]; std::snprintf (b, sizeof b, "%g", x); return b; }

using Signal = std::vector<double>;
static Signal run (Engine& e, const Params& p, double seconds, double sr, std::function<double (double)> in = {})
{
    Signal y ((size_t) std::llround (seconds * sr));
    for (size_t i = 0; i < y.size(); ++i) { const double x = in ? in ((double) i / sr) : 0.0; y[i] = e.next (p, x, x); }
    return y;
}
/** Size and phase of one frequency, with a Hann window. */
static std::complex<double> part (const Signal& y, size_t start, size_t n, double hz, double sr)
{
    std::complex<double> s;
    for (size_t i = 0; i < n; ++i)
        s += y[start + i] * (0.5 - 0.5 * std::cos (2 * pi * (double) i / (double) n)) * std::polar (1.0, -2 * pi * std::fmod (hz * (double) (start + i) / sr, 1.0));
    return s * (4.0 / (double) n);
}
/** Frequency from how far the phase moves between two halves. */
static double pitch (const Signal& y, double guess, double sr)
{
    const size_t n = y.size() / 2;
    const double turn = std::arg (part (y, n, n, guess, sr) / part (y, 0, n, guess, sr)) / (2 * pi);
    return guess + turn * sr / (double) n;
}
/** Frequency at every moment, for a tone well above the wobble: shifted down to zero, smoothed four times, and the turning of the phase read off. */
static Signal follow (const Signal& y, double centre, double sr)
{
    std::vector<std::complex<double>> z (y.size());
    for (size_t i = 0; i < y.size(); ++i) z[i] = y[i] * std::polar (1.0, -2 * pi * std::fmod (centre * (double) i / sr, 1.0));
    const size_t w = (size_t) std::llround (sr / (2 * centre) * 8);
    for (int pass = 0; pass < 4; ++pass)
    {
        std::complex<double> sum; auto out = z;
        for (size_t i = 0; i < z.size(); ++i) { sum += z[i]; if (i >= w) sum -= z[i - w]; out[i] = sum / (double) w; }
        z = out;
    }
    Signal f;
    for (size_t i = 6 * w; i < z.size(); ++i) f.push_back (centre + std::arg (z[i] / z[i - 1]) * sr / (2 * pi));
    return f;
}
static double largestStep (const Signal& y, size_t from = 1) { double m = 0; for (size_t i = from; i < y.size(); ++i) m = std::max (m, std::abs (y[i] - y[i - 1])); return m; }
/** A click is a sudden corner: the largest third difference. */
static double corner (const Signal& y) { double m = 0; for (size_t i = 3; i < y.size(); ++i) m = std::max (m, std::abs (y[i] - 3 * y[i - 1] + 3 * y[i - 2] - y[i - 3])); return m; }

int main()
{
    Params plain; plain.level = 1; plain.attenuator = 1;

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("-- pitch and distortion at %g\n", sr);
        for (double hz : { 20.0, 440.0, 1000.0, 15000.0, 20000.0 })
        {
            Engine e; e.prepare (sr); auto p = plain; p.dial = hz;
            near (pitch (run (e, p, 2, sr), hz + 0.1, sr), hz, 0.01, "dial at " + num (hz));
        }
        { Engine e; e.prepare (sr); auto p = plain; p.dial = 1000; p.increment = -37; near (pitch (run (e, p, 2, sr), 963.1, sr), 963, 0.01, "increment of -37"); }
        for (auto [hz, percent] : { std::pair { 20.0, 1.0 }, { 200.0, 0.1 }, { 2000.0, 0.1 } })
        {
            Engine e; e.prepare (sr); auto p = plain; p.dial = hz; const auto y = run (e, p, 2, sr);
            const double a = std::abs (part (y, 0, y.size(), hz, sr)), b = std::abs (part (y, 0, y.size(), 2 * hz, sr)), c = std::abs (part (y, 0, y.size(), 3 * hz, sr));
            near (100 * std::hypot (b, c) / a, percent, 0.2 * percent, "distortion % at " + num (hz));
        }
        { Engine e; e.prepare (sr); auto p = plain; p.dial = 15000; const auto y = run (e, p, 1, sr);
          double folded = 0; for (int k : { 2, 3 }) { double f = std::fmod (15000.0 * k, sr); if (15000.0 * k > sr / 2) { if (f > sr / 2) f = sr - f; folded = std::max (folded, std::abs (part (y, 0, y.size(), f, sr))); } }
          check (folded < 1e-5, "no harmonic folds back", folded, 0); }
    }

    const double sr = 48000;
    std::printf ("-- wobble\n");
    for (double d : deviations)
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 5000; p.source = Source::internal; p.shape = Shape::triangle; p.rate = 2.5; p.deviation = d;
        const auto f = follow (run (e, p, 1, sr), 5000, sr);
        const auto [lo, hi] = std::minmax_element (f.begin(), f.end());
        near ((*hi - *lo) / 2, d, 0.5 + 0.02 * d, "deviation of " + num (d) + " either way");
    }
    for (double r : wobbleRates)
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 5000; p.source = Source::internal; p.shape = Shape::sine; p.rate = r; p.deviation = 100;
        auto f = follow (run (e, p, 4, sr), 5000, sr); for (auto& x : f) x -= 5000;
        near (pitch (f, r * 1.01, sr), r, 0.01 * r, "wobbles " + num (r) + " times a second");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 5000; p.source = Source::internal; p.rate = 1; p.deviation = 250;
        const auto f = follow (run (e, p, 0.9, sr), 5000, sr);
        check (f[f.size() - 1] > f[f.size() / 2] && f[f.size() / 2] > f[0], "saw up climbs");
        p.shape = Shape::sawDown; e.reset(); const auto g = follow (run (e, p, 0.9, sr), 5000, sr);
        check (g[g.size() - 1] < g[g.size() / 2] && g[g.size() / 2] < g[0], "saw down falls");
    }
    {
        // The dial at 100 and 250 either way: down through zero and up again on the other side.
        Engine e; e.prepare (sr); auto p = plain; p.dial = 100; p.source = Source::internal; p.rate = 1; p.deviation = 250; p.shape = Shape::sawDown;
        double lo = 1e9, hi = -1e9; Signal y;
        for (int i = 0; i < 48000; ++i) { y.push_back (e.next (p, 0, 0)); lo = std::min (lo, e.shownFrequency()); hi = std::max (hi, e.shownFrequency()); }
        near (lo, -150, 0.1, "swings down to -150"); near (hi, 350, 0.1, "swings up to 350");
        check (largestStep (y) < 2 * pi * 350 / sr * 1.02, "passes through zero smoothly", largestStep (y), 2 * pi * 350 / sr);
        const Signal end (y.end() - 2400, y.end());                 // heard near 137 at the end, not stuck at zero
        near (std::abs (pitch (end, 137.5, sr)), 137.5, 3, "heard rising again past zero");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 5000; p.source = Source::external; p.deviation = 250;
        auto f = follow (run (e, p, 1, sr, [] (double) { return 1.0; }), 5000, sr);
        near (f.back(), 5250, 0.5, "full external signal gives +250");
        e.reset(); f = follow (run (e, p, 1, sr, [] (double) { return -1.0; }), 5000, sr);
        near (f.back(), 4750, 0.5, "and -250");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 4000; p.source = Source::external; p.deviation = 100; p.follow = true;
        near (follow (run (e, p, 1, sr, [] (double) { return 1.0; }), 4000, sr).back(), 4400, 1, "following the note, 100 at 4000 is a tenth");
    }

    std::printf ("-- compressor\n");
    for (double s : { 30.0, 100.0, 300.0, 1000.0 })
    {
        Engine e; e.prepare (sr); auto p = plain; p.compressorSpeed = s; p.dial = 1000;
        const auto y = run (e, p, 3, sr, [] (double t) { return t < 0.2 ? 0.0 : 1.0; });
        // Loudness in one-cycle steps; time taken from 10 to 40 dB down.
        double t10 = 0, t40 = 0;
        for (size_t i = 9600; i + 48 < y.size(); i += 48)
        {
            double pk = 0; for (size_t k = 0; k < 48; ++k) pk = std::max (pk, std::abs (y[i + k]));
            const double db = -20 * std::log10 (std::max (1e-9, pk));
            if (t10 == 0 && db >= 10) t10 = (double) i / sr; if (t40 == 0 && db >= 40) t40 = (double) i / sr;
        }
        near (30 / (t40 - t10), s, 0.08 * s, "speed in dB a second");
        const double floor = 20 * std::log10 (std::abs (part (y, y.size() - 4800, 4800, 1000, sr)));
        near (floor, -50, 0.5, "goes down by 50 dB");
    }
    { Engine e; e.prepare (sr); auto p = plain; p.compressorSpeed = 1000; const auto y = run (e, p, 1, sr, [] (double) { return 0.3; });
      near (std::abs (part (y, 24000, 24000, 1000, sr)), 1, 0.001, "a quiet signal does nothing"); }

    std::printf ("-- keys, stop and scan\n");
    {
        Engine e; e.prepare (sr); auto p = plain; p.keys = Keys::play;
        auto y = run (e, p, 0.1, sr); check (largestStep (y) == 0, "silent until a key is pressed");
        e.noteOn (69, p); y = run (e, p, 2, sr); near (pitch (y, 440.1, sr), 440, 0.01, "key 69 is 440");
        e.noteOn (57, p); y = run (e, p, 2, sr); near (pitch (y, 220.1, sr), 220, 0.01, "the last key wins");
        e.noteOff (57, p); y = run (e, p, 2, sr); near (pitch (y, 440.1, sr), 440, 0.01, "and gives way to the one still held");
        e.pitchBend (2); run (e, p, 0.2, sr); y = run (e, p, 2, sr); near (pitch (y, 493.8, sr), 440 * std::pow (2, 2 / 12.0), 0.01, "pitch bend"); e.pitchBend (0);
        e.noteOff (69, p); run (e, p, 0.1, sr); check (e.silent(), "stops when let go");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.keys = Keys::tune; p.dial = 1000; run (e, p, 0.1, sr); near (e.shownFrequency(), 1000, 0.01, "keys turn the dial: sounds before any key");
        e.noteOn (57, p); run (e, p, 0.1, sr); e.noteOff (57, p); run (e, p, 0.1, sr); near (e.shownFrequency(), 220, 0.01, "stays where a key put it");
        p.dial = 700; run (e, p, 0.2, sr); near (e.shownFrequency(), 700, 0.01, "a hand on the dial takes over again");
        e.noteOn (69, p); run (e, p, 0.1, sr); near (e.shownFrequency(), 440, 0.01, "and then a key");
    }
    {
        // Fast notes, compared with the corners that the steady tone has anyway.
        Engine e; e.prepare (sr); auto p = plain; p.keys = Keys::play; Signal y;
        for (int k = 0; k < 40; ++k) { const int n = 60 + (k * 7) % 12; e.noteOn (n, p); auto a = run (e, p, 0.03, sr); e.noteOff (n, p); auto b = run (e, p, 0.02, sr); y.insert (y.end(), a.begin(), a.end()); y.insert (y.end(), b.begin(), b.end()); }
        check (corner (y) < 0.004, "no clicks in fast notes", corner (y), 0.004);
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.keys = Keys::play; p.glide = 0.5;
        e.noteOn (45, p); run (e, p, 0.1, sr); e.noteOn (69, p); run (e, p, 0.25, sr);
        near (e.shownFrequency(), 220, 1, "half-way through a glide of two octaves");
        run (e, p, 0.26, sr); near (e.shownFrequency(), 440, 0.01, "glide arrives");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 100; p.scan = true; p.scanTo = 10000; p.scanSeconds = 1; p.scanMode = ScanMode::once;
        auto y = run (e, p, 0.5, sr); near (e.shownFrequency(), 1000, 1, "scan is logarithmic: half-way from 100 to 10,000 is 1000");
        check (corner (y) < 0.01, "a sweep has no clicks", corner (y), 0.01);
        run (e, p, 2, sr); near (e.shownFrequency(), 10000, 1, "once stops at the end");
        e.reset(); p.scanMode = ScanMode::thereAndBack; run (e, p, 2, sr); near (e.shownFrequency(), 100, 1, "there and back");
        e.reset(); p.scanMode = ScanMode::repeat; run (e, p, 1.5, sr); near (e.shownFrequency(), 1000, 1, "repeat starts again");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.dial = 300; run (e, p, 0.1, sr); p.stop = true; auto y = run (e, p, 0.1, sr);
        check (corner (y) < 0.004 && y.back() == 0, "Stop is a noiseless switch", corner (y), 0.004);
        p.stop = false; p.reference = true; run (e, p, 0.1, sr); near (e.shownFrequency(), 1000, 0, "1000 c/s reference");
    }
    {
        Engine e; e.prepare (sr); auto p = plain; p.stop = true; p.hum = true; const auto y = run (e, p, 1, sr);
        double s = 0; for (double v : y) s += v * v; near (10 * std::log10 (s / (double) y.size() * 2), -70, 1, "hum and noise, dB below full output");
    }
    {
        auto twice = [&] { Engine e; e.prepare (sr); auto p = plain; p.source = Source::internal; p.deviation = 250; p.hum = true; p.keys = Keys::play; e.noteOn (60, p); return run (e, p, 1, sr); };
        check (twice() == twice(), "the same every time");
        double top = 0; for (double v : twice()) top = std::max (top, std::abs (v)); check (top < 1.02, "never much above full scale", top, 1);
    }
    std::printf ("\n%d failure(s)\n", failures);
    return failures != 0;
}

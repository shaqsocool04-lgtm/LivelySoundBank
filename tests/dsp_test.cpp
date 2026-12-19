#include "../Source/DSP/Sampler.h"
#include <cstdio>
#include <chrono>
using namespace bb;

static int fails = 0;
static void check (const char* name, bool ok, const char* detail = "")
{
    std::printf ("%-58s %s  %s\n", name, ok ? "PASS" : "FAIL", detail);
    if (! ok) ++fails;
}

static const double SR = 48000;

// sound used in the tests: a sine of frequency f at sample rate sr, length seconds (optionally starts late)
static std::shared_ptr<SampleData> makeSine (double f, double seconds, double sr = SR, double silence = 0.0, float amp = 0.5f, bool stereo = false)
{
    auto s = std::make_shared<SampleData>();
    s->sr = sr; s->channels = stereo ? 2 : 1; s->length = (int) (seconds * sr); s->name = "test";
    s->ch[0].resize ((size_t) s->length);
    for (int i = 0; i < s->length; ++i)
    {
        const double t = (double) i / sr;
        s->ch[0][(size_t) i] = t < silence ? 0.f : (float) (amp * std::sin (2 * kPi * f * (t - silence)));
    }
    if (stereo) { s->ch[1] = s->ch[0]; for (auto& v : s->ch[1]) v *= -1.f; }
    return s;
}

// neutral = nothing but the sample itself
static SbParams neutral()
{
    SbParams p; p.envOn = false; p.sub = 0; p.depth = 0; p.dist = 0; p.punch = 0; p.floorLevel = 0; p.curve = 0;
    p.lowCutHz = 20; p.highCutHz = 20000; p.filterEnv = 0; p.lowBoostDb = 0; p.presenceDb = 0;
    p.outGainDb = 0; p.limiter = false; p.glide = 0; p.porta = 0; p.velSens = 0; p.pan = 0;
    p.keyTrack = true; p.root = 60; p.tune = 0; p.fine = 0; p.startFrac = 0; p.oneShot = false; p.mono = false;
    return p;
}

struct Rig
{
    SamplerEngine e; std::shared_ptr<SampleData> keep;
    Rig (std::shared_ptr<SampleData> s, const SbParams& p, double sr = SR) { e.prepare (sr); e.setParams (p); keep = s; e.setSample (keep.get()); e.setParams (p); }
    // renders n samples in blocks of 100 (odd size on purpose)
    void run (std::vector<float>& L, std::vector<float>& R, int n)
    {
        L.assign ((size_t) n, 0.f); R.assign ((size_t) n, 0.f);
        for (int i = 0; i < n; i += 100) { const int m = std::min (100, n - i); e.process (L.data() + i, R.data() + i, m); }
    }
};

static double goertzel (const std::vector<float>& x, double f, double sr, double t0, double t1)
{
    const size_t a = (size_t) (t0 * sr), b = std::min (x.size(), (size_t) (t1 * sr));
    double re = 0, im = 0;
    for (size_t i = a; i < b; ++i) { const double w = 2 * kPi * f * (double) i / sr; re += x[i] * std::cos (w); im -= x[i] * std::sin (w); }
    return 2.0 * std::sqrt (re * re + im * im) / (double) (b - a);
}

static double freqOf (const std::vector<float>& x, double sr, double t0, double t1)
{
    int n = 0; double first = -1, last = -1;
    for (size_t i = (size_t) (t0 * sr) + 1; i < (size_t) (t1 * sr) && i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + (-x[i - 1]) / (x[i] - x[i - 1]);
            if (first < 0) first = t;
            last = t; ++n;
        }
    return n >= 2 ? (n - 1) * sr / (last - first) : 0;
}

static double peakIn (const std::vector<float>& x, double t0, double t1, double sr = SR)
{
    float m = 0; for (size_t i = (size_t) (t0 * sr); i < (size_t) (t1 * sr) && i < x.size(); ++i) m = std::max (m, std::fabs (x[i])); return m;
}

int main()
{
    char d[200];
    std::vector<float> L, R;

    // 1. RAW: envelope off + neutral = bit-exact copy of the file at the root note
    {
        auto s = makeSine (100, 1.0, SR, 0, 0.7f, true);
        Rig r (s, neutral()); r.e.noteOn (60, 60, 1.f); r.run (L, R, 40000);
        double err = 0; for (int i = 0; i < 40000; ++i) err = std::max ({ err, (double) std::fabs (L[(size_t) i] - s->ch[0][(size_t) i]), (double) std::fabs (R[(size_t) i] - s->ch[1][(size_t) i]) });
        std::snprintf (d, sizeof d, "max error %.2e", err);
        check ("raw playback is a bit-exact copy of the file", err == 0.0, d);
    }

    // 2. pitch follows the MIDI note (octave up = double speed), key track off ignores it
    {
        auto s = makeSine (200, 2.0);
        { Rig r (s, neutral()); r.e.noteOn (72, 72, 1.f); r.run (L, R, 48000); const double f = freqOf (L, SR, 0.05, 0.9);
          std::snprintf (d, sizeof d, "%.1f Hz (want 400)", f); check ("note +12 plays one octave higher", std::fabs (f / 400 - 1) < 0.01, d); }
        { Rig r (s, neutral()); r.e.noteOn (48, 48, 1.f); r.run (L, R, 48000); const double f = freqOf (L, SR, 0.05, 0.9);
          std::snprintf (d, sizeof d, "%.1f Hz (want 100)", f); check ("note -12 plays one octave lower", std::fabs (f / 100 - 1) < 0.01, d); }
        { auto p = neutral(); p.keyTrack = false; Rig r (s, p); r.e.noteOn (80, 80, 1.f); r.run (L, R, 48000); const double f = freqOf (L, SR, 0.05, 0.9);
          std::snprintf (d, sizeof d, "%.1f Hz (want 200)", f); check ("Key Track off: every note plays the original pitch", std::fabs (f / 200 - 1) < 0.01, d); }
        { auto p = neutral(); p.root = 48; Rig r (s, p); r.e.noteOn (48, 48, 1.f); r.run (L, R, 48000); const double f = freqOf (L, SR, 0.05, 0.9);
          std::snprintf (d, sizeof d, "%.1f Hz (want 200)", f); check ("Root note: playing the root gives the original pitch", std::fabs (f / 200 - 1) < 0.01, d); }
        { auto p = neutral(); p.tune = 7; p.fine = 0; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 48000); const double f = freqOf (L, SR, 0.05, 0.9);
          std::snprintf (d, sizeof d, "%.1f Hz (want %.1f)", f, 200 * std::pow (2.0, 7 / 12.0)); check ("Tune shifts in semitones", std::fabs (f / (200 * std::pow (2.0, 7 / 12.0)) - 1) < 0.01, d); }
    }

    // 3. sample-rate conversion keeps the pitch
    {
        auto s = makeSine (200, 1.5, 44100.0);
        Rig r (s, neutral()); r.e.noteOn (60, 60, 1.f); r.run (L, R, 48000);
        const double f = freqOf (L, SR, 0.05, 0.9);
        std::snprintf (d, sizeof d, "%.2f Hz (want 200)", f);
        check ("44.1 kHz file in a 48 kHz project keeps its pitch", std::fabs (f / 200 - 1) < 0.003, d);
    }

    // 4. start point skips the quiet lead-in
    {
        auto s = makeSine (200, 1.0, SR, 0.3);
        { Rig r (s, neutral()); r.e.noteOn (60, 60, 1.f); r.run (L, R, 24000);
          std::snprintf (d, sizeof d, "first 0.25 s peak %.4f", peakIn (L, 0, 0.25)); check ("without Start the late sound is late", peakIn (L, 0, 0.25) < 1e-6, d); }
        { auto p = neutral(); p.startFrac = 0.3f; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 24000);
          std::snprintf (d, sizeof d, "first 20 ms peak %.3f", peakIn (L, 0, 0.02)); check ("Start = 30% begins on the sound at once", peakIn (L, 0, 0.02) > 0.2, d); }
    }

    // 5. envelope ON shapes, OFF is raw
    {
        auto s = makeSine (100, 3.0, SR, 0, 0.8f);
        SbParams p = neutral(); p.envOn = true; p.depth = 1; p.attack = 0.02f; p.hold = 0; p.decay = 0.1f; p.sustain = 0.5f; p.release = 0.05f;
        { Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 96000);
          const double early = peakIn (L, 0.02, 0.04), sust = peakIn (L, 0.7, 1.2);
          std::snprintf (d, sizeof d, "early %.3f sustain %.3f (want 0.40)", early, sust);
          check ("envelope ON: decays to the Sustain level", early > 0.6 && std::fabs (sust - 0.4) < 0.04, d); }
        { p.envOn = false; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 96000);
          const double sust = peakIn (L, 0.7, 1.2); std::snprintf (d, sizeof d, "sustain %.3f (want 0.80)", sust);
          check ("envelope OFF: same settings leave the sound untouched", std::fabs (sust - 0.8) < 0.01, d); }
    }

    // 6. note off: env ON releases, env OFF fades in 8 ms, one-shot ignores it
    {
        auto s = makeSine (100, 3.0, SR, 0, 0.8f);
        SbParams p = neutral(); p.envOn = true; p.depth = 1; p.attack = 0.005f; p.hold = 0; p.decay = 0.05f; p.sustain = 1.f; p.release = 0.05f;
        { Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 24000); r.e.noteOff (60); r.run (L, R, 48000);
          std::snprintf (d, sizeof d, "after release %.5f", peakIn (L, 0.5, 0.9)); check ("note-off releases the envelope", peakIn (L, 0.5, 0.9) < 1e-3, d); }
        { p.envOn = false; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 24000); r.e.noteOff (60); r.run (L, R, 48000);
          std::snprintf (d, sizeof d, "after note-off %.5f", peakIn (L, 0.05, 0.9)); check ("envelope OFF: note-off ends it with a short fade", peakIn (L, 0.05, 0.9) < 1e-4, d); }
        { p.envOn = false; p.oneShot = true; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 24000); r.e.noteOff (60); r.run (L, R, 48000);
          std::snprintf (d, sizeof d, "peak 0.2-0.5 s after note-off %.3f", peakIn (L, 0.1, 0.4)); check ("One-Shot: note-off is ignored", peakIn (L, 0.1, 0.4) > 0.7, d); }
        { p.envOn = true; p.oneShot = true; p.sustain = 1.f; auto s2 = makeSine (100, 0.3); Rig r (s2, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 48000);
          check ("One-Shot with envelope: voice ends when the sound ends", r.e.isIdle()); }
    }

    // 7. polyphony, stealing, same-key choke
    {
        auto s = makeSine (150, 2.0, SR, 0, 0.1f);
        { Rig r (s, neutral()); r.e.noteOn (60, 60, 1.f); r.e.noteOn (60 + 12, 72, 1.f); r.run (L, R, 24000);
          const double a = goertzel (L, 150, SR, 0.1, 0.4), b = goertzel (L, 300, SR, 0.1, 0.4);
          std::snprintf (d, sizeof d, "150 Hz %.3f  300 Hz %.3f", a, b); check ("two keys at once = two voices", a > 0.04 && b > 0.04, d); }
        { Rig r (s, neutral()); for (int i = 0; i < 30; ++i) r.e.noteOn (40 + i, 40 + i, 1.f); r.run (L, R, 4800);
          bool fin = true; for (float v : L) if (! std::isfinite (v)) fin = false; check ("30 keys at once (more than 8 voices) stays stable", fin); }
        { auto p = neutral(); Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 2400); r.e.noteOn (60, 60, 1.f); r.run (L, R, 2400); r.run (L, R, 4800);
          int act = 0; (void) act; check ("same key again cuts the old one (still sounding once)", peakIn (L, 0.01, 0.09) < 0.1 * 1.2, ""); }
    }

    // 8. mono mode: legato slides, no restart
    {
        auto s = makeSine (100, 3.0);
        auto p = neutral(); p.mono = true; p.porta = 0.2f;
        Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 24000);
        r.e.noteOn (72, 72, 1.f);                       // legato: slide up an octave
        std::vector<float> A, B; r.run (A, B, 4800);    // the first 100 ms of the slide
        const double mid = freqOf (A, SR, 0.0, 0.1);
        r.run (A, B, 48000); const double end = freqOf (A, SR, 0.5, 0.95);
        std::snprintf (d, sizeof d, "slide %.1f Hz, end %.1f Hz", mid, end);
        check ("Mono: legato note slides instead of jumping", mid > 105 && mid < 190 && std::fabs (end / 200 - 1) < 0.02, d);
        r.e.noteOff (72); r.run (A, B, 4800);           // back to first key still held? it was released before -> voice continues until last up
        r.e.noteOff (60); r.run (A, B, 24000);
        check ("Mono: all keys up ends the sound", peakIn (A, 0.3, 0.5) < 1e-4);
    }

    // 9. glide drops the pitch onto the note
    {
        auto s = makeSine (100, 2.0);
        auto p = neutral(); p.glide = 12.f; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 48000);
        const double fe = freqOf (L, SR, 0.0, 0.05), fl = freqOf (L, SR, 0.6, 0.95);
        std::snprintf (d, sizeof d, "early %.1f Hz, late %.1f Hz", fe, fl);
        check ("Glide: pitch falls from above onto the note", fe > fl * 1.3 && std::fabs (fl / 100 - 1) < 0.02, d);
    }

    // 10. velocity
    {
        auto s = makeSine (100, 1.0, SR, 0, 0.8f);
        auto p = neutral(); p.velSens = 1.f; Rig r (s, p); r.e.noteOn (60, 60, 0.5f); r.run (L, R, 4800);
        std::snprintf (d, sizeof d, "peak %.3f (want 0.40)", peakIn (L, 0.01, 0.1)); check ("Velocity sensitivity scales the level", std::fabs (peakIn (L, 0.01, 0.1) - 0.4) < 0.02, d);
        p.velSens = 0.f; Rig r2 (s, p); r2.e.noteOn (60, 60, 0.5f); r2.run (L, R, 4800);
        std::snprintf (d, sizeof d, "peak %.3f (want 0.80)", peakIn (L, 0.01, 0.1)); check ("Velocity sensitivity 0 = always full level", std::fabs (peakIn (L, 0.01, 0.1) - 0.8) < 0.02, d);
    }

    // 11. sub layer follows the note
    {
        auto s = makeSine (200, 2.0, SR, 0, 0.0001f);
        auto p = neutral(); p.sub = 1.f; p.subOct = 1; p.root = 60; Rig r (s, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 48000);
        const double f = freqOf (L, SR, 0.2, 0.9); const double lvl = goertzel (L, 130.8128, SR, 0.2, 0.9);
        std::snprintf (d, sizeof d, "%.2f Hz (want 130.81), level %.2f", f, lvl);
        check ("Sub layer plays one octave under the note", std::fabs (f / 130.8128 - 1) < 0.01 && lvl > 0.5, d);
    }

    // 12. tone, distortion, limiter, pan
    {
        auto s = makeSine (50, 2.0, SR, 0, 0.5f);
        auto level = [&] (SbParams p, double f) { auto q = makeSine (f, 1.5, SR, 0, 0.3f); Rig r (q, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 60000); return 20 * std::log10 (goertzel (L, f, SR, 0.5, 1.2) / 0.3); };
        auto p = neutral(); p.lowCutHz = 200; check ("Low Cut removes bass", level (p, 50) < -10);
        p = neutral(); p.highCutHz = 500; check ("High Cut removes treble", level (p, 4000) < -10);
        p = neutral(); p.lowBoostDb = 6; const double lb = level (p, 40); std::snprintf (d, sizeof d, "+%.1f dB", lb); check ("Low Boost lifts the bass", std::fabs (lb - 6) < 1.5, d);
        p = neutral(); p.dist = 0.7f; { auto q = makeSine (100, 1.0, SR, 0, 0.5f); Rig r (q, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 40000);
          check ("Dist adds harmonics", goertzel (L, 300, SR, 0.3, 0.8) > 0.02); }
        p = neutral(); p.limiter = true; p.outGainDb = 12; { auto q = makeSine (100, 1.0, SR, 0, 0.9f); Rig r (q, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 40000);
          check ("limiter keeps output under 1.0", peakIn (L, 0, 0.8) <= 1.0); }
        p = neutral(); p.pan = 1.f; { auto q = makeSine (100, 1.0, SR, 0, 0.5f); Rig r (q, p); r.e.noteOn (60, 60, 1.f); r.run (L, R, 20000);
          check ("Pan hard right silences the left side", peakIn (L, 0.1, 0.4) < 1e-6 && peakIn (R, 0.1, 0.4) > 0.4); }
    }

    // 13. extreme settings stay finite
    {
        std::vector<float> n; auto s = std::make_shared<SampleData>(); s->length = (int) (2 * SR); s->sr = SR; s->channels = 1; s->ch[0].resize ((size_t) s->length);
        unsigned u = 1; for (auto& v : s->ch[0]) { u = u * 1664525u + 1013904223u; v = ((float) (u >> 8) / 16777216.f - 0.5f) * 1.5f; }
        SbParams e; e.envOn = true; e.depth = 1; e.sub = 1; e.dist = 1; e.punch = 1; e.curve = 1; e.filterEnv = 1; e.highCutHz = 3000; e.lowCutHz = 300;
        e.lowBoostDb = 12; e.presenceDb = 12; e.limiter = true; e.distType = 2; e.glide = 24; e.porta = 0.5f; e.mono = true; e.tune = 24; e.fine = 50;
        Rig r (s, e); bool ok = true; float mx = 0;
        for (int k = 0; k < 40; ++k) { r.e.noteOn (30 + k, 30 + k, 1.f); r.run (L, R, 2000); if (k % 3 == 0) r.e.noteOff (30 + k); for (float v : L) { if (! std::isfinite (v)) ok = false; mx = std::max (mx, std::fabs (v)); } }
        std::snprintf (d, sizeof d, "peak %.3f", mx); check ("extreme settings stay finite and limited", ok && mx <= 1.0001f, d);
    }

    // 14. no sound loaded: silence, no crash
    {
        SamplerEngine e; e.prepare (SR); e.setParams (neutral()); e.noteOn (60, 60, 1.f);
        std::vector<float> a (512), b (512); e.process (a.data(), b.data(), 512);
        float m = 0; for (float v : a) m = std::max (m, std::fabs (v)); check ("no sound loaded = silence", m == 0.f && e.isIdle());
    }

    // 15. UI curve and export render
    {
        std::vector<float> a, pc; float T; SbParams p = neutral(); p.envOn = true; p.depth = 1; envelopeCurve (p, 300, a, pc, T);
        std::snprintf (d, sizeof d, "T = %.2f s", T); check ("UI envelope curve valid", a.size() == 300 && T > 0.2f && a.back() < 0.05f, d);
        auto s = makeSine (60, 1.0, SR, 0, 0.7f); std::vector<float> l, r;
        auto q = neutral(); q.oneShot = true; renderNote (s.get(), q, 0.5f, SR, l, r);
        double err = 0; for (size_t i = 0; i < 48000 && i < l.size(); ++i) err = std::max (err, (double) std::fabs (l[i] - s->ch[0][i]));
        std::snprintf (d, sizeof d, "%zu samples, max error %.1e", l.size(), err);
        check ("export render of a raw sound equals the file", l.size() >= 48000 && l.size() < 48000 + 2000 && err == 0.0, d);
    }

    // 16. CPU
    {
        auto s = makeSine (60, 10.0, SR, 0, 0.6f);
        SbParams p = neutral(); p.envOn = true; p.depth = 1; p.sub = 0.7f; p.dist = 0.3f; p.lowBoostDb = 3; p.highCutHz = 8000; p.filterEnv = 0.5f; p.sustain = 1.f;
        Rig r (s, p); for (int i = 0; i < 8; ++i) r.e.noteOn (40 + i, 40 + i, 1.f);
        std::vector<float> a (512), b (512);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (10 * SR / 512); ++i) r.e.process (a.data(), b.data(), 512);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::snprintf (d, sizeof d, "10 s of 8 voices in %.3f s (%.1f%% of one core)", sec, sec * 10);
        check ("CPU use is small", sec < 2.0, d);
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}

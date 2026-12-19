#pragma once
#include "Envelope.h"
#include "Filters.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace bb
{
// A loaded sound, kept exactly as it was in the file (no processing at load time).
struct SampleData
{
    std::vector<float> ch[2];
    int channels = 1;
    double sr = 44100.0;
    int length = 0;
    std::string name;
    const float* left()  const { return ch[0].data(); }
    const float* right() const { return ch[channels > 1 ? 1 : 0].data(); }
};

struct SbParams
{
    // ---- sound ----
    bool  envOn    = true;     // false = the sample plays exactly as recorded
    bool  oneShot  = false;    // ignore note-off, play the whole sample
    bool  mono     = false;    // one voice, legato notes slide (Porta)
    bool  keyTrack = true;     // repitch with the MIDI note
    int   root     = 60;       // MIDI note at which the sample plays at its original pitch
    float tune     = 0.f;      // semitones
    float fine     = 0.f;      // cents
    float velSens  = 0.f;      // 0..1
    float startFrac = 0.f;     // 0..1 of the sample length where playback starts
    // ---- envelope ----
    int   wave    = 0;         // waveform of the optional sub layer: 0 sine, 1 triangle, 2 saw, 3 square
    float sub     = 0.f;       // 0..1 level of the synthesised sub layer
    int   subOct  = 1;         // 0: same pitch, 1: one octave down, 2: two octaves down
    float attack  = 0.002f;    // s
    float hold    = 0.01f;     // s
    float decay   = 0.5f;      // s
    float sustain = 0.3f;      // 0..1
    float release = 0.1f;      // s
    float dist    = 0.f;       // 0..1
    float porta   = 0.f;       // s (mono mode)
    float glide   = 0.f;       // semitones the pitch starts above and falls from
    // ---- shape ----
    float depth      = 1.f;
    float floorLevel = 0.f;
    float curve      = 0.f;
    float punch      = 0.f;
    // ---- tone ----
    float lowCutHz   = 20.f;
    float highCutHz  = 20000.f;
    float filterEnv  = 0.f;
    float lowBoostDb = 0.f;
    float presenceDb = 0.f;
    int   distType   = 0;      // 0 soft, 1 hard, 2 fold
    // ---- output ----
    float outGainDb  = 0.f;
    float pan        = 0.f;    // -1..1
    bool  limiter    = false;
};

// Gain applied to the audio for a given envelope level.
inline float shapeGain (const SbParams& p, float env, float punchEnv)
{
    float e = std::max (env, 0.f);
    if (std::fabs (p.curve) > 0.001f) e = std::pow (e, std::pow (2.f, p.curve * 1.5f));
    float g = p.floorLevel + (1.f - p.floorLevel) * e;
    g = 1.f + p.depth * (g - 1.f);
    return g * (1.f + p.punch * 1.5f * punchEnv);
}

// Envelope shape for the UI: final gain (can exceed 1 with Punch) and the pitch-drop curve.
inline void envelopeCurve (const SbParams& p, int points, std::vector<float>& amp, std::vector<float>& pitch, float& totalSeconds)
{
    const double simSr = 4000.0;
    Envelope e; e.prepare (simSr); e.setTimes (p.attack, p.hold, p.decay, p.sustain, p.release);
    const float gate = p.attack + p.hold + p.decay + (p.sustain > 0.02f ? 0.25f + 0.2f * p.sustain : 0.f);
    totalSeconds = gate + std::min (p.release * 1.15f, 4.f) + 0.02f;
    const int n = std::max (8, (int) (totalSeconds * simSr));
    std::vector<float> a ((size_t) n);
    e.gateOn();
    const int gateN = (int) (gate * simSr);
    for (int i = 0; i < n; ++i) { if (i == gateN) e.gateOff(); a[(size_t) i] = e.next(); }
    amp.assign ((size_t) points, 0.f); pitch.assign ((size_t) points, 0.f);
    for (int k = 0; k < points; ++k)
    {
        const float t = totalSeconds * (float) k / (float) (points - 1);
        amp[(size_t) k] = shapeGain (p, a[(size_t) std::min (n - 1, (int) (t * simSr))], std::exp (-t / 0.04f));
        pitch[(size_t) k] = std::exp (-t / 0.06f);
    }
}

// ---------------------------------------------------------------------------
class SamplerEngine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int previewId = 255;     // note id used by the PlayBack button

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& v : voices) v.env.prepare (sr);
        glideCoef  = std::exp (-1.f / (float) (0.06 * sr));
        punchCoef  = std::exp (-1.f / (float) (0.04 * sr));
        fadeStep   = 1.f / (float) (0.008 * sr);
        chokeStep  = 1.f / (float) (0.005 * sr);
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = Voice();
        for (auto& v : voices) v.env.prepare (sr);
        monoVoice = -1; stackN = 0; ageCounter = 0; bend = 0.f;
        for (auto& b : hp) b.reset();
        for (auto& b : lowShelf) b.reset();
        for (auto& b : presShelf) b.reset();
        for (auto& b : lpf) b.reset();
        ctrlCount = 0;
        levelDb.store (-120.f); playFrac.store (-1.f); heldCount.store (0);
        setParams (p);
    }

    // call from the audio thread only; the sample must outlive its use
    void setSample (const SampleData* s) { sample = s; srRatio = s != nullptr ? s->sr / sr : 1.0; killAll(); }
    const SampleData* getSample() const { return sample; }

    void setParams (const SbParams& np)
    {
        p = np;
        for (auto& v : voices) v.env.setTimes (p.attack, p.hold, p.decay, p.sustain, p.release);
        outGain = dbToLin (p.outGainDb);
        drive = 1.f + 29.f * p.dist * p.dist; driveNorm = 1.f / std::tanh (drive);
        portaCoef = p.porta <= 0.0005f ? 1.f : 1.f - std::exp (-1.f / (float) (p.porta * sr));
        srRatio = sample != nullptr ? sample->sr / sr : 1.0;

        useHP = p.lowCutHz > 21.f;
        useLS = std::fabs (p.lowBoostDb) > 0.05f;
        usePS = std::fabs (p.presenceDb) > 0.05f;
        useLP = p.highCutHz < 19000.f || p.filterEnv > 0.001f;
        if (useHP) for (auto& b : hp) { float z1 = b.z1, z2 = b.z2; b.setHighpass (sr, p.lowCutHz); b.z1 = z1; b.z2 = z2; }
        if (useLS) for (auto& b : lowShelf) { float z1 = b.z1, z2 = b.z2; b.setLowShelf (sr, 70.0, p.lowBoostDb); b.z1 = z1; b.z2 = z2; }
        if (usePS) for (auto& b : presShelf) { float z1 = b.z1, z2 = b.z2; b.setHighShelf (sr, 3500.0, p.presenceDb); b.z1 = z1; b.z2 = z2; }
        if (useLP && p.filterEnv <= 0.001f) for (auto& b : lpf) { float z1 = b.z1, z2 = b.z2; b.setLowpass (sr, p.highCutHz); b.z1 = z1; b.z2 = z2; }
    }

    void setPitchBend (float semitones) { bend = semitones; }

    // id identifies the key (for note-off); pitch is the MIDI note number to play (usually the same)
    void noteOn (int id, float pitch, float velocity)
    {
        noteCount.fetch_add (1);
        if (p.mono)
        {
            if (monoVoice >= 0 && voices[monoVoice].active && voices[monoVoice].held)      // legato: slide, don't restart
            {
                pushStack (id, pitch);
                voices[monoVoice].id = id; voices[monoVoice].targetSemi = pitch;
                return;
            }
            for (auto& v : voices) if (v.active) v.choking = true;
            stackN = 0; pushStack (id, pitch);
            monoVoice = startVoice (id, pitch, velocity);
        }
        else
        {
            for (auto& v : voices) if (v.active && v.id == id) v.choking = true;          // same key again: cut the old one
            startVoice (id, pitch, velocity);
        }
    }

    void noteOff (int id)
    {
        if (p.mono)
        {
            int k = -1;
            for (int i = 0; i < stackN; ++i) if (stack[i].id == id) k = i;
            if (k < 0) return;
            for (int i = k; i < stackN - 1; ++i) stack[i] = stack[i + 1];
            --stackN;
            if (monoVoice < 0 || ! voices[monoVoice].active) return;
            if (stackN > 0) { voices[monoVoice].id = stack[stackN - 1].id; voices[monoVoice].targetSemi = stack[stackN - 1].pitch; }
            else release (voices[monoVoice]);
            return;
        }
        for (auto& v : voices) if (v.active && v.held && v.id == id) release (v);
    }

    void allNotesOff() { for (auto& v : voices) if (v.active) v.choking = true; stackN = 0; }
    void killAll() { for (auto& v : voices) v.active = false; monoVoice = -1; stackN = 0; }
    bool isIdle() const { for (auto& v : voices) if (v.active) return false; return true; }

    float    getOutputLevelDb() const { return levelDb.load(); }
    float    getPlayFraction() const { return playFrac.load(); }
    int      getHeldCount() const { return heldCount.load(); }
    uint32_t getNoteCount() const { return noteCount.load(); }

    // Writes (does not add to) the output. outR may be null for a mono output.
    void process (float* outL, float* outR, int n)
    {
        float blockMax = 0.f;
        const SampleData* smp = sample;
        const int len = smp != nullptr ? smp->length : 0;
        const float* dl = len > 0 ? smp->left() : nullptr;
        const float* dr = len > 0 ? smp->right() : nullptr;
        const float velSens = p.velSens;

        for (int i = 0; i < n; ++i)
        {
            float mL = 0.f, mR = 0.f, maxEnv = 0.f;
            for (int vi = 0; vi < maxVoices; ++vi)
            {
                Voice& v = voices[vi];
                if (! v.active) continue;

                if (v.semi != v.targetSemi)
                {
                    v.semi += (v.targetSemi - v.semi) * portaCoef;
                    if (std::fabs (v.targetSemi - v.semi) < 1e-4f) v.semi = v.targetSemi;
                }
                v.glideEnv *= glideCoef;
                const float common = bend + p.tune + p.fine * 0.01f + p.glide * v.glideEnv;
                const float offs = (p.keyTrack ? v.semi - (float) p.root : 0.f) + common;

                float sL = 0.f, sR = 0.f;
                if (! v.sampleDone)
                {
                    const int i0 = (int) v.pos;
                    if (dl == nullptr || i0 >= len)
                    {
                        v.sampleDone = true;
                        if (p.oneShot && v.held) { v.held = false; v.env.gateOff(); }
                    }
                    else
                    {
                        const float f = (float) (v.pos - (double) i0);
                        sL = hermite (dl, len, i0, f);
                        sR = dr == dl ? sL : hermite (dr, len, i0, f);
                        v.pos += srRatio * (offs == 0.f ? 1.0 : std::exp2 ((double) offs / 12.0));
                    }
                }

                float sub = 0.f;
                if (p.sub > 0.001f)
                {
                    const float base = p.keyTrack ? v.semi : (float) p.root;
                    const float hz = midiToHz ((double) (base - 12.f * (float) p.subOct + common));
                    v.subPh += (double) hz / sr; if (v.subPh >= 1.0) v.subPh -= 1.0;
                    sub = oscillator (p.wave, (float) v.subPh, hz / (float) sr) * p.sub * 0.7f;
                }

                float g;
                bool end = false;
                if (p.envOn)
                {
                    v.punchEnv *= punchCoef;
                    const float lvl = v.env.next();
                    maxEnv = std::max (maxEnv, lvl);
                    g = shapeGain (p, lvl, v.punchEnv);
                    if (! v.env.active()) end = true;
                }
                else
                {
                    g = v.fade;
                    if (v.releasing) { v.fade -= fadeStep; if (v.fade <= 0.f) end = true; }
                    maxEnv = 1.f;
                }
                if (v.choking) { v.choke -= chokeStep; g *= std::max (0.f, v.choke); if (v.choke <= 0.f) end = true; }
                g *= (1.f - velSens) + velSens * v.vel;

                mL += (sL + sub) * g; mR += (sR + sub) * g;
                if (v.sampleDone && (p.sub <= 0.001f || p.oneShot)) end = true;
                if (end) { v.active = false; if (monoVoice == vi) monoVoice = -1; }
            }

            // filter envelope: low-pass cutoff follows the loudest voice (control rate)
            if (p.filterEnv > 0.001f && (++ctrlCount & 15) == 0)
            {
                const float oct = (1.f - std::min (maxEnv, 1.f)) * p.filterEnv * 6.f;
                const double fc = std::max (40.0, (double) p.highCutHz * std::pow (2.0, -(double) oct));
                lpf[0].setLowpass (sr, fc); lpf[1].copyCoefs (lpf[0]);
            }

            float y[2] = { mL, mR };
            for (int c = 0; c < 2; ++c)
            {
                float s = y[c];
                if (p.dist > 0.001f) s = distort (s);
                if (useHP) s = hp[c].process (s);
                if (useLS) s = lowShelf[c].process (s);
                if (usePS) s = presShelf[c].process (s);
                if (useLP) s = lpf[c].process (s);
                s *= outGain;
                if (p.limiter) s = softLimit (s);
                y[c] = s;
            }
            if (p.pan != 0.f) { if (p.pan > 0.f) y[0] *= 1.f - p.pan; else y[1] *= 1.f + p.pan; }
            blockMax = std::max (blockMax, std::max (std::fabs (y[0]), std::fabs (y[1])));
            if (outR != nullptr) { outL[i] = y[0]; outR[i] = y[1]; }
            else outL[i] = 0.5f * (y[0] + y[1]);
        }

        levelDb.store (blockMax > 1e-6f ? 20.f * std::log10 (blockMax) : -120.f);
        float frac = -1.f; uint64_t best = 0; int held = 0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            if (v.held) ++held;
            if (len > 0 && v.age >= best) { best = v.age; frac = (float) (v.pos / (double) len); }
        }
        playFrac.store (frac); heldCount.store (held);
    }

private:
    struct Voice
    {
        bool active = false, held = false, sampleDone = false, choking = false, releasing = false;
        int id = 0; float vel = 1.f;
        double pos = 0.0;
        float semi = 60.f, targetSemi = 60.f;
        Envelope env;
        float glideEnv = 0.f, punchEnv = 0.f, fade = 1.f, choke = 1.f;
        double subPh = 0.0;
        uint64_t age = 0;
    };
    struct Key { int id; float pitch; };

    static float hermite (const float* d, int len, int i, float f)
    {
        auto at = [&] (int k) { return (k < 0 || k >= len) ? 0.f : d[k]; };
        const float y0 = at (i - 1), y1 = d[i], y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    int startVoice (int id, float pitch, float vel)
    {
        int idx = -1;
        for (int i = 0; i < maxVoices; ++i) if (! voices[i].active) { idx = i; break; }
        if (idx < 0)                                       // steal: cutting > released > oldest
        {
            auto score = [&] (const Voice& v) { return (v.choking ? 0 : v.held ? 2 : 1); };
            idx = 0;
            for (int i = 1; i < maxVoices; ++i)
            {
                const int a = score (voices[i]), b = score (voices[idx]);
                if (a < b || (a == b && voices[i].age < voices[idx].age)) idx = i;
            }
        }
        Voice& v = voices[idx];
        v.active = true; v.held = true; v.sampleDone = (sample == nullptr || sample->length <= 0);
        v.choking = false; v.releasing = false; v.id = id; v.vel = std::min (std::max (vel, 0.f), 1.f);
        const int len = sample != nullptr ? sample->length : 0;
        v.pos = (double) (int) (std::min (std::max (p.startFrac, 0.f), 1.f) * (float) len);
        if (len > 0 && v.pos >= len) v.pos = (double) (len - 1);
        v.semi = v.targetSemi = pitch;
        v.glideEnv = 1.f; v.punchEnv = 1.f; v.fade = 1.f; v.choke = 1.f; v.subPh = 0.0;
        v.env.setTimes (p.attack, p.hold, p.decay, p.sustain, p.release);
        v.env.reset(); v.env.gateOn();
        v.age = ++ageCounter;
        return idx;
    }

    void release (Voice& v)
    {
        v.held = false;
        if (p.oneShot) return;
        if (p.envOn) v.env.gateOff(); else v.releasing = true;
    }

    void pushStack (int id, float pitch)
    {
        if (stackN >= 16) { for (int i = 0; i < 15; ++i) stack[i] = stack[i + 1]; stackN = 15; }
        stack[stackN++] = { id, pitch };
    }

    static float blep (float t, float dt)
    {
        if (t < dt)       { t /= dt; return t + t - t * t - 1.f; }
        if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
        return 0.f;
    }
    static float oscillator (int wave, float t, float dt)
    {
        switch (wave)
        {
            default:
            case 0: return std::sin (6.2831853f * t);
            case 1: return 4.f * std::fabs (t - 0.5f) - 1.f;
            case 2: return 2.f * t - 1.f - blep (t, dt);
            case 3: { float v = t < 0.5f ? 1.f : -1.f; v += blep (t, dt); float t2 = t + 0.5f; if (t2 >= 1.f) t2 -= 1.f; return v - blep (t2, dt); }
        }
    }

    float distort (float x) const
    {
        switch (p.distType)
        {
            default:
            case 0: return std::tanh (drive * x) * driveNorm;
            case 1: return std::clamp (drive * x, -1.f, 1.f);
            case 2: return std::sin (drive * x * 1.5707963f);
        }
    }

    static float softLimit (float x)
    {
        const float a = std::fabs (x);
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f);
        return x < 0 ? -y : y;
    }

    SbParams p;
    double sr = 44100.0, srRatio = 1.0;
    const SampleData* sample = nullptr;
    Voice voices[maxVoices];
    int monoVoice = -1;
    Key stack[16]; int stackN = 0;
    uint64_t ageCounter = 0;
    float bend = 0.f;
    float glideCoef = 0.99f, punchCoef = 0.99f, fadeStep = 0.01f, chokeStep = 0.01f, portaCoef = 1.f;
    float outGain = 1.f, drive = 1.f, driveNorm = 1.f;
    bool useHP = false, useLS = false, usePS = false, useLP = false;
    Biquad hp[2], lowShelf[2], presShelf[2], lpf[2];
    unsigned ctrlCount = 0;

    std::atomic<float> levelDb { -120.f }, playFrac { -1.f };
    std::atomic<int> heldCount { 0 };
    std::atomic<uint32_t> noteCount { 0 };

};

// Renders the loaded sound through the whole engine (used by Export): one note at the root pitch.
// Not normalised; it is only scaled down if it would exceed full scale.
inline void renderNote (const SampleData* sample, const SbParams& p, float gateSeconds, double sr, std::vector<float>& left, std::vector<float>& right)
{
    SamplerEngine e; e.prepare (sr); e.setParams (p); e.setSample (sample); e.setParams (p);
    e.noteOn (SamplerEngine::previewId, (float) p.root, 1.f);
    const int gate = std::max (64, (int) (gateSeconds * sr)), maxLen = (int) (20.0 * sr), block = 128;
    left.clear(); right.clear();
    std::vector<float> a ((size_t) block), b ((size_t) block);
    int done = 0, idleRun = 0;
    while (done < maxLen)
    {
        const int n = std::min (block, (done < gate) ? gate - done : block);
        if (done == gate) e.noteOff (SamplerEngine::previewId);
        e.process (a.data(), b.data(), n);
        left.insert (left.end(), a.begin(), a.begin() + n);
        right.insert (right.end(), b.begin(), b.begin() + n);
        done += n;
        if (done >= gate) { if (e.isIdle()) idleRun += n; else idleRun = 0; if (idleRun > 256) break; }
    }
    float peak = 0.f;
    for (size_t i = 0; i < left.size(); ++i) peak = std::max (peak, std::max (std::fabs (left[i]), std::fabs (right[i])));
    if (peak > 1.f) { const float g = 0.944f / peak; for (auto& s : left) s *= g; for (auto& s : right) s *= g; }
}
}

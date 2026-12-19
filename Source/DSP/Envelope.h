#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

namespace bb
{
constexpr double kPi = 3.14159265358979323846;

// knob positions are 0..100 in the UI
inline float knobAttack  (float v) { return 0.0005f * std::pow (600.f,  v / 100.f); }          // 0.5 ms .. 0.3 s
inline float knobHold    (float v) { const float x = v / 100.f; return 0.5f * x * x; }          // 0 .. 0.5 s
inline float knobDecay   (float v) { return 0.03f   * std::pow (133.34f, v / 100.f); }          // 30 ms .. 4 s
inline float knobRelease (float v) { return 0.01f   * std::pow (300.f,  v / 100.f); }          // 10 ms .. 3 s
inline float knobPorta   (float v) { const float x = v / 100.f; return 0.6f * x * x; }          // 0 .. 0.6 s
inline float knobGlide   (float v) { return 24.f * v / 100.f; }                                  // 0 .. 24 semitones

inline float midiToHz (double note) { return (float) (440.0 * std::pow (2.0, (note - 69.0) / 12.0)); }
inline float dbToLin (float db) { return std::pow (10.f, db / 20.f); }

// ---------- AHDSR envelope (gate driven) ----------
class Envelope
{
public:
    enum Stage { Idle, Attack, Hold, Decay, Sustain, Release };

    void prepare (double sampleRate) { sr = sampleRate; }

    void setTimes (float attack, float hold, float decay, float sustainLevel, float release)
    {
        attackInc   = 1.f / (float) (std::max (attack, 0.0005f) * sr);
        holdSamples = (int) (hold * sr);
        decayLen    = (int) (std::max (decay, 0.005f) * sr);
        decayCoef   = std::exp (-1.f / (float) (std::max (decay, 0.005f) / 6.9f * sr));
        sustain     = sustainLevel;
        relCoef     = std::exp (-1.f / (float) (std::max (release, 0.005f) / 6.9f * sr));
    }

    void gateOn()  { stage = Attack; }                          // continues from the current level: no clicks
    void gateOff() { if (stage != Idle) stage = Release; }
    void reset()   { stage = Idle; level = 0.f; }
    Stage getStage() const { return stage; }
    bool  active()   const { return stage != Idle; }
    float getLevel() const { return level; }

    float next()
    {
        switch (stage)
        {
            case Idle: return 0.f;
            case Attack:
                level += attackInc;
                if (level >= 1.f) { level = 1.f; counter = holdSamples; stage = counter > 0 ? Hold : Decay; decayPos = 0; }
                break;
            case Hold:
                if (--counter <= 0) { stage = Decay; decayPos = 0; }
                break;
            case Decay:
                level = sustain + (level - sustain) * decayCoef;
                if (++decayPos >= decayLen)
                {
                    level = sustain;
                    stage = sustain > 0.0005f ? Sustain : Idle;
                    if (stage == Idle) level = 0.f;
                }
                break;
            case Sustain:
                level = sustain;
                if (sustain <= 0.0005f) { stage = Idle; level = 0.f; }
                break;
            case Release:
                level *= relCoef;
                if (level < 1e-4f) { level = 0.f; stage = Idle; }
                break;
        }
        return level;
    }

private:
    double sr = 44100;
    Stage stage = Idle;
    float level = 0.f, attackInc = 0.01f, decayCoef = 0.999f, relCoef = 0.999f, sustain = 0.3f;
    int holdSamples = 0, decayLen = 1, counter = 0, decayPos = 0;
};
}

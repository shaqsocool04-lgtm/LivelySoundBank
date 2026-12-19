#pragma once
#include <cmath>
#include <algorithm>

namespace bb
{
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void copyCoefs (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }

    void setLowpass (double sr, double f, double q = 0.70710678)
    {
        f = std::clamp (f, 10.0, sr * 0.45);
        const double w = 2 * 3.14159265358979323846 * f / sr, c = std::cos (w), s = std::sin (w), al = s / (2 * q);
        const double a0 = 1 + al;
        b0 = (float) (((1 - c) / 2) / a0); b1 = (float) ((1 - c) / a0); b2 = b0;
        a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
    }
    void setHighpass (double sr, double f, double q = 0.70710678)
    {
        f = std::clamp (f, 10.0, sr * 0.45);
        const double w = 2 * 3.14159265358979323846 * f / sr, c = std::cos (w), s = std::sin (w), al = s / (2 * q);
        const double a0 = 1 + al;
        b0 = (float) (((1 + c) / 2) / a0); b1 = (float) (-(1 + c) / a0); b2 = b0;
        a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0);
    }
    void setLowShelf (double sr, double f, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * 3.14159265358979323846 * f / sr;
        const double c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), t = 2 * std::sqrt (A) * al;
        const double a0 = (A + 1) + (A - 1) * c + t;
        b0 = (float) (A * ((A + 1) - (A - 1) * c + t) / a0);
        b1 = (float) (2 * A * ((A - 1) - (A + 1) * c) / a0);
        b2 = (float) (A * ((A + 1) - (A - 1) * c - t) / a0);
        a1 = (float) (-2 * ((A - 1) + (A + 1) * c) / a0);
        a2 = (float) (((A + 1) + (A - 1) * c - t) / a0);
    }
    void setHighShelf (double sr, double f, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * 3.14159265358979323846 * f / sr;
        const double c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), t = 2 * std::sqrt (A) * al;
        const double a0 = (A + 1) - (A - 1) * c + t;
        b0 = (float) (A * ((A + 1) + (A - 1) * c + t) / a0);
        b1 = (float) (-2 * A * ((A - 1) + (A + 1) * c) / a0);
        b2 = (float) (A * ((A + 1) + (A - 1) * c - t) / a0);
        a1 = (float) (2 * ((A - 1) - (A + 1) * c) / a0);
        a2 = (float) (((A + 1) - (A - 1) * c - t) / a0);
    }
};
}

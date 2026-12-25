#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Klangbild Orgel: 91 frei laufende Tonräder, 9 Zugriegel, Percussion, Scanner-Vibrato, Röhrenvorstufe und Leslie
namespace orgel
{
constexpr double pi = 3.14159265358979323846;
constexpr int numWheels = 91, numBars = 9;

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double sr, double f, double q, int type, double db = 0)      // 0 Tiefpass, 1 Hochpass, 2 Glocke
    {
        const double w = 2.0 * pi * std::min (f, sr * 0.45) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), A = std::pow (10.0, db / 40.0);
        double a0 = 1 + al;
        if (type == 0)      { b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; a1 = -2 * c; a2 = 1 - al; }
        else if (type == 1) { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a1 = -2 * c; a2 = 1 - al; }
        else                { b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    void reset() { z1 = z2 = 0; }
    float process (float x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; }
};

// Frequenz des Tonrads w (1…91) aus den echten Zahnradverhältnissen – dadurch ist die Orgel winzig „verstimmt“
inline double wheelHz (int w)
{
    static const double gear[12] = { 85.0 / 104, 71.0 / 82, 67.0 / 73, 105.0 / 108, 103.0 / 100, 84.0 / 77, 74.0 / 64, 98.0 / 80, 96.0 / 74, 88.0 / 64, 67.0 / 46, 108.0 / 70 };
    const int i = w - 1;
    if (w <= 84) return 20.0 * gear[i % 12] * (double) (2 << (i / 12));
    return 20.0 * gear[(i % 12) + 5] * 192.0;           // oberste Räder: 192 Zähne an anderen Achsen
}

struct Settings
{
    std::array<float, numBars> bars {};     // 0…8
    bool perc = false, percThird = true, percFast = true, percSoft = false;
    int vibrato = 0;                        // 0 aus, 1 V1, 2 C1, 3 V2, 4 C2, 5 V3, 6 C3
    float click = 0.4f;
};

class Tones
{
public:
    static constexpr int lowKey = 24, highKey = 108, numKeys = highKey - lowKey + 1, chunk = 16;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int w = 1; w <= numWheels; ++w)
        {
            const double f = wheelHz (w), wr = 2.0 * pi * f / sr;
            hz[(size_t) w] = f; rc[(size_t) w] = std::cos (wr); rs[(size_t) w] = std::sin (wr);
        }
        size = 1; while (size < (int) (0.006 * sr)) size <<= 1;
        line.assign ((size_t) size, 0.0f); reset();
        scanLp.set (sr, 5200, 0.6, 0);
    }
    void reset()
    {
        for (auto& k : keys) k = {};
        gain.fill (0); target.fill (0); pGain.fill (0); pTarget.fill (0); active.fill (false);
        time = 0; percEnv = 0; held = 0; std::fill (line.begin(), line.end(), 0.0f); lw = 0; scan = 0; rnd = 4711; barLv.fill (0);
    }
    void noteOn (int note)
    {
        const int k = fold (note); auto& K = keys[(size_t) k];
        if (K.down) return;
        if (held == 0) percEnv = 1.0;            // Percussion nur, wenn vorher keine Taste lag
        ++held; K.down = true; K.age = 0; K.released = false;
        // die neun Kontakte einer Taste schließen nicht gleichzeitig
        for (auto& d : K.delay) d = (float) (0.0035 * sr * next());
    }
    void noteOff (int note)
    {
        const int k = fold (note); auto& K = keys[(size_t) k];
        if (! K.down) return;
        held = std::max (0, held - 1); K.down = false; K.released = true; K.age = 0;
        for (auto& d : K.delay) d = (float) (0.0025 * sr * next());
    }
    void allOff() { for (int i = 0; i < numKeys; ++i) noteOff (i + lowKey); held = 0; }
    int heldKeys() const { return held; }

    // n ≤ chunk; schreibt mono
    void render (float* out, int n, const Settings& s)
    {
        for (int b = 0; b < numBars; ++b)
        {
            const float v = s.bars[(size_t) b];
            float lv = v < 0.5f ? 0.0f : std::pow (10.0f, -0.15f * (8.0f - v));     // 3 dB je Stufe
            if (v < 0.5f) lv = 0; else if (v < 1.0f) lv *= (v - 0.5f) * 2.0f;
            if (b == 8 && s.perc) lv = 0;                                           // wie beim Original: 1' speist die Percussion
            if (s.perc && ! s.percSoft) lv *= 0.80f;
            barLv[(size_t) b] += (lv - barLv[(size_t) b]) * 0.12f;
        }
        target.fill (0); pTarget.fill (0);
        static const int offset[numBars] = { 0, 19, 12, 24, 31, 36, 40, 43, 48 };
        const int percOff = s.percThird ? 31 : 24;
        for (int i = 0; i < numKeys; ++i)
        {
            auto& K = keys[(size_t) i];
            if (! K.down && ! K.released) continue;
            K.age += (float) n;
            bool any = false;
            const int base = i + lowKey - 36;
            for (int b = 0; b < numBars; ++b)
            {
                const bool contact = K.down ? K.age >= K.delay[(size_t) b] : K.age < K.delay[(size_t) b];
                if (! contact) continue;
                any = true;
                const int w = wheelFor (base + offset[b] + 1);
                target[(size_t) w] += barLv[(size_t) b];
                // etwas Übersprechen der Nachbarräder
                if (w > 1) target[(size_t) w - 1] += 0.0022f * barLv[(size_t) b];
                if (w < numWheels) target[(size_t) w + 1] += 0.0022f * barLv[(size_t) b];
            }
            if (K.down) pTarget[(size_t) wheelFor (base + percOff + 1)] += 1.0f;
            if (K.released && ! any) K.released = false;
        }
        if (! s.perc) pTarget.fill (0);
        const double decay = std::exp (-(double) n / ((s.percFast ? 0.085 : 0.30) * sr));
        const double pe0 = percEnv; percEnv *= decay; if (percEnv < 1.0e-5) percEnv = 0;
        const float pLv = s.percSoft ? 0.55f : 1.0f;

        for (int i = 0; i < n; ++i) out[i] = 0;
        // Klick: weich = Kontakt blendet in 4 ms, hart = praktisch sofort mitten in der Schwingung
        const float a = (float) (1.0 - std::exp (-(double) n / (sr * 0.0040 * std::pow (0.035, (double) s.click))));
        for (int w = 1; w <= numWheels; ++w)
        {
            const size_t q = (size_t) w;
            const float g0 = gain[q], p0 = pGain[q];
            if (g0 < 1.0e-6f && target[q] <= 0 && p0 < 1.0e-6f && pTarget[q] <= 0) { gain[q] = pGain[q] = 0; active[q] = false; continue; }
            if (! active[q])
            {
                // Räder laufen immer: Phase aus der Zeit bestimmen
                const double ph = 2.0 * pi * std::fmod (time * hz[q], 1.0) + w * 1.7;
                re[q] = std::cos (ph); im[q] = std::sin (ph); active[q] = true;
            }
            const float eq = wheelLevel (w);
            const float g1 = g0 + (target[q] - g0) * a, p1 = p0 + (pTarget[q] - p0) * a;
            gain[q] = g1; pGain[q] = p1;
            const float A = eq * (g0 + pLv * p0 * (float) pe0), B = eq * (g1 + pLv * p1 * (float) percEnv), st = (B - A) / (float) n;
            double x = re[q], y = im[q]; const double c = rc[q], sn = rs[q]; float g = A;
            // die tiefsten Räder sind nicht rund: etwas dritter Teilton
            const float third = w <= 12 ? 0.28f : 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const float v = (float) y; g += st;
                out[i] += g * (v + third * v * (3.0f - 4.0f * v * v));
                const double nx = x * c - y * sn; y = x * sn + y * c; x = nx;
            }
            const double nrm = 1.5 - 0.5 * (x * x + y * y);
            re[q] = x * nrm; im[q] = y * nrm;
        }
        time += n / sr;
        if (time > 3600.0) { time -= 3600.0; }

        // Scanner-Vibrato: Laufzeitkette, abgetastet mit 6,9 Hz
        const float depth = s.vibrato == 0 ? 0.0f : ((s.vibrato - 1) / 2 == 0 ? 0.33f : (s.vibrato - 1) / 2 == 1 ? 0.62f : 1.0f);
        const bool chorusMode = s.vibrato > 0 && (s.vibrato & 1) == 0;
        for (int i = 0; i < n; ++i)
        {
            const float x = out[i];
            line[(size_t) lw] = x;
            vibDepth += (depth - vibDepth) * 0.0008f; vibWet += ((s.vibrato > 0 ? 1.0f : 0.0f) - vibWet) * 0.0008f; vibDry += ((chorusMode ? 1.0f : 0.0f) - vibDry) * 0.0008f;
            scan += 6.86 / sr; if (scan >= 1) scan -= 1;
            if (vibWet > 0.0005f)
            {
                const double tri = scan < 0.5 ? 2.0 * scan : 2.0 - 2.0 * scan;
                const double sm = 0.5 - 0.5 * std::cos (pi * tri);
                const double d = 1.0 + (0.5 * tri + 0.5 * sm) * vibDepth * 0.00105 * sr;
                const double p = lw - d; const int k = (int) std::floor (p); const float t = (float) (p - k);
                float v = line[(size_t) (k & (size - 1))] * (1 - t) + line[(size_t) ((k + 1) & (size - 1))] * t;
                v = scanLp.process (v);
                const float wet = vibDry * 0.68f * (x + v) + (1.0f - vibDry) * v;
                out[i] = x + vibWet * (wet - x);
            }
            lw = (lw + 1) & (size - 1);
        }
    }

private:
    static int fold (int note) { while (note < lowKey) note += 12; while (note > highKey) note -= 12; return note - lowKey; }
    static int wheelFor (int w) { while (w < 1) w += 12; while (w > numWheels) w -= 12; return w; }
    static float wheelLevel (int w) { return w < 13 ? 0.75f : (w < 60 ? 1.0f : std::pow (10.0f, -0.05f * 0.11f * (float) (w - 60))); }
    double next() { rnd = rnd * 1664525u + 1013904223u; return (rnd >> 8) / 16777216.0; }

    struct Key { bool down = false, released = false; float age = 0; std::array<float, numBars> delay {}; };
    std::array<Key, numKeys> keys {};
    std::array<double, numWheels + 1> hz {}, rc {}, rs {}, re {}, im {};
    std::array<float, numWheels + 1> gain {}, target {}, pGain {}, pTarget {};
    std::array<bool, numWheels + 1> active {};
    std::array<float, numBars> barLv {};
    double sr = 48000, time = 0, percEnv = 0, scan = 0; int held = 0, size = 256, lw = 0; unsigned rnd = 1;
    float vibDepth = 0, vibWet = 0, vibDry = 0;
    std::vector<float> line; Biquad scanLp;
};

// Röhrenvorstufe: unsymmetrische Sättigung, Kantenglättung über die Stammfunktion (kaum Aliasing)
class Preamp
{
public:
    void prepare (double sr) { hp.set (sr, 38, 0.707, 1); post.set (sr, 6800, 0.6, 0); mid.set (sr, 900, 0.6, 2, 2.0); dc.set (sr, 12, 0.707, 1); hp.reset(); post.reset(); mid.reset(); dc.reset(); fresh = true; }
    float process (float x, float drive)
    {
        x = hp.process (x);
        const double g = 0.55 * std::pow (28.0, (double) drive), bias = 0.22 * drive;
        const double v = g * mid.process (x) + bias;
        if (fresh) { x1 = v; fresh = false; }          // kein Einschaltknacks
        const double d = v - x1;
        double y = std::abs (d) > 1.0e-5 ? (F (v) - F (x1)) / d : std::tanh (0.5 * (v + x1));
        x1 = v;
        y -= std::tanh (bias);
        return post.process (dc.process ((float) (y / std::pow (0.55 * std::pow (28.0, (double) drive), 0.62))));
    }
private:
    static double F (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
    Biquad hp, post, mid, dc; double x1 = 0; bool fresh = true;
};

// Drehender Lautsprecher: Horn und Trommel mit eigener Trägheit, zwei Mikrofone
class Leslie
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate; size = 1; while (size < (int) (0.008 * sr)) size <<= 1;
        for (int m = 0; m < 2; ++m)
        {
            hBuf[m].assign ((size_t) size, 0.0f); dBuf[m].assign ((size_t) size, 0.0f);
            for (auto* b : { &lpA[m], &lpB[m] }) { b->set (sr, 800, 0.70710678, 0); b->reset(); }
            for (auto* b : { &hpA[m], &hpB[m] }) { b->set (sr, 800, 0.70710678, 1); b->reset(); }
            body[m].set (sr, 1800, 1.0, 2, 3.0); shadow[m].set (sr, 3200, 0.6, 0); cab[m].set (sr, 6800, 0.707, 0);
            body[m].reset(); shadow[m].reset(); cab[m].reset();
        }
        w = 0;
    }
    // speed: 0 Stopp, 1 langsam, 2 schnell
    void setSpeed (int speed, float inertia)
    {
        hornTo = speed == 0 ? 0.0 : speed == 1 ? 0.80 : 6.8; drumTo = speed == 0 ? 0.0 : speed == 1 ? 0.67 : 5.9;
        const double k = std::pow (2.0, (inertia - 0.5) * 3.4);
        hUp = c (0.35 * k); hDn = c (0.6 * k); dUp = c (1.8 * k); dDn = c (2.4 * k);
    }
    void settle() { hornHz = hornTo; drumHz = drumTo; }
    void process (float x, float& l, float& r, float balance, float width)
    {
        hornHz += (hornTo - hornHz) * (hornTo > hornHz ? hUp : hDn); drumHz += (drumTo - drumHz) * (drumTo > drumHz ? dUp : dDn);
        horn += hornHz / sr; if (horn >= 1) horn -= 1;
        drum -= drumHz / sr; if (drum < 0) drum += 1;               // Trommel dreht entgegengesetzt
        const float hg = std::min (1.0f, 1.0f + balance) * 1.1f, dg = std::min (1.0f, 1.0f - balance);
        float o[2];
        for (int m = 0; m < 2; ++m)
        {
            const float lo = lpB[m].process (lpA[m].process (x)), hi = hpB[m].process (hpA[m].process (x));
            const double off = (m == 0 ? -0.25 : 0.25) * width;
            const double a = 2 * pi * (horn + off), b = 2 * pi * (drum + off * 0.9);
            hBuf[m][(size_t) w] = body[m].process (hi); dBuf[m][(size_t) w] = lo;
            float h = read (hBuf[m], (0.0010 + 0.00043 * std::sin (a)) * sr);
            const float face = (float) (0.5 + 0.5 * std::cos (a)), dull = shadow[m].process (h);
            h = (dull + face * (h - dull)) * (0.45f + 0.75f * face);
            const float d = read (dBuf[m], (0.0012 + 0.00035 * std::sin (b)) * sr) * (float) (0.78 + 0.22 * std::cos (b));
            o[m] = cab[m].process (hg * h + dg * d) * 1.2f;
        }
        w = (w + 1) & (size - 1); l = o[0]; r = o[1];
    }
    double horn = 0, drum = 0.37, hornHz = 0.8, drumHz = 0.67;
private:
    double c (double s) const { return 1.0 - std::exp (-1.0 / (s * sr)); }
    float read (const std::vector<float>& b, double d) const { const double p = w - d; const int k = (int) std::floor (p); const float t = (float) (p - k); return b[(size_t) (k & (size - 1))] * (1 - t) + b[(size_t) ((k + 1) & (size - 1))] * t; }
    double sr = 48000, hornTo = 0.8, drumTo = 0.67, hUp = 0, hDn = 0, dUp = 0, dDn = 0; int size = 512, w = 0;
    std::vector<float> hBuf[2], dBuf[2]; Biquad lpA[2], lpB[2], hpA[2], hpB[2], body[2], shadow[2], cab[2];
};

// Raum: frühe Reflexionen und kurzer, warmer Nachhall
class Room
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate; static const double ms[6] = { 29.7, 37.1, 41.1, 43.7, 53.3, 61.7 };
        for (int k = 0; k < 6; ++k) { len[k] = (int) (ms[k] * 0.001 * sr); buf[k].assign ((size_t) len[k], 0.0f); pos[k] = 0; lp[k] = 0; fb[k] = (float) std::pow (10.0, -3.0 * ms[k] * 0.001 / 1.5); }
        damp = (float) (1.0 - std::exp (-2.0 * pi * 3600.0 / sr)); hp.set (sr, 170, 0.707, 1); hp.reset();
    }
    void process (float x, float& l, float& r)
    {
        x = hp.process (x) * 0.4f; float o[6], sum = 0;
        for (int k = 0; k < 6; ++k) { lp[k] += (buf[k][(size_t) pos[k]] - lp[k]) * damp; o[k] = lp[k] * fb[k]; sum += o[k]; }
        for (int k = 0; k < 6; ++k) { buf[k][(size_t) pos[k]] = x + o[k] - sum / 3.0f; if (++pos[k] >= len[k]) pos[k] = 0; }
        l = o[0] - o[2] + o[4]; r = o[1] - o[3] + o[5];
    }
private:
    double sr = 48000; std::vector<float> buf[6]; int len[6] {}, pos[6] {}; float lp[6] {}, fb[6] {}, damp = 0.3f; Biquad hp;
};
} // namespace orgel

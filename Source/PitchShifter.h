#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

//==============================================================================
// Monophonic pitch tracker (normalised square difference / McLeod style).
// Only used to pick a good crossfade-window length, so it never sits in the
// audio path and adds no latency of its own.
class PitchTracker
{
public:
    void prepare (double sampleRate)
    {
        decim   = sampleRate > 90000.0 ? 8 : 4;
        lpCoef  = std::exp (-2.0f * 3.14159265f * 2500.0f / (float) sampleRate);
        const double dsr = sampleRate / decim;
        minLag  = std::max (4, (int) (dsr / 1100.0));   // ~1100 Hz
        maxLag  = (int) (dsr / 65.0);                   // ~65 Hz (below low E)
        ring.assign ((size_t) frame, 0.0f);
        work.assign ((size_t) frame, 0.0f);
        nsdf.assign ((size_t) maxLag + 3, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        lp = acc = 0.0f; cnt = hop = wr = 0; periodSamples = 0.0f;
    }

    inline void push (float x)
    {
        lp += (1.0f - lpCoef) * (x - lp);
        acc += lp;
        if (++cnt < decim) return;
        ring[(size_t) wr] = acc / (float) decim;
        wr = (wr + 1) % frame;
        acc = 0.0f; cnt = 0;
        if (++hop >= hopSize) { hop = 0; analyse(); }
    }

    // Fundamental period in input-rate samples, or 0 if nothing reliable yet.
    float getPeriod() const { return periodSamples; }

private:
    void analyse()
    {
        for (int i = 0; i < frame; ++i)
            work[(size_t) i] = ring[(size_t) ((wr + i) % frame)];

        float energy = 0.0f;
        for (int i = 0; i < frame; ++i) energy += work[(size_t) i] * work[(size_t) i];
        if (energy / (float) frame < 1.0e-7f) return;            // silence: hold last period

        const int lagEnd = maxLag + 1;
        for (int tau = 1; tau <= lagEnd; ++tau)
        {
            float acf = 0.0f, m = 0.0f;
            const int n = frame - tau;
            for (int j = 0; j < n; ++j)
            {
                const float a = work[(size_t) j], b = work[(size_t) (j + tau)];
                acf += a * b;
                m   += a * a + b * b;
            }
            nsdf[(size_t) tau] = m > 1.0e-12f ? 2.0f * acf / m : 0.0f;
        }

        float best = 0.0f;
        for (int tau = minLag; tau <= maxLag; ++tau)
            best = std::max (best, nsdf[(size_t) tau]);
        if (best < 0.6f) return;                                  // not clearly pitched: hold

        for (int tau = std::max (minLag, 2); tau <= maxLag; ++tau)
        {
            const float a = nsdf[(size_t) tau - 1], b = nsdf[(size_t) tau], c = nsdf[(size_t) tau + 1];
            if (b > a && b >= c && b >= 0.9f * best)
            {
                const float den = a - 2.0f * b + c;
                const float off = std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
                const float p = ((float) tau + off) * (float) decim;
                // accept if it agrees with the last estimate, or is confirmed twice in a row
                if (periodSamples <= 0.0f || std::abs (p - periodSamples) < 0.06f * periodSamples)
                {
                    periodSamples = periodSamples <= 0.0f ? p : 0.6f * periodSamples + 0.4f * p;
                    pending = 0.0f;
                }
                else if (pending > 0.0f && std::abs (p - pending) < 0.06f * pending)
                {
                    periodSamples = p; pending = 0.0f;
                }
                else pending = p;
                return;
            }
        }
    }

    static constexpr int frame = 512, hopSize = 96;
    int   decim = 4, minLag = 11, maxLag = 184, cnt = 0, hop = 0, wr = 0;
    float lpCoef = 0.5f, lp = 0.0f, acc = 0.0f, periodSamples = 0.0f, pending = 0.0f;
    std::vector<float> ring, work, nsdf;
};

//==============================================================================
// Low-latency time-domain pitch shifter ("rotating tape head").
// Two read taps sweep through a short delay line, exactly half a cycle apart,
// and are crossfaded with a Hann window (gains always sum to 1). If the sweep
// length is an even multiple of the played note's period, both taps stay
// phase-aligned and the result is clean. A tap only adopts a new sweep length
// at the instant its own gain is zero, so window changes never click.
class PitchShifter
{
public:
    void prepare (double sampleRate, float initialWindow)
    {
        int n = 1;
        while (n < (int) (sampleRate * 0.25)) n <<= 1;
        buffer.assign ((size_t) n, 0.0f);
        mask = n - 1;
        writePos = 0;
        phase = 0.0f;
        latched[0] = latched[1] = initialWindow;
    }

    void reset() { std::fill (buffer.begin(), buffer.end(), 0.0f); }

    // ratio: 2.0 = one octave up, 0.5 = one octave down
    inline float process (float in, float ratio, float window)
    {
        buffer[(size_t) writePos] = in;

        const float inc  = (1.0f - ratio) / window;
        const float old1 = phase;
        const float old2 = wrap01 (phase + 0.5f);
        phase = wrap01 (phase + inc);
        const float p1 = phase;
        const float p2 = wrap01 (phase + 0.5f);

        if (inc > 0.0f) { if (p1 < old1) latched[0] = window; if (p2 < old2) latched[1] = window; }
        else if (inc < 0.0f) { if (p1 > old1) latched[0] = window; if (p2 > old2) latched[1] = window; }

        const float s1 = std::sin (3.14159265f * p1);
        const float s2 = std::sin (3.14159265f * p2);

        const float out = readTap (2.0f + p1 * latched[0]) * (s1 * s1)
                        + readTap (2.0f + p2 * latched[1]) * (s2 * s2);

        writePos = (writePos + 1) & mask;
        return out;
    }

private:
    static inline float wrap01 (float x) { return x - std::floor (x); }

    inline float readTap (float delay) const
    {
        const float rp = (float) writePos - delay;
        const int   i  = (int) std::floor (rp);
        const float f  = rp - (float) i;

        const float ym1 = buffer[(size_t) ((i - 1) & mask)];
        const float y0  = buffer[(size_t) ( i      & mask)];
        const float y1  = buffer[(size_t) ((i + 1) & mask)];
        const float y2  = buffer[(size_t) ((i + 2) & mask)];

        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    std::vector<float> buffer;
    int   mask = 0, writePos = 0;
    float phase = 0.0f, latched[2] = { 600.0f, 600.0f };
};

//==============================================================================
// Tracker + shifter: picks the window as an even multiple of the detected
// period, as close as possible to the user's target window.
class GuitarPitchEngine
{
public:
    void prepare (double sr, float targetWindowSamples)
    {
        sampleRate = (float) sr;
        tracker.prepare (sr);
        shifter.prepare (sr, targetWindowSamples);
        windowNow = targetWindowSamples;
    }

    void reset() { tracker.reset(); shifter.reset(); }

    inline float process (float in, float ratio, float targetWindowSamples)
    {
        tracker.push (in);
        if (++counter >= 32)
        {
            counter = 0;
            const float T = tracker.getPeriod();
            if (T > 0.0f)
            {
                const float m = std::max (1.0f, std::round (targetWindowSamples / (2.0f * T)));
                windowNow = std::min (2.0f * m * T, 0.06f * sampleRate);
            }
            else
                windowNow = targetWindowSamples;
        }
        return shifter.process (in, ratio, windowNow);
    }

    float getCurrentWindow() const { return windowNow; }

private:
    PitchTracker tracker;
    PitchShifter shifter;
    float sampleRate = 48000.0f, windowNow = 600.0f;
    int counter = 0;
};

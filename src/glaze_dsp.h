// glaze_dsp.h - Glaze's effect modules and the chain that runs them.
//
// SPDX-License-Identifier: MIT
//
// Every mode ("recipe", see glaze_recipes.h) is a set of values for the internal TARGETS
// below. The chain always has the same order; a module whose amount is 0 is skipped.
//
//   input -> BUFFER FX (stutter / reverse / tape-stop / scratch) -> RING MOD -> CRUSH -> DRIVE
//         -> FILTER (LFO / step / envelope) -> FORMANT -> EQ / AIR / COMP -> PITCH SHIFT
//         -> MODULATION (chorus / flanger / phaser / vibrato / rotary) -> TAPE (wow, hiss, age)
//         -> GATE / PUMP / AUTOPAN -> DELAY (send) -> REVERB (send) -> NOISE RISER -> WIDTH
//   out = dry + (processed - dry) * WET
//
// Realtime: all buffers are allocated in prepare(); process() never allocates.

#ifndef GLAZE_DSP_H
#define GLAZE_DSP_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace glaze {

constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;

// ---------------------------------------------------------------- targets
enum Target {
    T_WET, T_DRIVE, T_DTYPE, T_BITS, T_SRR,
    T_CUT, T_RES, T_FTYPE, T_FMOD, T_FRATE, T_FSHAPE,
    T_PITCH, T_PMIX, T_PSEQ,
    T_MTYPE, T_MRATE, T_MDEPTH, T_MFB, T_MMIX,
    T_GATE, T_GRATE, T_GPAT, T_PAN, T_DUCK,
    T_STUT, T_REV, T_TSTOP, T_SCR,
    T_TAPE, T_NOISE, T_AGE,
    T_DTIME, T_DFB, T_DMIX, T_DPP, T_DTONE,
    T_VSIZE, T_VDEC, T_VMIX, T_VDAMP, T_SHIM,
    T_WIDTH, T_COMP, T_AIR, T_LOW, T_TILT,
    T_RING, T_RFREQ, T_FORM, T_FVOW, T_RISER,
    T_GSM, T_SRATE, T_NGATE, T_FMOVE, T_BMONO,      // gate smoothing, sequence rate, noise gate, vowel that moves around its setting, mono lows
    kNumTargets };

// neutral values (what "off" means for each target)
inline void neutralTargets(float* t)
{
    for (int i = 0; i < kNumTargets; ++i) t[i] = 0.0f;
    t[T_CUT] = 1.0f; t[T_PITCH] = 0.5f; t[T_WIDTH] = 0.5f; t[T_LOW] = 0.5f; t[T_TILT] = 0.5f;
    t[T_VSIZE] = 0.5f; t[T_VDEC] = 0.5f; t[T_VDAMP] = 0.4f; t[T_DTIME] = 0.5f; t[T_DTONE] = 0.6f;
    t[T_MRATE] = 0.3f; t[T_FRATE] = 0.4f; t[T_GRATE] = 0.6f; t[T_RFREQ] = 0.4f; t[T_FVOW] = 0.0f;
    t[T_WET] = 1.0f; t[T_SRATE] = 0.5f;
}

// ---------------------------------------------------------------- helpers
inline float fastTanh(float x) { if (x > 3.0f) return 1.0f; if (x < -3.0f) return -1.0f; const float x2 = x * x; return x * (27.0f + x2) / (27.0f + 9.0f * x2); }
inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float fastSin(float ph)   // ph in [0,1)
{
    float x = ph - std::floor(ph);
    x = x * 2.0f - 1.0f;                 // -1..1  (maps to -pi..pi)
    const float y = 4.0f * x * (1.0f - std::fabs(x));
    return -(0.225f * (y * std::fabs(y) - y) + y);
}
// musical divisions in beats, indexed by a 0..1 control
static const float kDivBeats[] = { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f, 1.0f / 12.0f, 0.0625f };
constexpr int kNumDivs = 13;
inline float divFromCtl(float c) { int i = (int)std::lround(clamp01(c) * (kNumDivs - 1)); return kDivBeats[i]; }

struct Rng { uint32_t s = 0x1234567u; float next() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) / 16777216.0f; } float bi() { return next() * 2.0f - 1.0f; } };

// 16-step gate patterns
static const uint16_t kGatePatterns[16] = {
    0xFFFF, 0xAAAA, 0xEEEE, 0xDDDD, 0xB6DB, 0x9249, 0xF0F0, 0xCCCC,
    0xEAEA, 0xBDBD, 0x8888, 0xFAFA, 0x6DB6, 0xE6E6, 0xF6F6, 0xA5A5 };

// TPT state-variable filter (stereo instance per channel)
struct Svf
{
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    // g = tan(pi fc / fs), k = 1/Q ; mode 0 LP 1 BP 2 HP 3 notch
    inline float tick(float x, float g, float k, int mode)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + g * a1 * v3;
        const float v2 = ic2 + g * v1;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        switch (mode) { case 0: return v2; case 1: return v1; case 2: return x - k * v1 - v2; default: return x - k * v1; }
    }
};
inline float tanApprox(float x) { const float x2 = x * x; return x * (1.0f + x2 * (0.333333f + x2 * 0.133333f)) / (1.0f + 0.0f * x2); }
inline float svfG(float hz, float fs) { float w = kPi * std::min(hz, fs * 0.45f) / fs; return w < 0.6f ? tanApprox(w) : std::tan(w); }

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline float tick(float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    void set(double B0, double B1, double B2, double A0, double A1, double A2) { b0 = (float)(B0 / A0); b1 = (float)(B1 / A0); b2 = (float)(B2 / A0); a1 = (float)(A1 / A0); a2 = (float)(A2 / A0); }
    void lowShelf(double f, double fs, double db) { double A = std::pow(10.0, db / 40), w = 2 * M_PI * f / fs, c = std::cos(w), s = std::sin(w), a = s / 2 * std::sqrt(2.0), q = 2 * std::sqrt(A) * a;
        set(A * ((A + 1) - (A - 1) * c + q), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - q), (A + 1) + (A - 1) * c + q, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - q); }
    void highShelf(double f, double fs, double db) { double A = std::pow(10.0, db / 40), w = 2 * M_PI * f / fs, c = std::cos(w), s = std::sin(w), a = s / 2 * std::sqrt(2.0), q = 2 * std::sqrt(A) * a;
        set(A * ((A + 1) + (A - 1) * c + q), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - q), (A + 1) - (A - 1) * c + q, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - q); }
    void highPass(double f, double fs) { double w = 2 * M_PI * f / fs, c = std::cos(w), a = std::sin(w) / (2 * 0.7071); set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a); }
    void lowPass(double f, double fs) { double w = 2 * M_PI * f / fs, c = std::cos(w), a = std::sin(w) / (2 * 0.7071); set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
};

struct Delay
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare(int minLen) { int n = 1; while (n < minLen) n <<= 1; buf.assign((size_t)n, 0.0f); mask = n - 1; w = 0; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push(float x) { buf[(size_t)w] = x; w = (w + 1) & mask; }
    inline float read(float d) const   // d samples ago (>= 1)
    {
        float rp = (float)w - d; while (rp < 0) rp += (float)(mask + 1);
        const int i = (int)rp; const float f = rp - (float)i;
        const float a = buf[(size_t)(i & mask)], b = buf[(size_t)((i + 1) & mask)];
        return a + (b - a) * f;
    }
    inline float tap(int d) const { return buf[(size_t)((w - d) & mask)]; }
};

// ---------------------------------------------------------------- reverb: 8-line FDN
class Reverb
{
public:
    void prepare(double fs)
    {
        fs_ = (float)fs;
        static const int base[8] = { 1117, 1263, 1399, 1557, 1693, 1831, 1979, 2113 };
        for (int i = 0; i < 8; ++i) { line_[i].prepare((int)(base[i] * 2.6f * fs_ / 44100.0f) + 64); len_[i] = (float)base[i]; lp_[i] = 0; }
        static const int ap[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { apL_[i].prepare(ap[i] * 2 + 8); apR_[i].prepare(ap[i] * 2 + 8); apLen_[i] = ap[i]; }
        pre_.prepare((int)(fs_ * 0.1f) + 8);
        shimL_ = shimR_ = 0;
    }
    void reset() { for (auto& l : line_) l.reset(); for (int i = 0; i < 4; ++i) { apL_[i].reset(); apR_[i].reset(); } for (float& v : lp_) v = 0; pre_.reset(); shimL_ = shimR_ = 0; }
    void set(float size, float decay, float damp)
    {
        size_ = 0.35f + 1.9f * size;
        const float rt = 0.25f + decay * decay * 9.0f;                       // seconds
        for (int i = 0; i < 8; ++i)
        {
            const float d = len_[i] * size_ * fs_ / 44100.0f;
            dl_[i] = std::min(d, (float)line_[i].mask - 4.0f);
            g_[i] = std::pow(10.0f, -3.0f * dl_[i] / (rt * fs_));
        }
        damp_ = 0.05f + 0.85f * damp;
    }
    inline void tick(float inL, float inR, float shimmer, float& outL, float& outR)
    {
        float x = (inL + inR) * 0.5f;
        pre_.push(x); x = pre_.tap(441);
        float l = x + fastTanh(shimL_) * shimmer * 0.3f, r = x + fastTanh(shimR_) * shimmer * 0.3f;
        for (int i = 0; i < 4; ++i)   // input diffusion
        {
            const float dl = apL_[i].tap(apLen_[i]), dr = apR_[i].tap(apLen_[i] + 7);
            apL_[i].push(l + dl * 0.6f); apR_[i].push(r + dr * 0.6f);
            l = dl - l * 0.6f; r = dr - r * 0.6f;
        }
        float o[8], s = 0;
        mod_ += 0.7f / fs_; if (mod_ > 1) mod_ -= 1;
        for (int i = 0; i < 8; ++i)
        {
            const float m = (i & 1 ? 1.0f : -1.0f) * 6.0f * fastSin(mod_ + 0.125f * (float)i);
            float v = line_[i].read(dl_[i] + m);
            lp_[i] += (1.0f - damp_) * (v - lp_[i]);
            o[i] = lp_[i] * g_[i]; s += o[i];
        }
        s *= 0.25f;   // Householder: x - 2/N * sum
        for (int i = 0; i < 8; ++i) line_[i].push(o[i] - s + (i < 4 ? l : r) * 0.35f);
        outL = (o[0] + o[2] + o[4] + o[6]) * 0.35f;
        outR = (o[1] + o[3] + o[5] + o[7]) * 0.35f;
        shimL_ = outL; shimR_ = outR;
    }
    float shimL_ = 0, shimR_ = 0;
private:
    float fs_ = 44100, size_ = 1, damp_ = 0.4f, mod_ = 0;
    Delay line_[8]; float len_[8] = {}, dl_[8] = {}, g_[8] = {}, lp_[8] = {};
    Delay apL_[4], apR_[4]; int apLen_[4] = {};
    Delay pre_;
};

// ---------------------------------------------------------------- pitch shifter (2 crossfaded grains)
struct PitchShift
{
    Delay d; float phase = 0; int win = 2048;
    void prepare(double fs) { win = (int)(fs * 0.05); d.prepare(win * 2 + 16); phase = 0; }
    void reset() { d.reset(); phase = 0; }
    inline float tick(float x, float ratio)
    {
        d.push(x);
        phase += (1.0f - ratio) / (float)win;
        phase -= std::floor(phase);
        const float p2 = phase + 0.5f - std::floor(phase + 0.5f);
        const float a = d.read(1.0f + phase * (float)win), b = d.read(1.0f + p2 * (float)win);
        const float wa = 1.0f - std::fabs(phase * 2.0f - 1.0f), wb = 1.0f - std::fabs(p2 * 2.0f - 1.0f);
        return a * wa + b * wb;
    }
};

// ---------------------------------------------------------------- the chain
class Engine
{
public:
    void prepare(double fs)
    {
        fs_ = (float)fs;
        for (int c = 0; c < 2; ++c)
        {
            modD_[c].prepare((int)(fs * 0.05) + 8);
            tapeD_[c].prepare((int)(fs * 0.05) + 8);
            dly_[c].prepare((int)(fs * 4.2) + 8);
            buf_[c].prepare((int)(fs * 4.5) + 8);
            ps_[c].prepare(fs);
        }
        verb_.prepare(fs);
        shimPs_.prepare(fs);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            modD_[c].reset(); tapeD_[c].reset(); dly_[c].reset(); buf_[c].reset(); ps_[c].reset();
            flt_[c].reset(); form1_[c].reset(); form2_[c].reset(); lowS_[c].reset(); tiltL_[c].reset(); tiltH_[c].reset();
            airHp_[c].reset(); ageLp_[c].reset(); dlyLp_[c].reset(); dlyHp_[c].reset(); noiseHp_[c].reset();
            for (auto& a : ap_[c]) a = 0;
            held_[c] = 0; dlyFb_[c] = 0; env_[c] = 0; fbPh_[c] = 0;
        }
        verb_.reset(); shimPs_.reset();
        rmsIn_ = rmsOut_ = 0; ag_ = agTarget_ = 1;
        compEnv_ = 0; gateEnv_ = 0; gateOpen_ = 1; sideLow_ = sideLow2_ = 0; holdCnt_ = 0; gateSm_ = 1; readOff_ = 0; tsSpeed_ = 1; tsPos_ = 0; sliceActive_ = false;
        for (float& v : cur_) v = 0; first_ = true;
    }

    // targets: kNumTargets values in 0..1, steps: 16 values 0..1 for sequenced modes.
    // ppq / bpm: host position (ppq advances internally when the transport is stopped).
    void process(const float* const* in, float* const* out, int n, const float* targets, const float* steps,
                 double ppqStart, double bpm, uint32_t seed)
    {
        // smooth targets once per block (continuous ones glide, discrete ones snap)
        for (int i = 0; i < kNumTargets; ++i)
        {
            const bool discrete = (i == T_DTYPE || i == T_FTYPE || i == T_FSHAPE || i == T_MTYPE || i == T_GPAT);
            if (first_ || discrete) cur_[i] = targets[i];
            else cur_[i] += (targets[i] - cur_[i]) * 0.35f;
        }
        first_ = false;
        const float* t = cur_;
        const float spb = 60.0f / (float)std::max(30.0, std::min(300.0, bpm));   // seconds per beat
        const double beatsPerSample = 1.0 / (spb * fs_);

        // ---- per-block coefficients
        const int dtype = std::min(3, (int)(t[T_DTYPE] * 4.0f));
        const float drive = t[T_DRIVE];
        const float driveGain = 1.0f + drive * drive * 30.0f;
        const float bits = t[T_BITS] > 0.001f ? std::pow(2.0f, 16.0f - 13.0f * t[T_BITS]) : 0.0f;
        const int holdN = t[T_SRR] > 0.001f ? 1 + (int)(t[T_SRR] * t[T_SRR] * 40.0f) : 1;
        const int ftype = std::min(3, (int)(t[T_FTYPE] * 4.0f));
        const float fk = 2.0f - 1.92f * t[T_RES];
        const int fshape = std::min(6, (int)(t[T_FSHAPE] * 7.0f));
        const float fRateBeats = divFromCtl(t[T_FRATE]);
        const float cutBase = t[T_CUT];
        const bool useFilter = cutBase < 0.995f || t[T_FMOD] > 0.001f || ftype != 0;
        const float semis = (t[T_PITCH] - 0.5f) * 48.0f;
        const int mtype = std::min(4, (int)(t[T_MTYPE] * 5.0f));
        const float mRateHz = 0.05f + t[T_MRATE] * t[T_MRATE] * 9.0f;
        const float gateBeats = divFromCtl(t[T_GRATE]);
        const uint16_t pat = kGatePatterns[std::min(15, (int)(t[T_GPAT] * 16.0f))];
        const float dBeats = divFromCtl(t[T_DTIME]);
        const float dSamples = std::min(dBeats * spb * fs_, (float)dly_[0].mask - 8.0f);
        const float dfb = std::min(0.97f, t[T_DFB] * 1.02f);
        if (t[T_DMIX] > 0.001f) { const float dt = 400.0f + t[T_DTONE] * t[T_DTONE] * 15000.0f; dlyLp_[0].lowPass(dt, fs_); dlyLp_[1] = dlyLp_[0]; dlyHp_[0].highPass(80.0, fs_); dlyHp_[1] = dlyHp_[0]; }
        if (t[T_VMIX] > 0.001f) verb_.set(t[T_VSIZE], t[T_VDEC], t[T_VDAMP]);
        const float lowDb = (t[T_LOW] - 0.5f) * 24.0f, tiltDb = (t[T_TILT] - 0.5f) * 16.0f;
        if (std::fabs(lowDb) > 0.1f) { lowS_[0].lowShelf(120.0, fs_, lowDb); lowS_[1] = lowS_[0]; }
        if (std::fabs(tiltDb) > 0.1f) { tiltL_[0].lowShelf(900.0, fs_, -tiltDb * 0.5f); tiltH_[0].highShelf(900.0, fs_, tiltDb * 0.5f); tiltL_[1] = tiltL_[0]; tiltH_[1] = tiltH_[0]; }
        if (t[T_AIR] > 0.001f) { airHp_[0].highPass(3500.0, fs_); airHp_[1] = airHp_[0]; }
        if (t[T_AGE] > 0.001f) { ageLp_[0].lowPass(18000.0 - 15000.0 * t[T_AGE], fs_); ageLp_[1] = ageLp_[0]; }
        if (t[T_RISER] > 0.001f || t[T_NOISE] > 0.001f) { noiseHp_[0].highPass(200.0 + 9000.0 * t[T_RISER], fs_); noiseHp_[1] = noiseHp_[0]; }
        const float ringHz = 30.0f + t[T_RFREQ] * t[T_RFREQ] * 2400.0f;
        const float compThr = 1.0f - 0.9f * t[T_COMP];
        const float width = t[T_WIDTH] * 2.0f;
        const float wet = t[T_WET];
        const float gateCoeff = 0.02f * std::pow(0.05f, t[T_GSM]);
        // sequence rate: five speeds, the middle one is the usual one
        const int sr = std::max(0, std::min(4, (int)std::lround(targets[T_SRATE] * 4.0f)));
        static const float kStepsPerBeat[5] = { 1.0f, 2.0f, 4.0f, 6.0f, 8.0f }, kPerBeat[5] = { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
        const float stepsPerBeat = kStepsPerBeat[sr], perBeat = kPerBeat[sr];
        const float gateThr = t[T_NGATE] * t[T_NGATE] * 0.35f, monoCoeff = 1.0f - std::exp(-kTwoPi * 220.0f / fs_);
        static const float vowF1[5] = { 800, 400, 270, 450, 325 }, vowF2[5] = { 1150, 1900, 2300, 800, 700 };

        double ppq = ppqStart;
        for (int i = 0; i < n; ++i)
        {
            const float dryL = in[0][i], dryR = in[1][i];
            float x[2] = { dryL, dryR };
            const double beat = ppq;
            const float step16f = (float)(beat * stepsPerBeat);
            const int step16 = ((int)std::floor(step16f)) & 15;
            const float stepVal = steps[step16];

            if (gateThr > 0.0f)
            {
                const float lv = std::max(std::fabs(dryL), std::fabs(dryR));
                gateEnv_ += (lv - gateEnv_) * (lv > gateEnv_ ? 0.05f : 0.0008f);
                gateOpen_ += ((gateEnv_ > gateThr ? 1.0f : 0.0f) - gateOpen_) * 0.004f;
                x[0] *= gateOpen_; x[1] *= gateOpen_;
            }

            // ---- buffer FX: record, then maybe play back a repeated/reversed/slowed slice
            for (int c = 0; c < 2; ++c) buf_[c].push(x[c]);
            const bool bufFx = t[T_STUT] > 0.001f || t[T_REV] > 0.001f || t[T_TSTOP] > 0.001f || t[T_SCR] > 0.001f;
            if (bufFx)
            {
                const float sliceBeats = 0.25f;
                const int sliceIdx = (int)std::floor(beat / sliceBeats);
                if (sliceIdx != lastSlice_)
                {
                    lastSlice_ = sliceIdx;
                    Rng r; r.s = seed ^ (uint32_t)(sliceIdx * 2654435761u);
                    sliceActive_ = r.next() < t[T_STUT] * 0.8f;
                    sliceRev_ = r.next() < t[T_REV];
                    sliceLen_ = sliceBeats * spb * fs_ * (r.next() < 0.5f ? 0.5f : 1.0f);
                    slicePos_ = 0;
                }
                float rd = 1.0f;
                if (sliceActive_ || sliceRev_)
                {
                    slicePos_ += 1.0f;
                    if (sliceRev_) rd = std::min(2.0f * slicePos_, (float)buf_[0].mask - 4.0f);
                    else { const float L = std::max(64.0f, sliceLen_); rd = L + slicePos_ - std::fmod(slicePos_, L); }
                    rd = std::max(1.0f, rd);
                }
                // tape stop: once per bar, the last beat slows to a halt
                if (t[T_TSTOP] > 0.001f)
                {
                    const float inBar = (float)(beat - 4.0 * std::floor(beat / 4.0));
                    const float zone = 4.0f - t[T_TSTOP] * 2.0f;
                    if (inBar > zone) { const float k = (inBar - zone) / (4.0f - zone); tsSpeed_ = std::max(0.0f, 1.0f - k); }
                    else tsSpeed_ = 1.0f;
                    readOff_ += 1.0f - tsSpeed_;
                    if (tsSpeed_ >= 1.0f) readOff_ *= 0.995f;
                    rd = std::max(rd, 1.0f + std::min(readOff_, (float)buf_[0].mask - 8.0f));
                }
                if (t[T_SCR] > 0.001f)
                {
                    const float ph = (float)(beat * 2.0 * perBeat - std::floor(beat * 2.0 * perBeat));
                    rd += t[T_SCR] * 0.12f * spb * fs_ * (0.5f - 0.5f * std::cos(kTwoPi * ph));
                }
                if (rd > 1.0f) for (int c = 0; c < 2; ++c) x[c] = buf_[c].read(rd);
            }

            // ---- ring mod
            if (t[T_RING] > 0.001f)
            {
                const float hz = t[T_PSEQ] > 0.001f ? ringHz * (0.5f + stepVal * 2.0f) : ringHz;
                ringPh_ += hz / fs_; ringPh_ -= std::floor(ringPh_);
                const float m = fastSin(ringPh_);
                for (int c = 0; c < 2; ++c) x[c] = lerp(x[c], x[c] * m, t[T_RING]);
            }
            // ---- crush
            if (bits > 0.0f || holdN > 1)
            {
                if (++holdCnt_ >= holdN) { holdCnt_ = 0; for (int c = 0; c < 2; ++c) held_[c] = bits > 0 ? std::round(x[c] * bits) / bits : x[c]; }
                for (int c = 0; c < 2; ++c) x[c] = held_[c];
            }
            // ---- drive
            if (drive > 0.001f)
            {
                for (int c = 0; c < 2; ++c)
                {
                    float v = x[c] * driveGain;
                    switch (dtype)
                    {
                        case 0: v = fastTanh(v); break;
                        case 1: v = fastTanh(v + 0.3f) - 0.291f; break;                    // tube-ish asymmetry
                        case 2: v = std::max(-0.6f, std::min(0.6f, v)) * 1.5f; break;        // hard fuzz
                        default: v = std::sin(v * 0.8f); break;                              // wavefold
                    }
                    x[c] = v / (1.0f + drive * 1.5f);
                }
            }
            // ---- filter
            if (useFilter)
            {
                float mod = 0.0f;
                if (t[T_FMOD] > 0.001f)
                {
                    const float ph = (float)(beat / fRateBeats - std::floor(beat / fRateBeats));
                    switch (fshape)
                    {
                        case 0: mod = fastSin(ph); break;
                        case 1: mod = 1.0f - 4.0f * std::fabs(ph - 0.5f); break;
                        case 2: mod = 2.0f * ph - 1.0f; break;
                        case 3: mod = ph < 0.5f ? 1.0f : -1.0f; break;
                        case 4: { const int k = (int)std::floor(beat / fRateBeats); Rng r; r.s = seed + (uint32_t)k * 747796405u; mod = r.bi(); break; }
                        case 5: mod = stepVal * 2.0f - 1.0f; break;
                        default: mod = std::min(1.0f, (env_[0] + env_[1]) * 4.0f) * 2.0f - 1.0f; break;
                    }
                }
                const float c01 = clamp01(cutBase + mod * t[T_FMOD] * 0.5f);
                const float hz = 30.0f * std::pow(600.0f, c01);
                const float g = svfG(hz, fs_);
                for (int c = 0; c < 2; ++c)
                {
                    env_[c] += (std::fabs(x[c]) - env_[c]) * 0.002f;
                    x[c] = flt_[c].tick(x[c], g, fk, ftype);
                    if (t[T_RES] > 0.6f) x[c] = fastTanh(x[c]);
                }
            }
            // ---- formant
            if (t[T_FORM] > 0.001f)
            {
                float vp = t[T_FMOVE] > 0.5f ? t[T_FVOW] + (stepVal - 0.5f) * t[T_PSEQ] : t[T_PSEQ] > 0.001f ? stepVal : t[T_FVOW];
                vp = clamp01(vp) * 3.999f;
                const int vi = (int)vp; const float vf = vp - (float)vi;
                const float f1 = lerp(vowF1[vi], vowF1[vi + 1], vf), f2 = lerp(vowF2[vi], vowF2[vi + 1], vf);
                const float g1 = svfG(f1, fs_), g2 = svfG(f2, fs_);
                for (int c = 0; c < 2; ++c)
                {
                    const float y = form1_[c].tick(x[c], g1, 0.12f, 1) + 0.7f * form2_[c].tick(x[c], g2, 0.1f, 1);
                    x[c] = lerp(x[c], y * 0.9f, t[T_FORM]);
                }
            }
            // ---- EQ / air / comp
            for (int c = 0; c < 2; ++c)
            {
                if (std::fabs(lowDb) > 0.1f) x[c] = lowS_[c].tick(x[c]);
                if (std::fabs(tiltDb) > 0.1f) x[c] = tiltH_[c].tick(tiltL_[c].tick(x[c]));
                if (t[T_AIR] > 0.001f) x[c] += fastTanh(airHp_[c].tick(x[c]) * 4.0f) * t[T_AIR] * 0.35f;
            }
            if (t[T_COMP] > 0.001f)
            {
                const float lv = std::max(std::fabs(x[0]), std::fabs(x[1]));
                compEnv_ += (lv - compEnv_) * (lv > compEnv_ ? 0.01f : 0.0004f);
                float gr = compEnv_ > compThr ? std::pow(compThr / compEnv_, 0.7f) : 1.0f;
                const float makeup = 1.0f + t[T_COMP] * 1.2f;
                x[0] *= gr * makeup; x[1] *= gr * makeup;
            }
            // ---- pitch
            if (t[T_PMIX] > 0.001f)
            {
                float st = semis;
                if (t[T_PSEQ] > 0.001f && t[T_RING] <= 0.001f && t[T_FORM] <= 0.001f)
                {
                    static const float scale[8] = { 0, 12, 7, -12, 5, 19, -5, 24 };
                    st += scale[std::min(7, (int)(stepVal * 8.0f))] * t[T_PSEQ];
                }
                const float ratio = std::pow(2.0f, st / 12.0f);
                for (int c = 0; c < 2; ++c) x[c] = lerp(x[c], ps_[c].tick(x[c], ratio), t[T_PMIX]);
            }
            // ---- modulation
            if (t[T_MMIX] > 0.001f)
            {
                modPh_ += mRateHz / fs_; modPh_ -= std::floor(modPh_);
                for (int c = 0; c < 2; ++c)
                {
                    const float lfo = fastSin(modPh_ + (c ? 0.25f : 0.0f));
                    const float xo = x[c];
                    float y = xo;
                    switch (mtype)
                    {
                        case 0: { const float d = (8.0f + 6.0f * t[T_MDEPTH] * (1 + lfo)) * fs_ * 0.001f; y = modD_[c].read(d); modD_[c].push(xo); y = (xo + y) * 0.7f; break; }
                        case 1: { const float d = (0.3f + 3.5f * t[T_MDEPTH] * (1 + lfo)) * fs_ * 0.001f; const float w = modD_[c].read(d); modD_[c].push(xo + w * t[T_MFB] * 0.9f); y = (xo + w) * 0.7f; break; }
                        case 2: {   // phaser: 6 first-order allpasses
                            const float hz = 200.0f * std::pow(20.0f, 0.5f + 0.5f * lfo * t[T_MDEPTH]);
                            const float tn = std::tan(kPi * std::min(hz, fs_ * 0.45f) / fs_), a = (tn - 1.0f) / (tn + 1.0f);
                            float v = xo + fbPh_[c] * t[T_MFB] * 0.7f;
                            for (int k = 0; k < 6; ++k) { const float o = a * v + ap_[c][k]; ap_[c][k] = v - a * o; v = o; }
                            fbPh_[c] = v; y = (xo + v) * 0.7f; break; }
                        case 3: { const float d = (1.0f + 4.0f * t[T_MDEPTH] * (1 + lfo)) * fs_ * 0.001f; modD_[c].push(xo); y = modD_[c].read(d); break; }
                        default: {  // rotary: vibrato + tremolo
                            const float d = (1.0f + 2.5f * t[T_MDEPTH] * (1 + lfo)) * fs_ * 0.001f; modD_[c].push(xo); y = modD_[c].read(d) * (1.0f + 0.35f * lfo * t[T_MDEPTH]); break; }
                    }
                    x[c] = lerp(xo, y, t[T_MMIX]);
                }
            }
            // ---- tape
            if (t[T_TAPE] > 0.001f || t[T_AGE] > 0.001f || t[T_NOISE] > 0.001f)
            {
                wowPh_ += 0.55f / fs_; flPh_ += 6.5f / fs_; wowPh_ -= std::floor(wowPh_); flPh_ -= std::floor(flPh_);
                const float d = 1.5f + t[T_TAPE] * (2.5f * (1.0f + fastSin(wowPh_)) + 0.4f * (1.0f + fastSin(flPh_))) * fs_ * 0.001f;
                for (int c = 0; c < 2; ++c)
                {
                    tapeD_[c].push(x[c]);
                    float v = t[T_TAPE] > 0.001f ? tapeD_[c].read(d) : x[c];
                    if (t[T_AGE] > 0.001f) { v = ageLp_[c].tick(v); if (noiseRng_.next() < t[T_AGE] * 0.0006f) v += noiseRng_.bi() * 0.3f * t[T_AGE]; }
                    if (t[T_NOISE] > 0.001f) v += noiseHp_[c].tick(noiseRng_.bi()) * t[T_NOISE] * 0.03f;
                    x[c] = v;
                }
            }
            // ---- gate / pump / autopan
            if (t[T_GATE] > 0.001f)
            {
                const double gs = beat / gateBeats;
                const int gi = ((int)std::floor(gs)) & 15;
                const float gph = (float)(gs - std::floor(gs));
                const bool on = (pat >> (15 - gi)) & 1;
                const float target = on ? (gph < 0.85f ? 1.0f : 0.25f) : 0.0f;
                gateSm_ += (target - gateSm_) * gateCoeff;
                const float gg = 1.0f - t[T_GATE] * (1.0f - gateSm_);
                x[0] *= gg; x[1] *= gg;
            }
            if (t[T_DUCK] > 0.001f)
            {
                const float ph = (float)(beat * perBeat - std::floor(beat * perBeat));
                const float env = 1.0f - t[T_DUCK] * std::exp(-ph * 6.0f) * (ph < 0.02f ? ph / 0.02f : 1.0f);
                x[0] *= env; x[1] *= env;
            }
            if (t[T_PAN] > 0.001f)
            {
                const float ph = (float)(beat / gateBeats - std::floor(beat / gateBeats));
                const float p = fastSin(ph) * t[T_PAN];
                x[0] *= 1.0f - std::max(0.0f, p); x[1] *= 1.0f + std::min(0.0f, p);
            }
            // ---- delay (send)
            if (t[T_DMIX] > 0.001f)
            {
                float dl = dly_[0].read(dSamples), dr = dly_[1].read(dSamples);
                dl = dlyHp_[0].tick(dlyLp_[0].tick(dl)); dr = dlyHp_[1].tick(dlyLp_[1].tick(dr));
                if (t[T_DPP] > 0.5f) { dly_[0].push((x[0] + x[1]) * 0.5f + fastTanh(dr * dfb)); dly_[1].push(fastTanh(dl * dfb)); }
                else { dly_[0].push(x[0] + fastTanh(dl * dfb)); dly_[1].push(x[1] + fastTanh(dr * dfb)); }
                x[0] += dl * t[T_DMIX]; x[1] += dr * t[T_DMIX];
            }
            // ---- reverb (send)
            if (t[T_VMIX] > 0.001f)
            {
                float vl, vr;
                float sl = x[0], sr = x[1];
                if (t[T_SHIM] > 0.001f) { verb_.shimL_ = shimPs_.tick(verb_.shimL_, 2.0f); verb_.shimR_ = verb_.shimL_; }
                verb_.tick(sl, sr, t[T_SHIM] * 0.35f, vl, vr);
                x[0] += vl * t[T_VMIX] * 1.4f; x[1] += vr * t[T_VMIX] * 1.4f;
            }
            // ---- riser noise
            if (t[T_RISER] > 0.001f)
            {
                for (int c = 0; c < 2; ++c) x[c] += noiseHp_[c].tick(noiseRng_.bi()) * t[T_RISER] * t[T_RISER] * 0.25f;
            }
            // ---- auto level: keep the processed signal near the input level
            {
                const float pin = dryL * dryL + dryR * dryR, pout = x[0] * x[0] + x[1] * x[1];
                rmsIn_ += (pin - rmsIn_) * 0.00005f; rmsOut_ += (pout - rmsOut_) * 0.00005f;
                if ((i & 31) == 0)
                {
                    float g = rmsOut_ > 1e-9f ? std::sqrt((rmsIn_ + 1e-12f) / rmsOut_) : 1.0f;
                    g = std::max(0.125f, std::min(1.41f, g));
                    if (rmsIn_ < 1e-7f) g = std::min(g, 1.0f);   // silence in (tails): never boost
                    agTarget_ = g;
                }
                ag_ += (agTarget_ - ag_) * 0.0005f;
                const float k = 1.0f + (ag_ - 1.0f) * wet;
                x[0] *= k; x[1] *= k;
                // safety: soft limit far above full scale, catches any runaway
                x[0] = 2.0f * fastTanh(x[0] * 0.5f); x[1] = 2.0f * fastTanh(x[1] * 0.5f);
            }
            if (t[T_BMONO] > 0.001f)
            {
                const float s = (x[0] - x[1]) * 0.5f;
                sideLow_ += (s - sideLow_) * monoCoeff; sideLow2_ += (sideLow_ - sideLow2_) * monoCoeff;
                x[0] -= sideLow2_ * t[T_BMONO]; x[1] += sideLow2_ * t[T_BMONO];
            }
            // ---- width
            if (std::fabs(width - 1.0f) > 0.01f)
            {
                const float m = (x[0] + x[1]) * 0.5f, s = (x[0] - x[1]) * 0.5f * width;
                x[0] = m + s; x[1] = m - s;
            }
            out[0][i] = dryL + (x[0] - dryL) * wet;
            out[1][i] = dryR + (x[1] - dryR) * wet;
            ppq += beatsPerSample;
        }
    }

private:
    float fs_ = 44100;
    float cur_[kNumTargets] = {}; bool first_ = true;
    Delay modD_[2], tapeD_[2], dly_[2], buf_[2];
    PitchShift ps_[2], shimPs_;
    Reverb verb_;
    Svf flt_[2], form1_[2], form2_[2];
    Biquad lowS_[2], tiltL_[2], tiltH_[2], airHp_[2], ageLp_[2], dlyLp_[2], dlyHp_[2], noiseHp_[2];
    float ap_[2][6] = {}, fbPh_[2] = {}, held_[2] = {}, dlyFb_[2] = {}, env_[2] = {};
    float rmsIn_ = 0, rmsOut_ = 0, ag_ = 1, agTarget_ = 1;
    float compEnv_ = 0, gateSm_ = 1, readOff_ = 0, tsSpeed_ = 1, tsPos_ = 0;
    float ringPh_ = 0, modPh_ = 0, wowPh_ = 0, flPh_ = 0;
    float gateEnv_ = 0, gateOpen_ = 1, sideLow_ = 0, sideLow2_ = 0;
    int holdCnt_ = 0, lastSlice_ = -1;
    bool sliceActive_ = false, sliceRev_ = false; float sliceLen_ = 0, slicePos_ = 0;
    Rng noiseRng_;
};

} // namespace glaze

#endif

// Drives Glaze through the VST2 entry point the way an MPC does.
//   engine_test <glaze 1.0 library built for this computer>      (exit code 0 = all passed)
#include "../src/Glaze.cpp"
#include <chrono>
#include <cstdlib>
#include <dlfcn.h>
#include <map>

static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); std::printf(ok_ ? "ok    " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); if (!ok_) ++fails; } while (0)
static VstTimeInfo ti;
static std::atomic<bool> echo{false};
static std::mutex toldMutex; static std::map<int, float> told; static std::thread::id audio; static std::atomic<int> onAudio{0};
static VstIntPtr host(AEffect* e, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime) return (VstIntPtr)&ti;
    if (op == audioMasterAutomate && echo.load()) { if (std::this_thread::get_id() == audio) ++onAudio; { std::lock_guard<std::mutex> l(toldMutex); told[i] = v; } e->setParameter(e, i, v); }
    return 0;
}
typedef AEffect* (*Entry)(audioMasterCallback);
static float loopL[88200], loopR[88200];      // two seconds of drums and a chord at 120 BPM
static void makeLoop()
{
    uint32_t n = 1;
    for (int i = 0; i < 88200; ++i)
    {
        const float t = (float)i / 44100, beat = std::fmod(t, 0.5f), back = std::fmod(t + 0.5f, 1.0f), hat = std::fmod(t, 0.25f);
        n = n * 1664525u + 1013904223u; const float w = (float)(n >> 8) / 8388608.0f - 1.0f;
        float x = 0.45f * std::sin(2 * 3.14159f * 50 * beat + 6 * (1 - std::exp(-beat * 30))) * std::exp(-beat * 9) + 0.18f * w * std::exp(-back * 18) + 0.06f * w * std::exp(-hat * 60);
        float l = 0, r = 0; const float f[4] = { 220, 261.6f, 329.6f, 392 };
        for (int k = 0; k < 4; ++k) { l += 2 * std::fmod(f[k] * t, 1.0f) - 1; r += 2 * std::fmod(f[k] * 1.003f * t, 1.0f) - 1; }
        loopL[i] = x + 0.035f * l; loopR[i] = x + 0.035f * r;
    }
}
struct Mpc
{
    AEffect* e; long pos = 0;
    explicit Mpc(Entry f = VSTPluginMain) : e(f(host)) { e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher(e, effSetBlockSize, 0, 128, nullptr, 0); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0); wait(60); }
    ~Mpc() { e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    static void wait(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
    // plays the loop as fast as it can; returns interleaved audio
    std::vector<float> play(int blocks, bool silent = false, bool restart = true)
    {
        if (restart) pos = 0;
        std::vector<float> out; float L[128], R[128]; float* io[2] = { L, R };
        for (int b = 0; b < blocks; ++b)
        {
            ti.flags = kVstTransportPlaying | kVstTempoValid | kVstPpqPosValid; ti.tempo = 120; ti.ppqPos = (double)pos / 22050; ti.sampleRate = 44100; ti.samplePos = (double)pos;
            for (int i = 0; i < 128; ++i) { L[i] = silent ? 0 : loopL[(pos + i) % 88200]; R[i] = silent ? 0 : loopR[(pos + i) % 88200]; }
            e->processReplacing(e, io, io, 128); pos += 128;
            for (int i = 0; i < 128; ++i) { out.push_back(L[i]); out.push_back(R[i]); }
        }
        return out;
    }
    void live(int ms) { for (int t = 0; t < ms; t += 5) { play(2, false, false); wait(5); } }
    float norm(int i) { return e->getParameter(e, i); }
    void put(int i, float n) { e->setParameter(e, i, n); }
    std::vector<uint8_t> state() { void* p = nullptr; const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0); return { (uint8_t*)p, (uint8_t*)p + n }; }
    void load(std::vector<uint8_t>& s) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)s.size(), s.data(), 0); }
    Glaze& g() { return *static_cast<Glaze*>(e->object); }
    float get(int i) { return g().get(i); }
    void tap(int i, float plain) { const float n = g().param(i).toNormalised(plain); put(i, n); live(90); put(i, n); live(120); }
};
static double rms(const std::vector<float>& a, size_t from = 0) { double s = 0; for (size_t i = from; i < a.size(); ++i) s += a[i] * a[i]; return std::sqrt(s / (double)(a.size() - from)); }
static double diff(const std::vector<float>& a, const std::vector<float>& b, size_t from = 0) { double s = 0; for (size_t i = from; i < a.size(); ++i) s += (a[i] - b[i]) * (double)(a[i] - b[i]); return std::sqrt(s / (double)(a.size() - from)); }

int main(int argc, char** argv)
{
    audio = std::this_thread::get_id();
    makeLoop();
    if (argc > 1)
    {
        void* so = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL); Entry old = so ? (Entry)dlsym(so, "VSTPluginMain") : nullptr;
        if (!old) { std::printf("can't open %s\n", argv[1]); return 2; }
        int exact = 0; double worst = 0; Rng rng;
        for (int k = 0; k < 72; ++k)
        {
            Mpc a(old); a.put(kEngine, (float)(k / 12) / 5); a.put(kMode, (float)(k % 12) / 11);
            for (int i : { (int)kEffect, (int)kM1, (int)kM2, (int)kM3, (int)kM4, (int)kMix }) a.put(i, rng.next());
            a.put(kFlip, (float)(k & 1)); a.put(kInput, 0.6f); a.put(kOutput, 0.55f);
            auto s = a.state(); Mpc a2(old); a2.load(s); Mpc b; b.load(s);
            const auto x = a2.play(700), y = b.play(700); const double d = diff(x, y); exact += d == 0; worst = std::max(worst, d);
        }
        CHECK(exact == 72, "projects from 1.0 sound exactly the same in all 72 modes (%d identical, worst difference %g)", exact, worst);
        // automation written in 1.0: Effect, Mode and Engine moving while it plays
        Mpc a(old), b; double d = 0, lv = 0;
        for (int t = 0; t < 600; ++t)
        {
            const float v = 0.5f + 0.5f * std::sin(t * 0.02f); for (Mpc* m : { &a, &b }) { m->put(kEffect, v); if (t == 200) m->put(kMode, 5.0f / 11); if (t == 400) m->put(kEngine, 1.0f); }
            const auto x = a.play(1, false, false), y = b.play(1, false, false); if (t < 200 || (t > 204 && t < 400)) { d += diff(x, y); lv += rms(x); }
            if (t == 599) CHECK(b.get(at(0, eOn)) == 0 && b.get(at(5, eOn)) == 1 && b.get(at(5, eMode)) == 5, "1.0 automation of Engine still switches from one engine to another");
        }
        CHECK(d < lv * 0.05, "1.0 automation follows within a block (difference %.1f%%)", 100 * d / lv);
    }
    echo = true;
    {
        Mpc m;
        for (int e = 0; e < kEngines; ++e)
        {
            bool all = true, on = true, shown = true;
            for (int p = 1; p <= kFactory; ++p)
            {
                if (p == 3) m.tap(at(e, eOn), 0);
                m.tap(at(e, ePreset), (float)p);
                const FactoryPreset& f = kPresets[e][p - 1];
                all &= m.get(at(e, eMode)) == f.mode && std::fabs(m.get(at(e, eAmount)) - f.amount) < 0.1f && std::fabs(m.get(at(e, eM4)) - f.m[3]) < 0.1f && m.get(at(e, ePreset)) == p;
                on &= m.get(at(e, eOn)) == 1;
                std::lock_guard<std::mutex> l(toldMutex); shown &= std::fabs(told[at(e, eMode)] - f.mode / 11.0f) < 1e-4f;
            }
            CHECK(all && on && shown, "%s: every preset loads, switches the engine on, stays selected and reaches the screen", kEngineNames[e]);
            m.tap(at(e, eM1), 3); CHECK(m.get(at(e, ePreset)) == 0, "%s: turning a control makes it your own settings", kEngineNames[e]);
            m.tap(at(e, eOn), 0); CHECK(m.get(at(e, eOn)) == 0, "%s: switches off", kEngineNames[e]);
            m.tap(at(e, eMode), 7); CHECK(m.get(at(e, eOn)) == 1 && m.get(at(e, eMode)) == 7, "%s: tapping a mode switches it back on", kEngineNames[e]);
        }
        bool others = true; for (int e = 0; e < kEngines; ++e) others &= m.get(at(e, eMode)) == 7 && m.get(at(e, eOn)) == 1;
        CHECK(others, "all six engines keep their own settings at the same time");
        auto s = m.state(); Mpc n; n.load(s); n.live(200); auto s2 = n.state(); int bad = 0; for (int i = kFirst; i < kNumParams; ++i) bad += std::fabs(m.norm(i) - n.norm(i)) > 1e-5f;
        CHECK(bad == 0, "a saved project comes back unchanged (%d differ)", bad);
        Mpc q; q.load(s); Mpc::wait(150); bad = 0; for (int i = kFirst; i < kNumParams; ++i) bad += std::fabs(m.norm(i) - q.norm(i)) > 1e-5f;
        CHECK(bad == 0, "also when it is loaded while no audio runs (%d differ)", bad);
        CHECK(onAudio == 0, "the MPC is never called from the audio thread (%d)", onAudio.load());
    }
    {   // off means off, and no old echoes when it comes back
        Mpc m; const auto dry = [&] { Mpc d; d.put(at(0, eOn), 0); d.live(60); return d.play(600); }();
        std::vector<float> in; for (int i = 0; i < 600 * 128; ++i) { in.push_back(loopL[i % 88200]); in.push_back(loopR[i % 88200]); }
        CHECK(diff(dry, in) < 1e-6, "with every engine off the sound passes untouched (%g)", diff(dry, in));
        m.tap(at(0, ePreset), 3); m.play(600); m.put(at(0, eOn), 0); m.live(100); m.play(20, true); m.put(at(0, eOn), 1); m.wait(30);
        const auto back = m.play(300, true); CHECK(rms(back) < 1e-5, "an engine that comes back on starts clean (%g)", rms(back));
        float step = 0; Mpc c; c.tap(at(3, ePreset), 3); auto a = c.play(100); c.put(at(3, eOn), 0); auto b = c.play(20, false, false); a.insert(a.end(), b.begin(), b.end());
        for (size_t i = 25000; i + 2 < a.size(); ++i) step = std::max(step, std::fabs(a[i + 2] - a[i])); std::printf("      largest step around a switch: %.2f\n", step);
    }
    echo = false;
    std::printf("\nengine  preset             level   change\n");
    std::vector<float> plain; { Mpc d; d.put(at(0, eOn), 0); d.wait(30); plain = d.play(1400); }
    for (int e = 0; e < kEngines; ++e)
    {
        std::vector<std::vector<float>> all;
        for (int p = 0; p < kFactory; ++p)
        {
            Mpc m; m.put(at(0, eOn), 0); m.put(at(e, ePreset), (p + 1) / 12.0f); m.wait(60); all.push_back(m.play(1400));
            const auto& x = all.back(); const double lv = 20 * std::log10(rms(x, 90000) / rms(plain, 90000)), ch = 100 * diff(x, plain, 90000) / rms(plain, 90000); float pk = 0; bool fin = true; for (float v : x) { pk = std::max(pk, std::fabs(v)); fin &= std::isfinite(v); }
            std::printf("%-7s %-17s %+5.1f dB %5.0f%%  peak %.2f%s\n", kEngineNames[e], kPresets[e][p].name, lv, ch, pk, !fin || ch < 8 || lv < -9 || lv > 4 || pk > 1.6f ? "   <<<" : "");
            if (!fin) ++fails;
        }
        double nearest = 1e9; int a = 0, b = 0; for (int i = 0; i < kFactory; ++i) for (int j = 0; j < i; ++j) { const double d = diff(all[i], all[j], 90000) / rms(plain, 90000); if (d < nearest) { nearest = d; a = i; b = j; } }
        CHECK(nearest > 0.05, "%s: no two presets sound the same (closest %s / %s, %.0f%%)", kEngineNames[e], kPresets[e][a].name, kPresets[e][b].name, nearest * 100);
    }
    {   // load
        Mpc m; const float heavy[6] = { 2, 8, 10, 11, 1, 6 }; auto cost = [&] { m.play(300); const auto t = std::chrono::steady_clock::now(); m.play(2000); return 100 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / (2000 * 128 / 44100.0); };
        for (int e = 0; e < kEngines; ++e) { m.put(at(e, ePreset), heavy[e] / 12); m.wait(60); std::printf("      %d engine%s on: %.2f%% of one core here\n", e + 1, e ? "s" : "", cost()); }
    }
    std::printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    std::fflush(stdout); _exit(fails ? 1 : 0);
}

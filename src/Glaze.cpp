// Glaze.cpp - ECHOSCAPE Glaze: one-knob finishing effects, 6 engines x 12 modes,
// with 4 macros, and a browser that loads UJAM Finisher .patch presets.
//
// SPDX-License-Identifier: MIT
//
// SIGNAL FLOW
//   in -> INPUT gain -> [ Engine: chain of modules configured by the current recipe ] -> MIX -> OUTPUT
//
//   recipe(engine, mode) + EFFECT (big knob) + MACRO 1..4 + FLIP  ->  internal targets (glaze_recipes.h)
//   The chain itself is in glaze_dsp.h. Rhythmic modes follow the MPC's tempo and song position
//   (and run on an internal clock at the current tempo when the transport is stopped).
//
// PRESETS
//   Bank (engine) -> Folder -> Preset browses the Finisher preset folders (see glaze_presets.h).
//   Picking a preset sets Engine, Mode, Effect, Macros, Input, Output and Flip. A worker thread
//   does the file reading; the audio thread never touches the disk.

#include "mpc_plugin.h"
#include "dsp/smoother.h"

#include "glaze_dsp.h"
#include "glaze_recipes.h"
#include "glaze_presets.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

using namespace glaze;

namespace {
enum P {
    kOutput = 0, kEngine, kMode, kEffect, kM1, kM2, kM3, kM4, kInput, kMix, kFlip,
    kBank, kFolder, kPreset,
    kLoaded, kModeName, kL1, kL2, kL3, kL4,
    kNumParams };
}

class Glaze : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Glaze";
        i.vendor = "ECHOSCAPE";
        i.uniqueId = MPC_FOURCC('E', 'r', 'r', 'E');   // == "uid" in plugin.json
        i.version = 1000;
        i.isInstrument = false;
        i.numInputs = 2; i.numOutputs = 2;
        return i;
    }

    Glaze() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        std::vector<std::string> engines(kEngineNames, kEngineNames + kEngines);
        std::vector<std::string> modes;
        for (int m = 0; m < kModes; ++m) modes.push_back(std::to_string(m + 1));
        addParam(floatParam("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));         // param 0: harmless
        addParam(choiceParam("engine", "Engine", engines, 0));
        addParam(choiceParam("mode", "Mode", modes, 0));
        addParam(floatParam("effect", "Effect", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("m1", "Macro 1", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("m2", "Macro 2", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("m3", "Macro 3", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("m4", "Macro 4", 0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam("input", "Input", -24.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        addParam(boolParam("flip", "Flip", false));
        addParam(choiceParam("bank", "Bank", engines, 0));
        addParam(floatParam("folder", "Folder", 0.0f, 1.0f, 0.0f));
        addParam(floatParam("preset", "Preset", 0.0f, 1.0f, 0.0f));
        auto ro = [&](const char* id, const char* name) { Param p = floatParam(id, name, 0.0f, 1.0f, 0.0f); p.automatable = false; addParam(p); };
        ro("loaded", "Loaded"); ro("modename", "Mode Name");
        ro("l1", "Macro 1 Name"); ro("l2", "Macro 2 Name"); ro("l3", "Macro 3 Name"); ro("l4", "Macro 4 Name");
        if (numParams() != kNumParams) mpc::log("Glaze: parameter count mismatch");

        // one program per engine, each on a signature mode
        const int sig[kEngines] = { 0, 1, 0, 0, 0, 2 };
        for (int e = 0; e < kEngines; ++e)
        {
            std::vector<float> v((size_t)kBank);
            for (int i = 0; i < kBank; ++i) v[(size_t)i] = param(i).def;
            v[kEngine] = (float)e; v[kMode] = (float)sig[e];
            if (e == 4) { v[kEffect] = 0.0f; }            // Boost: start un-swept
            std::string nm = std::string(kEngineNames[e]) + " - " + kRecipes[e][sig[e]].name;
            addProgram(nm.c_str(), v);
        }
        worker_ = std::thread([this] { workerMain(); });
    }

    ~Glaze() override { quit_.store(true); if (worker_.joinable()) worker_.join(); }

    void prepare(double sampleRate, int) override
    {
        engine_.prepare(sampleRate);
        inG_.setTime(30.0f, sampleRate); outG_.setTime(30.0f, sampleRate); mix_.setTime(30.0f, sampleRate);
    }
    void reset() override
    {
        engine_.reset();
        inG_.snap(db(get(kInput))); outG_.snap(db(get(kOutput))); mix_.snap(get(kMix) * 0.01f);
        internalPpq_ = 0.0;
        resync_.store(true);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int e = getInt(kEngine), m = getInt(kMode);
        const Recipe& r = kRecipes[e][m];
        const float macros[4] = { get(kM1) * 0.01f, get(kM2) * 0.01f, get(kM3) * 0.01f, get(kM4) * 0.01f };
        float targets[kNumTargets];
        evalRecipe(r, get(kEffect) * 0.01f, macros, getBool(kFlip), targets);
        if (e != lastE_ || m != lastM_) { recipeSteps(r, steps_); lastE_ = e; lastM_ = m; }

        double bpm = ctx.transport.tempoValid ? ctx.transport.bpm : 120.0;
        double ppq;
        if (ctx.transport.playing && ctx.transport.ppqValid) { ppq = ctx.transport.ppqPos; internalPpq_ = ppq; }
        else ppq = internalPpq_;
        internalPpq_ = ppq + (double)ctx.numFrames * bpm / (60.0 * ctx.sampleRate);

        inG_.setTarget(db(get(kInput))); outG_.setTarget(db(get(kOutput))); mix_.setTarget(get(kMix) * 0.01f);
        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        // process in chunks of up to 128 so the scratch buffers stay small
        int done = 0;
        while (done < ctx.numFrames)
        {
            const int n = std::min(128, ctx.numFrames - done);
            for (int i = 0; i < n; ++i) { const float g = inG_.process(); dryL_[i] = inL[done + i]; dryR_[i] = inR[done + i]; inBufL_[i] = dryL_[i] * g; inBufR_[i] = dryR_[i] * g; }
            const float* in2[2] = { inBufL_, inBufR_ };
            float* out2[2] = { wetL_, wetR_ };
            engine_.process(in2, out2, n, targets, steps_, ppq + (double)done * bpm / (60.0 * ctx.sampleRate), bpm, r.seed);
            for (int i = 0; i < n; ++i)
            {
                const float mx = mix_.process(), g = outG_.process();
                outL[done + i] = (dryL_[i] + (wetL_[i] - dryL_[i]) * mx) * g;
                outR[done + i] = (dryR_[i] + (wetR_[i] - dryR_[i]) * mx) * g;
            }
            done += n;
        }
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        const int e = getInt(kEngine), m = getInt(kMode);
        switch (index)
        {
            case kMode: out = kRecipes[e][std::max(0, std::min(kModes - 1, (int)std::lround(plain)))].name; return true;
            case kModeName: out = kRecipes[e][m].name; return true;
            case kL1: case kL2: case kL3: case kL4: out = kRecipes[e][m].macro[index - kL1]; return true;
            case kFolder: case kPreset:
            {
                if (!libReady_.load(std::memory_order_acquire)) { out = "scanning..."; return true; }
                const int b = getInt(kBank);
                const float fn = index == kFolder ? plain : get(kFolder);
                const float pn = index == kPreset ? plain : get(kPreset);
                if (index == kFolder) { const PresetFolder* f = lib_.folder(b, fn); out = f ? f->name : "(no presets found)"; }
                else { const PresetFile* f = lib_.file(b, fn, pn); out = f ? f->name : "(no presets found)"; }
                if (out.size() > 32) out = out.substr(0, 31) + "~";
                return true;
            }
            case kLoaded: { std::string s; { std::lock_guard<std::mutex> lk(infoMutex_); s = loadedInfo_; } out = s; return true; }
            default: return false;
        }
    }

    void saveExtraState(std::vector<uint8_t>& out) override { out = { 'G', 'L', 'Z', '1' }; }
    void loadExtraState(const uint8_t*, size_t) override { resync_.store(true); }

private:
    static float db(float d) { return std::pow(10.0f, d * 0.05f); }

    void applyPatch(const PatchData& p, const std::string& presetName)
    {
        set(kEngine, (float)p.engine);
        set(kMode, (float)p.mode);
        set(kEffect, p.effect * 100.0f);
        set(kM1, p.macros[0] * 100.0f); set(kM2, p.macros[1] * 100.0f);
        set(kM3, p.macros[2] * 100.0f); set(kM4, p.macros[3] * 100.0f);
        set(kInput, p.inputDb); set(kOutput, p.outputDb);
        set(kFlip, p.flip ? 1.0f : 0.0f);
        std::lock_guard<std::mutex> lk(infoMutex_);
        loadedInfo_ = presetName + (p.modeName.empty() ? std::string() : "  [" + p.modeName + "]");
    }

    void workerMain()
    {
        lib_.build();
        libReady_.store(true, std::memory_order_release);
        mpc::log("Glaze: presets %s (%d files)", lib_.root.empty() ? "not found" : lib_.root.c_str(), lib_.count);
        const PresetFile* last = nullptr;
        bool first = true;
        int lastE = -1, lastM = -1;
        float roTick = 0.0f;
        while (!quit_.load(std::memory_order_acquire))
        {
            const PresetFile* cur = lib_.file(getInt(kBank), get(kFolder), get(kPreset));
            if (first || resync_.exchange(false)) { last = cur; first = false; }
            else if (cur != last)
            {
                last = cur;
                if (cur != nullptr)
                {
                    const PresetFolder* f = lib_.folder(getInt(kBank), get(kFolder));
                    PatchData pd;
                    if (PresetLibrary::parse(cur->path, getInt(kBank), f ? f->name : std::string(), pd)) applyPatch(pd, cur->name);
                    roTick += 0.0137f; if (roTick > 1.0f) roTick -= 1.0f;
                    setNormalised(kLoaded, roTick);
                }
            }
            // keep the read-only name parameters changing so the screen re-reads their text
            const int e = getInt(kEngine), m = getInt(kMode);
            if (e != lastE || m != lastM)
            {
                lastE = e; lastM = m;
                const float v = (float)(e * kModes + m) / (float)(kEngines * kModes - 1);
                setNormalised(kModeName, v);
                for (int k = 0; k < 4; ++k) setNormalised(kL1 + k, v);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }

    Engine engine_;
    float steps_[16] = {};
    int lastE_ = -1, lastM_ = -1;
    double internalPpq_ = 0.0;
    float inBufL_[128] = {}, inBufR_[128] = {}, wetL_[128] = {}, wetR_[128] = {}, dryL_[128] = {}, dryR_[128] = {};
    mpc::dsp::Smoother inG_, outG_, mix_;

    PresetLibrary lib_;
    std::atomic<bool> libReady_{false}, quit_{false}, resync_{true};
    std::mutex infoMutex_;           // UI thread <-> worker only
    std::string loadedInfo_ = "no preset loaded";
    std::thread worker_;
};

MPC_PLUGIN_ENTRY(Glaze)

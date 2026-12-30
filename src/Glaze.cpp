// Glaze.cpp - ECHOSCAPE Glaze: six finishing engines in a row, each with its own page, 12 modes and 12 presets.
//
// SPDX-License-Identifier: MIT
//
// SIGNAL FLOW
//   in -> INPUT -> NEO -> RETRO -> DYNAMO -> FLUXX -> BOOST -> MICRO -> MIX -> OUTPUT
//
//   Every engine is a complete chain of its own (glaze_dsp.h) and can be switched on and off by itself. An engine
//   that is off costs no processing. recipe(engine, mode) + Amount + four controls + Flip -> glaze_recipes.h.
//   Rhythmic modes follow the MPC's tempo and song position (or an internal clock while the transport is stopped).
//
// PARAMETERS
//   0..19   as in version 1.0. Output, Input and Mix are the plugin's own. Engine, Mode, Effect, Macro 1-4 and Flip are
//           a remote control for one engine: they do what they did in 1.0, so old projects and automation still work.
//   20..    13 for each engine, in the order of enum E.
//
// PRESETS
//   Each engine has 12 built-in presets (glaze_factory.h) and a browser for .patch preset files on the drive
//   (glaze_presets.h). A worker thread loads them; the audio thread never touches the disk.

#include "mpc_plugin.h"
#include "dsp/smoother.h"

#include "glaze_dsp.h"
#include "glaze_recipes.h"
#include "glaze_factory.h"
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
    kFirst };
// one engine's parameters
enum E { eOn, eMode, eAmount, eM1, eM2, eM3, eM4, eFlip, eIn, eLevel, ePreset, eFolder, eFile, kPerEngine };
constexpr int kNumParams = kFirst + kEngines * kPerEngine;
constexpr int at(int engine, int which) { return kFirst + engine * kPerEngine + which; }

// the seven values a preset sets, and the version 1.0 parameters that mirror them
constexpr int kVals = 7;
constexpr int kEngineVal[kVals] = { eMode, eAmount, eM1, eM2, eM3, eM4, eFlip };
constexpr int kRemoteVal[kVals] = { kMode, kEffect, kM1, kM2, kM3, kM4, kFlip };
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
        i.version = 2000;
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
        for (int k = 0; k < kEngines; ++k)
        {
            const std::string id = "e" + std::to_string(k) + "_", nm = std::string(kEngineNames[k]) + " ";
            auto fp = [&](const char* i, const char* n, float lo, float hi, float def, const char* unit, int dec) { addParam(floatParam((id + i).c_str(), (nm + n).c_str(), lo, hi, def, unit, dec)); };
            std::vector<std::string> presets(1, "Own settings");
            for (const FactoryPreset& f : kPresets[k]) presets.push_back(f.name);
            addParam(boolParam((id + "on").c_str(), (nm + "On").c_str(), k == 0));
            addParam(choiceParam((id + "mode").c_str(), (nm + "Mode").c_str(), modes, 0));
            fp("amount", "Amount", 0, 100, 50, "%", 0);
            fp("m1", "Control 1", 0, 100, 50, "%", 0); fp("m2", "Control 2", 0, 100, 50, "%", 0);
            fp("m3", "Control 3", 0, 100, 50, "%", 0); fp("m4", "Control 4", 0, 100, 30, "%", 0);
            addParam(boolParam((id + "flip").c_str(), (nm + "Flip").c_str(), false));
            fp("in", "In", -24, 12, 0, "dB", 1); fp("level", "Level", -24, 12, 0, "dB", 1);
            addParam(choiceParam((id + "preset").c_str(), (nm + "Preset").c_str(), presets, 0));
            fp("folder", "Folder", 0, 1, 0, "", 2); fp("file", "File", 0, 1, 0, "", 2);
        }
        if (numParams() != kNumParams) mpc::log("Glaze: parameter count mismatch");

        // one program per engine, each on a signature mode
        const int sig[kEngines] = { 0, 1, 0, 0, 0, 2 };
        for (int e = 0; e < kEngines; ++e)
        {
            std::vector<float> v((size_t)kNumParams);
            for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = param(i).def;
            v[kEngine] = (float)e; v[kMode] = (float)sig[e];
            if (e == 4) v[kEffect] = 0.0f;                // Boost: start un-swept
            v[(size_t)at(0, eOn)] = 0.0f; v[(size_t)at(e, eOn)] = 1.0f;
            for (int k = 0; k < kVals; ++k) v[(size_t)at(e, kEngineVal[k])] = v[(size_t)kRemoteVal[k]];
            std::string nm = std::string(kEngineNames[e]) + " - " + kRecipes[e][sig[e]].name;
            addProgram(nm.c_str(), v);
        }
        worker_ = std::thread([this] { workerMain(); });
    }

    ~Glaze() override { quit_.store(true); if (worker_.joinable()) worker_.join(); }

    void prepare(double sampleRate, int) override
    {
        std::lock_guard<std::mutex> lk(clearMutex_);
        for (Slot& s : slot_)
        {
            s.fx.prepare(sampleRate); s.state.store(kClean); s.gain = 0.0f; s.lastMode = -1;
            s.in.setTime(30.0f, sampleRate); s.level.setTime(30.0f, sampleRate);
        }
        fade_ = (float)(1.0 / (0.012 * sampleRate));
        inG_.setTime(30.0f, sampleRate); outG_.setTime(30.0f, sampleRate); mix_.setTime(30.0f, sampleRate);
    }
    void reset() override
    {
        for (int e = 0; e < kEngines; ++e)
        {
            Slot& s = slot_[e];
            if (s.state.load(std::memory_order_acquire) == kRunning) { s.fx.reset(); s.state.store(kClean, std::memory_order_release); }
            s.gain = getBool(at(e, eOn)) ? 1.0f : 0.0f;
            s.in.snap(db(get(at(e, eIn)))); s.level.snap(db(get(at(e, eLevel))));
        }
        inG_.snap(db(get(kInput))); outG_.snap(db(get(kOutput))); mix_.snap(get(kMix) * 0.01f);
        internalPpq_ = 0.0;
        remoteEngine_ = getInt(kEngine);
        for (int k = 0; k < kVals; ++k) { remote_[k] = getNormalised(kRemoteVal[k]); remoteMoved_[k] = false; }
        engineMoved_ = false;
        resync_.store(true);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        followRemote();

        double bpm = ctx.transport.tempoValid ? ctx.transport.bpm : 120.0;
        double ppq;
        if (ctx.transport.playing && ctx.transport.ppqValid) { ppq = ctx.transport.ppqPos; internalPpq_ = ppq; }
        else ppq = internalPpq_;
        internalPpq_ = ppq + (double)ctx.numFrames * bpm / (60.0 * ctx.sampleRate);

        inG_.setTarget(db(get(kInput))); outG_.setTarget(db(get(kOutput))); mix_.setTarget(get(kMix) * 0.01f);
        bool run[kEngines], on[kEngines];
        float targets[kEngines][kNumTargets];
        const Recipe* recipe[kEngines];
        for (int e = 0; e < kEngines; ++e)
        {
            Slot& s = slot_[e];
            on[e] = getBool(at(e, eOn));
            run[e] = (on[e] || s.gain > 0.0f) && s.state.load(std::memory_order_acquire) != kDirty;
            if (!run[e]) continue;
            s.state.store(kRunning, std::memory_order_relaxed);
            const int m = getInt(at(e, eMode));
            recipe[e] = &kRecipes[e][m];
            const float macros[4] = { get(at(e, eM1)) * 0.01f, get(at(e, eM2)) * 0.01f, get(at(e, eM3)) * 0.01f, get(at(e, eM4)) * 0.01f };
            evalRecipe(s.classic.load(std::memory_order_relaxed) ? classicAssigns(e, m) : recipe[e]->a, get(at(e, eAmount)) * 0.01f, macros, getBool(at(e, eFlip)), targets[e]);
            if (m != s.lastMode) { recipeSteps(*recipe[e], s.steps); s.lastMode = m; }
            s.in.setTarget(db(get(at(e, eIn)))); s.level.setTarget(db(get(at(e, eLevel))));
        }

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        // process in chunks of up to 128 so the scratch buffers stay small
        int done = 0;
        while (done < ctx.numFrames)
        {
            const int n = std::min(128, ctx.numFrames - done);
            for (int i = 0; i < n; ++i) { const float g = inG_.process(); dryL_[i] = inL[done + i]; dryR_[i] = inR[done + i]; sigL_[i] = dryL_[i] * g; sigR_[i] = dryR_[i] * g; }
            for (int e = 0; e < kEngines; ++e)
            {
                if (!run[e]) continue;
                Slot& s = slot_[e];
                for (int i = 0; i < n; ++i) { const float g = s.in.process(); trimL_[i] = sigL_[i] * g; trimR_[i] = sigR_[i] * g; }
                const float* in2[2] = { trimL_, trimR_ };
                float* out2[2] = { wetL_, wetR_ };
                s.fx.process(in2, out2, n, targets[e], s.steps, ppq + (double)done * bpm / (60.0 * ctx.sampleRate), bpm, recipe[e]->seed);
                for (int i = 0; i < n; ++i)
                {
                    const float g = s.level.process(), l = wetL_[i] * g, r = wetR_[i] * g;
                    s.gain = on[e] ? std::min(1.0f, s.gain + fade_) : std::max(0.0f, s.gain - fade_);
                    if (s.gain >= 1.0f) { sigL_[i] = l; sigR_[i] = r; }
                    else { sigL_[i] += (l - sigL_[i]) * s.gain; sigR_[i] += (r - sigR_[i]) * s.gain; }
                }
            }
            for (int i = 0; i < n; ++i)
            {
                const float mx = mix_.process(), g = outG_.process();
                outL[done + i] = (dryL_[i] + (sigL_[i] - dryL_[i]) * mx) * g;
                outR[done + i] = (dryR_[i] + (sigR_[i] - dryR_[i]) * mx) * g;
            }
            done += n;
        }
        // an engine that has faded out hands its echoes to the worker to be cleared
        for (int e = 0; e < kEngines; ++e)
            if (run[e] && !on[e] && slot_[e].gain <= 0.0f) slot_[e].state.store(kDirty, std::memory_order_release);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        const int e = getInt(kEngine), m = getInt(kMode);
        if (index >= kFirst)
        {
            const int k = (index - kFirst) / kPerEngine, which = (index - kFirst) % kPerEngine;
            if (which == eMode) { out = modeName(k, plain); return true; }
            if (which == eFolder || which == eFile) { libraryText(k, get(at(k, eFolder)), get(at(k, eFile)), which == eFolder, plain, out); return true; }
            return false;
        }
        switch (index)
        {
            case kMode: out = modeName(e, plain); return true;
            case kModeName: out = kRecipes[e][m].name; return true;
            case kL1: case kL2: case kL3: case kL4: out = kRecipes[e][m].macro[index - kL1]; return true;
            case kFolder: case kPreset: libraryText(getInt(kBank), get(kFolder), get(kPreset), index == kFolder, plain, out); return true;
            case kLoaded: { std::lock_guard<std::mutex> lk(infoMutex_); out = loadedInfo_; return true; }
            default: return false;
        }
    }

    void saveExtraState(std::vector<uint8_t>& out) override
    {
        out = { 'G', 'L', 'Z', '2', 0 };
        for (int e = 0; e < kEngines; ++e) if (slot_[e].classic.load()) out[4] |= (uint8_t)(1 << e);
        // every value once more: see loadExtraState
        float v[kNumParams];
        for (int i = 0; i < kNumParams; ++i) v[i] = getNormalised(i);
        out.insert(out.end(), (const uint8_t*)v, (const uint8_t*)v + sizeof v);
    }
    void loadExtraState(const uint8_t* data, size_t size) override
    {
        resync_.store(true);                // also when the audio is stopped and reset() comes much later
        const bool old = size >= 4 && std::memcmp(data, "GLZ1", 4) == 0;
        for (int e = 0; e < kEngines; ++e) slot_[e].classic.store(old || (size >= 5 && ((data[4] >> e) & 1)));
        if (!old)
        {
            // The framework has just set the parameters one by one. If the worker was busy applying a preset meanwhile, some
            // of them are wrong now, or will be in a moment. So set them again here, and once more when the worker is done.
            float v[kNumParams];
            if (size != 5 + sizeof v) return;
            std::memcpy(v, data + 5, sizeof v);
            {
                std::lock_guard<std::mutex> lk(loadedMutex_);
                std::memcpy(loaded_, v, sizeof v); haveLoaded_ = true;
            }
            for (int i = 0; i < kNumParams; ++i) setNormalised(i, v[i]);
            resync_.store(true);
            return;
        }
        // a version 1.0 project: one engine, set by the first parameters
        for (int i = kFirst; i < kNumParams; ++i) set(i, param(i).def);
        const int e = getInt(kEngine);
        for (int k = 0; k < kEngines; ++k) set(at(k, eOn), k == e ? 1.0f : 0.0f);
        copyRemote(e);
        resync_.store(true);
    }

private:
    enum State { kClean, kRunning, kDirty };
    struct Slot
    {
        Engine fx;
        std::atomic<int> state{kClean};
        std::atomic<bool> classic{false};    // set by a 1.0 project: use the modes as they were then (glaze_recipes.h)
        mpc::dsp::Smoother in, level;
        float gain = 0.0f, steps[16] = {};
        int lastMode = -1;
    };

    static float db(float d) { return std::pow(10.0f, d * 0.05f); }
    static const char* modeName(int e, float plain) { return kRecipes[e][std::max(0, std::min(kModes - 1, (int)std::lround(plain)))].name; }
    void copyRemote(int e) { for (int k = 0; k < kVals; ++k) setNormalised(at(e, kEngineVal[k]), getNormalised(kRemoteVal[k])); }

    // Audio thread. The version 1.0 parameters steer the engine chosen by Engine, and show what it is set to.
    // A change counts from the second block on: a project load writes everything within one block and then calls reset().
    void followRemote()
    {
        const int e = getInt(kEngine);
        if (e != remoteEngine_)
        {
            if (!engineMoved_) { engineMoved_ = true; return; }
            set(at(remoteEngine_, eOn), 0.0f);
            copyRemote(e);
            set(at(e, eOn), 1.0f);
            remoteEngine_ = e;
            for (int k = 0; k < kVals; ++k) remote_[k] = getNormalised(kRemoteVal[k]);
        }
        engineMoved_ = false;
        for (int k = 0; k < kVals; ++k)
        {
            const int mine = kRemoteVal[k], his = at(e, kEngineVal[k]);
            const float now = getNormalised(mine);
            if (now != remote_[k])
            {
                if (remoteMoved_[k]) { remote_[k] = now; setNormalised(his, now); }
                else remoteMoved_[k] = true;
                continue;
            }
            remoteMoved_[k] = false;
            const float there = getNormalised(his);
            if (there != now) { remote_[k] = there; setNormalised(mine, there); }
        }
    }

    void libraryText(int bank, float folder, float file, bool wantFolder, float plain, std::string& out)
    {
        if (!libReady_.load(std::memory_order_acquire)) { out = "Looking..."; return; }
        (wantFolder ? folder : file) = plain;
        if (wantFolder) { const PresetFolder* f = lib_.folder(bank, folder); out = f ? f->name : "No files yet"; }
        else { const PresetFile* f = lib_.file(bank, folder, file); out = f ? f->name : "No files yet"; }
        if (out.size() > 32) out = out.substr(0, 31) + "~";
    }

    // ------------------------------------------------------------------ worker thread
    void tell(int i, float plain) { set(i, plain); notifyHostParameterChanged(i); }

    struct Seen { int preset = 0; float v[kVals] = {}; const PresetFile* file = nullptr; bool moved = false; };
    void look(int e, Seen& s) const
    {
        s.preset = getInt(at(e, ePreset));
        for (int k = 0; k < kVals; ++k) s.v[k] = getNormalised(at(e, kEngineVal[k]));
        s.file = lib_.file(e, get(at(e, eFolder)), get(at(e, eFile)));
    }
    static bool same(const Seen& a, const Seen& b)
    {
        if (a.preset != b.preset || a.file != b.file) return false;
        for (int k = 0; k < kVals; ++k) if (std::fabs(a.v[k] - b.v[k]) > 1e-5f) return false;
        return true;
    }
    static float presetValue(const FactoryPreset& p, int k) { return k == 0 ? (float)p.mode : k == 1 ? p.amount : k == kVals - 1 ? (p.flip ? 1.0f : 0.0f) : p.m[k - 2]; }
    bool matches(int e, const FactoryPreset& p) const
    {
        for (int k = 0; k < kVals; ++k) if (std::fabs(get(at(e, kEngineVal[k])) - presetValue(p, k)) > 0.05f) return false;
        return true;
    }
    void switchOn(int e) { if (!getBool(at(e, eOn))) tell(at(e, eOn), 1.0f); }

    void applyFactory(int e, const FactoryPreset& p)
    {
        for (int k = 0; k < kVals; ++k) tell(at(e, kEngineVal[k]), presetValue(p, k));
        tell(at(e, eIn), 0.0f);
        slot_[e].classic.store(false);
        switchOn(e);
    }
    void applyFile(int e, const PresetFile& file, const PresetFolder* folder)
    {
        PatchData p;
        if (!PresetLibrary::parse(file.path, e, folder ? folder->name : std::string(), p)) return;
        FactoryPreset f = { "", p.mode, p.effect * 100.0f, { p.macros[0] * 100.0f, p.macros[1] * 100.0f, p.macros[2] * 100.0f, p.macros[3] * 100.0f }, p.flip };
        tell(at(e, ePreset), 0.0f);
        applyFactory(e, f);
        tell(at(e, eIn), p.inputDb); tell(at(e, eLevel), p.outputDb);
        std::lock_guard<std::mutex> lk(infoMutex_);
        loadedInfo_ = file.name + (p.modeName.empty() ? std::string() : "  [" + p.modeName + "]");
    }

    void followEngine(int e, Seen& last)
    {
        Seen now; look(e, now);
        if (same(now, last)) { last.moved = false; return; }
        if (!last.moved) { last.moved = true; return; }       // wait one round: a project may be loading (see followRemote)
        if (now.preset != last.preset && now.preset > 0) applyFactory(e, kPresets[e][now.preset - 1]);
        else if (now.file != last.file && now.file != nullptr) applyFile(e, *now.file, lib_.folder(e, get(at(e, eFolder))));
        else
        {
            if (now.preset > 0 && !matches(e, kPresets[e][now.preset - 1])) tell(at(e, ePreset), 0.0f);   // it is the user's own sound now
            if (std::fabs(now.v[0] - last.v[0]) > 1e-5f) { slot_[e].classic.store(false); switchOn(e); }   // choosing a mode means wanting to hear it
        }
        look(e, last); last.moved = false;
    }

    void putBack()
    {
        float v[kNumParams];
        {
            std::lock_guard<std::mutex> lk(loadedMutex_);
            if (!haveLoaded_) return;
            haveLoaded_ = false; std::memcpy(v, loaded_, sizeof v);
        }
        for (int i = 0; i < kNumParams; ++i) if (getNormalised(i) != v[i]) { setNormalised(i, v[i]); notifyHostParameterChanged(i); }
    }

    void workerMain()
    {
        lib_.build();
        libReady_.store(true, std::memory_order_release);
        mpc::log("Glaze: preset files %s (%d)", lib_.root.empty() ? "not found" : lib_.root.c_str(), lib_.count);
        Seen seen[kEngines];
        const PresetFile* lastFile = nullptr;
        bool fileMoved = false;
        int lastE = -1, lastM = -1, program = 0;
        while (!quit_.load(std::memory_order_acquire))
        {
            {
                std::lock_guard<std::mutex> lk(clearMutex_);
                for (Slot& s : slot_) if (s.state.load(std::memory_order_acquire) == kDirty) { s.fx.reset(); s.state.store(kClean, std::memory_order_release); }
            }
            const PresetFile* file = lib_.file(getInt(kBank), get(kFolder), get(kPreset));
            if (currentProgram() != program) { program = currentProgram(); resync_.store(true); }
            if (resync_.exchange(false)) { putBack(); lastE = -1; for (int e = 0; e < kEngines; ++e) { look(e, seen[e]); seen[e].moved = false; } lastFile = file; fileMoved = false; }
            else
            {
                for (int e = 0; e < kEngines && !resync_.load(); ++e) followEngine(e, seen[e]);
                if (file == lastFile) fileMoved = false;
                else if (!fileMoved) fileMoved = true;
                else { lastFile = file; fileMoved = false; if (file) { applyFile(getInt(kBank), *file, lib_.folder(getInt(kBank), get(kFolder))); tell(kLoaded, get(kLoaded) > 0.5f ? 0.0f : 1.0f); } }
            }
            // the names of the engine that the version 1.0 parameters steer
            const int e = getInt(kEngine), m = getInt(kMode);
            if (e != lastE || m != lastM)
            {
                lastE = e; lastM = m;
                const float v = (float)(e * kModes + m) / (float)(kEngines * kModes - 1);
                for (int i = kModeName; i <= kL4; ++i) setNormalised(i, v);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    Slot slot_[kEngines];
    float fade_ = 0.002f;
    double internalPpq_ = 0.0;
    float sigL_[128] = {}, sigR_[128] = {}, trimL_[128] = {}, trimR_[128] = {}, wetL_[128] = {}, wetR_[128] = {}, dryL_[128] = {}, dryR_[128] = {};
    mpc::dsp::Smoother inG_, outG_, mix_;
    int remoteEngine_ = 0;
    float remote_[kVals] = {};
    bool remoteMoved_[kVals] = {}, engineMoved_ = false;

    PresetLibrary lib_;
    std::atomic<bool> libReady_{false}, quit_{false}, resync_{true};
    std::mutex infoMutex_, clearMutex_, loadedMutex_;      // never taken by the audio thread
    float loaded_[kNumParams] = {};
    bool haveLoaded_ = false;                // with loadedMutex_
    std::string loadedInfo_ = "no preset loaded";
    std::thread worker_;
};

MPC_PLUGIN_ENTRY(Glaze)

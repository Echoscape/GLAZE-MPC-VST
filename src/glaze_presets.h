// glaze_presets.h - reads UJAM Finisher ".patch" preset files and maps them onto Glaze.
//
// SPDX-License-Identifier: MIT
//
// A .patch file is a small JSON document:
//   {"dsp_settings":[{"index":0,"key":"effect","value":0.79}, ...,
//                    {"key":"preset","value":0.04,"valueName":"Jazz Amp"}, {"key":"var1","value":0.1}, ...]}
// Glaze only reads the setting values. The mode itself ("valueName") names a sound inside the
// original (encrypted) engine, which Glaze does not have: instead the mode name and the preset's
// folder are matched against the keywords of Glaze's own 12 recipes for that engine.
//
// Where the presets are looked for (first existing folder wins; each may contain FIN-NEO,
// FIN-RETRO, FIN-DYNAMO, FIN-FLUXX, FIN-BOOST, FIN-MICRO, each with a "Presets" folder):
//   <plugin folder>/Content/UJAM
//   <drive>/Glaze Presets
//   <drive>/UJAM
//   <drive>/VST Sound Banks/UJAM
//   <drive>/Finisher Presets
//
// Not realtime-safe; used from the worker thread (scan, load) and the UI thread (names).

#ifndef GLAZE_PRESETS_H
#define GLAZE_PRESETS_H

#include "glaze_recipes.h"
#include "mpc_resources.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#if !defined(_WIN32)
  #include <dirent.h>
  #include <sys/stat.h>
#endif

namespace glaze {

struct PresetFile { std::string name, path; };
struct PresetFolder { std::string name; std::vector<PresetFile> files; };
struct PresetBank { std::vector<PresetFolder> folders; std::string path; };

struct PatchData
{
    bool ok = false;
    int engine = 0, mode = 0;
    float effect = 0.5f, macros[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    float inputDb = 0, outputDb = 0;
    bool flip = false;
    std::string modeName;     // the original mode name stored in the file
};

inline std::string lowerS(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
inline bool lessNC(const std::string& a, const std::string& b) { return lowerS(a) < lowerS(b); }

class PresetLibrary
{
public:
    PresetBank banks[kEngines];
    std::string root;
    int count = 0;

    void build()
    {
        for (auto& b : banks) { b.folders.clear(); b.path.clear(); }
        count = 0;
        root = findRoot();
        if (root.empty()) return;
        std::vector<std::string> dirs, files;
        list(root, dirs, files);
        for (const std::string& d : dirs)
        {
            const int e = engineFromName(d);
            if (e < 0) continue;
            std::string base = root + "/" + d;
            std::vector<std::string> sd, sf;
            list(base, sd, sf);
            for (const std::string& x : sd) if (lowerS(x) == "presets") { base += "/" + x; break; }
            scanBank(base, banks[e]);
        }
    }

    static int engineFromName(const std::string& n)
    {
        const std::string l = lowerS(n);
        for (int e = 0; e < kEngines; ++e) if (l.find(lowerS(kEngineNames[e])) != std::string::npos) return e;
        return -1;
    }

    static int pick(float norm, int count) { if (count <= 1) return 0; int k = (int)std::lround(norm * (float)(count - 1)); return std::max(0, std::min(count - 1, k)); }

    const PresetFolder* folder(int bank, float fn) const
    {
        if (bank < 0 || bank >= kEngines || banks[bank].folders.empty()) return nullptr;
        return &banks[bank].folders[(size_t)pick(fn, (int)banks[bank].folders.size())];
    }
    const PresetFile* file(int bank, float fn, float pn) const
    {
        const PresetFolder* f = folder(bank, fn);
        if (f == nullptr || f->files.empty()) return nullptr;
        return &f->files[(size_t)pick(pn, (int)f->files.size())];
    }

    // ---- parse one .patch file ---------------------------------------------------------
    static bool parse(const std::string& path, int engine, const std::string& folderName, PatchData& out)
    {
        std::string text;
        if (!mpc::readTextFile(path, text)) return false;
        out = PatchData(); out.engine = engine;
        struct KV { std::string key, valueName; float value = 0; bool has = false; };
        std::vector<KV> kv;
        size_t p = 0;
        while ((p = text.find("\"key\"", p)) != std::string::npos)
        {
            // the enclosing object: from the previous '{' to the next '}'
            const size_t ob = text.rfind('{', p), cb = text.find('}', p);
            if (ob == std::string::npos || cb == std::string::npos) break;
            const std::string obj = text.substr(ob, cb - ob + 1);
            KV k;
            k.key = strField(obj, "key");
            k.valueName = strField(obj, "valueName");
            const size_t vp = obj.find("\"value\"");
            if (vp != std::string::npos)
            {
                const size_t c = obj.find(':', vp);
                if (c != std::string::npos) { k.value = (float)std::strtod(obj.c_str() + c + 1, nullptr); k.has = true; }
            }
            if (!k.key.empty()) kv.push_back(k);
            p = cb;
        }
        if (kv.empty()) return false;
        auto get = [&](const char* key, float& v) { for (auto& k : kv) if (k.key == key && k.has) { v = k.value; return true; } return false; };
        float v;
        if (get("effect", v) || get("effect_lin", v) || get("amount", v)) out.effect = v;
        float var[4]; bool has[4];
        for (int i = 0; i < 4; ++i) { char key[8]; std::snprintf(key, sizeof(key), "var%d", i + 1); has[i] = get(key, var[i]); }
        float variation = 0, ambience = 0;
        const bool hasVariation = get("variation", variation), hasAmbience = get("ambience", ambience);
        if (hasVariation || hasAmbience)
        {   // first-generation layout: Amount / Variation / Ambience (+ var1 / var4 in later versions)
            out.macros[0] = hasVariation ? variation : (has[0] ? var[0] : 0.5f);
            out.macros[1] = has[0] ? var[0] : (has[1] ? var[1] : 0.5f);
            out.macros[2] = has[3] ? var[3] : (has[2] ? var[2] : 0.5f);
            out.macros[3] = hasAmbience ? ambience : 0.3f;
        }
        else for (int i = 0; i < 4; ++i) out.macros[i] = has[i] ? var[i] : 0.5f;
        if (get("input", v)) out.inputDb = gainDb(v);
        if (get("output", v)) out.outputDb = gainDb(v);
        if (get("flip", v)) out.flip = v >= 0.5f;
        for (auto& k : kv) if (k.key == "preset") out.modeName = k.valueName;
        out.mode = matchMode(engine, out.modeName, folderName);
        out.ok = true;
        return true;
    }

    // Choose the recipe whose keywords best match the text (mode name + folder).
    static int matchMode(int engine, const std::string& modeName, const std::string& folderName = std::string())
    {
        const std::string t = " " + lowerS(modeName) + " ";
        const std::string tf = " " + lowerS(folderName) + " ";
        int best = -1; float bestScore = 0.0f;
        for (int m = 0; m < kModes; ++m)
        {
            const Recipe& r = kRecipes[engine][m];
            float score = 0.0f;
            if (t.find(" " + lowerS(r.name) + " ") != std::string::npos) score += 100.0f;
            // keywords are space separated; multi-word phrases are not split here, single words are
            std::string kw = r.keywords;
            size_t s = 0;
            while (s < kw.size())
            {
                size_t e = kw.find(' ', s); if (e == std::string::npos) e = kw.size();
                const std::string w = kw.substr(s, e - s);
                if (w.size() >= 3 && t.find(w) != std::string::npos) score += 3.0f * (float)w.size();
                if (w.size() >= 3 && tf.find(w) != std::string::npos) score += (float)w.size();
                s = e + 1;
            }
            if (score > bestScore) { bestScore = score; best = m; }
        }
        if (best >= 0) return best;
        // nothing matched: a stable pseudo-random pick so different modes still sound different
        uint32_t h = 2166136261u;
        for (char c : t) { h ^= (uint8_t)c; h *= 16777619u; }
        (void)tf;
        return (int)(h % (uint32_t)kModes);
    }

private:
    static float gainDb(float v)   // the files store 0.631 for unity gain
    {
        if (v <= 0.0001f) return -24.0f;
        const float db = 40.0f * std::log10(v / 0.631f);
        return std::max(-24.0f, std::min(12.0f, db));
    }

    static std::string strField(const std::string& obj, const char* name)
    {
        const std::string pat = std::string("\"") + name + "\"";
        size_t p = obj.find(pat);
        if (p == std::string::npos) return std::string();
        p = obj.find(':', p + pat.size());
        if (p == std::string::npos) return std::string();
        p = obj.find('"', p);
        if (p == std::string::npos) return std::string();
        std::string out;
        for (size_t i = p + 1; i < obj.size() && obj[i] != '"'; ++i)
        {
            if (obj[i] == '\\' && i + 1 < obj.size()) { ++i; }
            out.push_back(obj[i]);
        }
        return out;
    }

    static bool isDir(const std::string& p)
    {
#if defined(_WIN32)
        (void)p; return false;
#else
        struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
    }

    static void list(const std::string& path, std::vector<std::string>& dirs, std::vector<std::string>& files)
    {
        dirs.clear(); files.clear();
#if !defined(_WIN32)
        DIR* d = opendir(path.c_str());
        if (d == nullptr) return;
        while (dirent* e = readdir(d))
        {
            const std::string n = e->d_name;
            if (n.empty() || n[0] == '.' || n == "__MACOSX" || n == "node_modules" || n == "assets") continue;
            bool dir = false;
  #if defined(DT_DIR)
            if (e->d_type == DT_DIR) dir = true;
            else if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) dir = isDir(path + "/" + n);
  #else
            dir = isDir(path + "/" + n);
  #endif
            if (dir) dirs.push_back(n);
            else if (n.size() > 6 && lowerS(n.substr(n.size() - 6)) == ".patch") files.push_back(n);
        }
        closedir(d);
        std::sort(dirs.begin(), dirs.end(), lessNC);
        std::sort(files.begin(), files.end(), lessNC);
#else
        (void)path;
#endif
    }

    std::string findRoot()
    {
        std::vector<std::string> c;
        c.push_back(mpc::contentPath("UJAM"));
        const std::string pf = mpc::pluginFolder();
        if (!pf.empty())
        {
            std::string drive = pf;
            for (int i = 0; i < 2; ++i) { size_t k = drive.find_last_of('/'); if (k == std::string::npos || k == 0) break; drive = drive.substr(0, k); }
            c.push_back(drive + "/Glaze Presets");
            c.push_back(drive + "/UJAM");
            c.push_back(drive + "/VST Sound Banks/UJAM");
            c.push_back(drive + "/Finisher Presets");
        }
        for (const std::string& x : c) if (isDir(x)) return x;
        return std::string();
    }

    void scanBank(const std::string& base, PresetBank& bank)
    {
        bank.path = base;
        std::vector<std::string> dirs, files;
        list(base, dirs, files);
        if (!files.empty())
        {
            PresetFolder f; f.name = "(loose)";
            for (const std::string& x : files) { f.files.push_back({x.substr(0, x.size() - 6), base + "/" + x}); ++count; }
            bank.folders.push_back(f);
        }
        for (const std::string& d : dirs)
        {
            PresetFolder f; f.name = d;
            std::vector<std::string> sd, sf;
            list(base + "/" + d, sd, sf);
            for (const std::string& x : sf) { f.files.push_back({x.substr(0, x.size() - 6), base + "/" + d + "/" + x}); ++count; }
            for (const std::string& s2 : sd)   // one level deeper (user sub-folders)
            {
                std::vector<std::string> d3, f3;
                list(base + "/" + d + "/" + s2, d3, f3);
                for (const std::string& x : f3) { f.files.push_back({s2 + " / " + x.substr(0, x.size() - 6), base + "/" + d + "/" + s2 + "/" + x}); ++count; }
            }
            if (!f.files.empty()) bank.folders.push_back(f);
        }
    }
};

} // namespace glaze

#endif

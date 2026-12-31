// load_race_test.cpp - opens a saved project at the exact moment the plugin is busy applying a preset, many times over.
// Whatever was saved must be what ends up loaded.
//
// SPDX-License-Identifier: MIT
#define main engine_test_main
#include "engine_test.cpp"
#undef main

int main(int argc, char** argv)
{
    std::srand(argc > 1 ? std::atoi(argv[1]) : 1);
    auto us = [](int most) { std::this_thread::sleep_for(std::chrono::microseconds(std::rand() % most)); };
    Mpc x;
    int bad = 0;
    const int rounds = 150;
    for (int r = 0; r < rounds; ++r)
    {
        // a project with random settings, saved once everything has settled
        for (int i = kFirst; i < kNumParams; ++i) x.put(i, (std::rand() % 1000) / 999.0f);
        x.wait(60);
        void* data = nullptr;
        const int size = (int)x.e->dispatcher(x.e, effGetChunk, 0, 0, &data, 0);
        const std::vector<char> saved((char*)data, (char*)data + size);
        std::vector<float> want; for (int i = 0; i < kNumParams; ++i) want.push_back(x.e->getParameter(x.e, i));
        // now pick other presets in all engines, and open the project somewhere in the next 30 ms
        for (int e = 0; e < kEngines; ++e) x.put(at(e, ePreset), (1 + std::rand() % 12) / 12.0f);
        us(30000);
        x.e->dispatcher(x.e, effSetChunk, 0, size, (void*)saved.data(), 0);
        x.wait(60);
        for (int i = 0; i < kNumParams; ++i) if (std::fabs(x.e->getParameter(x.e, i) - want[(size_t)i]) > 1e-4f) { ++bad; std::printf("round %d: parameter %d is %f, saved %f\n", r, i, x.e->getParameter(x.e, i), want[(size_t)i]); break; }
    }
    std::printf("%d of %d projects opened wrong\n", bad, rounds);
    std::fflush(stdout); _exit(bad ? 1 : 0);
}

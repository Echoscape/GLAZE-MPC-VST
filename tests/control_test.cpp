// control_test.cpp - turns each of the four controls (and Flip) of every mode from 0 to 100 and measures how much the
// sound changes, so that no control on the screen is a dud. Run with a number 0..3 to test every fourth mode (they can run side by side).
//
// SPDX-License-Identifier: MIT
#define main engine_test_main
#include "engine_test.cpp"
#undef main

int main(int argc, char** argv)
{
    makeLoop();
    int duds = 0;
    const int first = argc > 1 ? std::atoi(argv[1]) : 0, step = argc > 1 ? 4 : 1;
    for (int k = first; k < kEngines * 12; k += step)
    {
        const int e = k / 12, m = k % 12;
        auto render = [&](int which, float value)
        {
            Mpc x;
            x.put(at(0, eOn), 0); x.put(at(e, eOn), 1); x.put(at(e, eMode), m / 11.0f); x.put(at(e, eAmount), 0.6f);
            if (which) x.put(at(e, which), value);
            x.wait(40);
            return x.play(1000);
        };
        const auto base = render(0, 0);
        const double level = rms(base, 40000);
        std::printf("%-7s %-15s", kEngineNames[e], kRecipes[e][m].name);
        for (int q = 0; q < 4; ++q)
        {
            const double d = diff(render(eM1 + q, 0), render(eM1 + q, 1), 40000) / level * 100;
            const bool dud = d < 4.0; duds += dud;
            std::printf(" %s=%.0f%s", kRecipes[e][m].macro[q], d, dud ? "<<<" : "");
        }
        std::printf(" flip=%.0f\n", diff(render(eFlip, 1), base, 40000) / level * 100);
    }
    std::printf(duds ? "%d controls do too little\n" : "all controls change the sound\n", duds);
    std::fflush(stdout); _exit(duds ? 1 : 0);
}

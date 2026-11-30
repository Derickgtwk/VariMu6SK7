// FAST: tempo de attack (63 % do GR final) e pico inicial (overshoot) num degrau de -30 -> +N dB do verge
//   g++ -O2 -std=c++17 -I Source test/fast_attack_test.cpp -o fast_attack_test
#include "VariMuCore.h"
#include <cstdio>
#include <vector>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;

static void measure (double kScale, int mode, double f, double over, double& t63us, double& overDb, double& firstDb)
{
    VariMuCore c; c.prepare (FS); c.setMode (mode); c.setAttackScale (kScale);
    const double aLo = std::pow (10.0, (cfg::kVergeDbFS - 30) / 20.0), aHi = std::pow (10.0, (cfg::kVergeDbFS + over) / 20.0);
    const int pre = (int) (0.05 * FS), N = (int) (0.3 * FS);
    std::vector<double> gr, y;
    for (int n = 0; n < pre + N; ++n)
    {
        double s[1] = { (n < pre ? aLo : aHi) * std::sin (2 * PI * f * n / FS) };
        c.processSample (s, 1);
        if (n >= pre) { gr.push_back (c.gainReductionDb()); y.push_back (std::abs (s[0])); }
    }
    const double ref = gr[(size_t) (0.02 * FS)];
    t63us = -1;
    for (size_t n = 0; n < gr.size(); ++n) if (gr[n] >= 0.632 * ref) { t63us = n / FS * 1e6; break; }
    double pkFirst = 0, pkSteady = 0, pkCycle = 0;
    for (size_t n = 0; n < (size_t) (0.005 * FS); ++n) pkFirst = std::max (pkFirst, y[n]);
    for (size_t n = (size_t) (0.25 * FS); n < y.size(); ++n) pkSteady = std::max (pkSteady, y[n]);
    for (size_t n = 0; n < (size_t) (FS / f); ++n) pkCycle = std::max (pkCycle, y[n]);   // 1o ciclo
    overDb = 20 * std::log10 (pkFirst / pkSteady);
    firstDb = 20 * std::log10 (pkCycle / pkSteady);
}

int main()
{
    std::printf ("degrau -30 -> +15 dB do verge, 1 kHz e 5 kHz, modo BA-6A dual\n");
    std::printf ("  K x    t63(1k)  pico 5ms(1k)  t63(5k)  pico 5ms(5k)\n");
    for (double k : { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 })
    {
        double t1, o1, f1, t5, o5, f5;
        measure (k, 1, 1000.0, 15.0, t1, o1, f1);
        measure (k, 1, 5000.0, 15.0, t5, o5, f5);
        std::printf ("%5.1f   %6.0f us   %+6.2f dB    %6.0f us   %+6.2f dB\n", k, t1, o1, t5, o5);
    }
    std::printf ("\nFAST (K x %.1f) em todos os modos, 1 kHz +15 dB:\n", cfg::kFastAttackK);
    const char* names[3] = { "BA-6A single", "BA-6A dual  ", "GE BA-5A    " };
    for (int m = 0; m < 3; ++m)
    {
        double t0, o0, f0, t1, o1, f1;
        measure (1.0, m, 1000.0, 15.0, t0, o0, f0);
        measure (cfg::kFastAttackK, m, 1000.0, 15.0, t1, o1, f1);
        std::printf ("%s  normal: %5.0f us %+5.2f dB   FAST: %5.0f us %+5.2f dB\n", names[m], t0, o0, t1, o1);
    }
}

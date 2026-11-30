// Mede attack e recuperacao (em dB de GR) de cada modo, no laco fechado
#include "../Source/VariMuCore.h"
#include <cstdio>
#include <vector>
#include <cstdlib>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;
static double lin (double d) { return std::pow (10.0, d / 20.0); }

// tempo ate GR cair a (1-frac) do valor inicial; -1 se nao chegar
static double recov (int mode, double burstSec, double over, double frac, double* grStart = nullptr)
{
    VariMuCore c; c.prepare (FS); c.setMode (mode);
    const double aHi = lin (cfg::kVergeDbFS + over);
    const int N1 = (int) (burstSec * FS), N2 = (int) (14.0 * FS);
    double g0 = 0;
    for (int n = 0; n < N1 + N2; ++n)
    {
        double s[1] = { (n < N1 ? aHi : 0.0) * std::sin (2 * PI * 1000.0 * n / FS) };
        c.processSample (s, 1);
        if (n == N1) { g0 = c.gainReductionDb(); if (grStart) *grStart = g0; }
        if (n > N1 && c.gainReductionDb() <= g0 * (1.0 - frac)) return (n - N1) / FS;
    }
    return -1;
}

static double attack63 (int mode, double over, double f)
{
    VariMuCore c; c.prepare (FS); c.setMode (mode);
    const double aLo = lin (cfg::kVergeDbFS - 30), aHi = lin (cfg::kVergeDbFS + over);
    const int pre = (int) (0.05 * FS), N = (int) (0.06 * FS);
    std::vector<double> gr;
    for (int n = 0; n < pre + N; ++n)
    {
        double s[1] = { (n < pre ? aLo : aHi) * std::sin (2 * PI * f * n / FS) };
        c.processSample (s, 1);
        if (n >= pre) gr.push_back (c.gainReductionDb());
    }
    const double ref = gr[(size_t) (0.02 * FS)];
    for (size_t n = 0; n < gr.size(); ++n) if (gr[n] >= 0.632 * ref) return n / FS;
    return -1;
}

int main (int argc, char** argv)
{
    for (int mode = 0; mode < 3; ++mode)
    {
        std::printf ("=== modo %d (%s)\n", mode, mode == 0 ? "RCA BA-6A single" : mode == 1 ? "RCA BA-6A dual" : "GE BA-5A auto");
        for (double f : { 5000.0, 10000.0 })
            for (double over : { 5.0, 10.0, 20.0 })
                std::printf ("attack f=%5.0f +%2.0f dB: t63 = %.0f us\n", f, over, attack63 (mode, over, f) * 1e6);

        double g0;
        std::printf ("--- recuperacao de GR (dB), burst curto 20 ms (+12 dB acima do verge)\n");
        double t = recov (mode, 0.020, 12, 0.632, &g0);
        std::printf ("GR inicial %.2f dB | 63%% recuperado em %.3f s | 40%% em %.3f s | 90%% em %.3f s\n",
                     g0, t, recov (mode, 0.020, 12, 0.40), recov (mode, 0.020, 12, 0.90));
        std::printf ("--- recuperacao de GR (dB), sustentado 15 s (+12 dB acima do verge)\n");
        t = recov (mode, 15.0, 12, 0.632, &g0);
        std::printf ("GR inicial %.2f dB | 40%% em %.3f s | 63%% em %.3f s | 90%% em %.3f s\n",
                     g0, recov (mode, 15.0, 12, 0.40), t, recov (mode, 15.0, 12, 0.90));
        std::printf ("--- picos recorrentes: 1 s de burst a cada ~, medindo 63%% apos 2 s de burst e 0,5 s de burst\n");
        std::printf ("burst 0,5 s: 63%% em %.3f s | burst 2 s: 63%% em %.3f s\n",
                     recov (mode, 0.5, 12, 0.632), recov (mode, 2.0, 12, 0.632));
    }
}

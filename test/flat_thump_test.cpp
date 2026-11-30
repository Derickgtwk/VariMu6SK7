// Resposta de frequencia (sinal pequeno) e "thump" do nucleo, com e sem ANTI-THUMP.
//   g++ -O2 -std=c++17 -I Source test/flat_thump_test.cpp -o flat_thump_test
#include "VariMuCore.h"
#include <cstdio>
#include <cmath>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;

// ganho (dB) em regime para um seno de frequencia f, nivel bem abaixo do verge
static double gainAt (double f, bool big)
{
    VariMuCore c; c.prepare (FS); c.setMode (1); c.setBig (big, false);
    c.prepare (FS);
    const double a = 1e-3;
    const int settle = (int) (FS * std::max (3.0, 40.0 / f)), meas = (int) (FS * std::max (1.0, 20.0 / f));
    double sxx = 0, syx = 0, syq = 0;
    for (int n = 0; n < settle + meas; ++n)
    {
        const double ph = 2 * PI * f * n / FS;
        double s[1] = { a * std::sin (ph) };
        c.processSample (s, 1);
        if (n >= settle) { sxx += a * a * 0.5; syx += s[0] * std::sin (ph) * a; syq += s[0] * std::cos (ph) * a; }
    }
    return 20 * std::log10 (std::sqrt (syx * syx + syq * syq) / sxx);
}

// burst de 1 kHz (+15 dB acima do verge) ligado/desligado; mede o pico do conteudo < ~30 Hz na saida
static double thumpDb (bool cancel, int mode, bool big)
{
    VariMuCore c; c.setBig (big, false);
#ifdef HAS_THUMP
    c.setThumpCancel (cancel);
#else
    (void) cancel;
#endif
    c.prepare (FS); c.setMode (mode);
    const double a = std::pow (10.0, (cfg::kVergeDbFS + 15) / 20.0);
    // passa-baixas Butterworth 4a ordem (2 biquads) em 30 Hz
    const double w = std::tan (PI * 30.0 / FS);
    struct BQ { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double p (double x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } } bq[2];
    const double qs[2] = { 0.5411961, 1.3065630 };
    for (int k = 0; k < 2; ++k)
    {
        const double n = 1.0 / (1.0 + w / qs[k] + w * w);
        bq[k].b0 = w * w * n; bq[k].b1 = 2 * bq[k].b0; bq[k].b2 = bq[k].b0;
        bq[k].a1 = 2 * (w * w - 1) * n; bq[k].a2 = (1 - w / qs[k] + w * w) * n;
    }
    double pk = 0;
    const int N = (int) (FS * 6.0);
    for (int n = 0; n < N; ++n)
    {
        const double t = n / FS;
        const bool on = (t > 0.5 && t < 2.5);
        double s[1] = { on ? a * std::sin (2 * PI * 1000.0 * t) : 0.0 };
        c.processSample (s, 1);
        const double lf = bq[1].p (bq[0].p (s[0]));
        if (t > 0.3) pk = std::max (pk, std::abs (lf));
    }
    return 20 * std::log10 (pk / std::pow (10.0, cfg::kVergeDbFS / 20.0)) ;   // dB relativo ao verge
}

int main()
{
    std::printf ("Resposta (sinal pequeno, nucleo a %.0f Hz):\n   Hz      normal    PREAMP\n", FS);
    for (double f : { 5.0, 10.0, 20.0, 30.0, 50.0, 100.0, 1000.0, 10000.0, 20000.0 })
        std::printf ("%6.0f   %+7.3f   %+7.3f dB\n", f, gainAt (f, false), gainAt (f, true));

    std::printf ("\nThump (pico do conteudo < 30 Hz, dB rel. ao verge; burst 1 kHz +15 dB):\n");
    const char* names[3] = { "BA-6A single", "BA-6A dual  ", "GE BA-5A    " };
    for (int m = 0; m < 3; ++m)
        std::printf ("%s  off %+7.1f dB   ANTI-THUMP %+7.1f dB   (PREAMP: off %+7.1f / on %+7.1f)\n", names[m],
                     thumpDb (false, m, false), thumpDb (true, m, false), thumpDb (false, m, true), thumpDb (true, m, true));
}

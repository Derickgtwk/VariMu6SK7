// Perfil harmonico da celula de 6SK7 em funcao da reducao de ganho (seno 1 kHz, modo dual, regime).
// Mostra H2..H7 em dB relativos a fundamental e o THD. H2/H4 vem do descasamento do par; H3/H5 da
// curvatura de gm(Vg1) da 6SK7 (corte remoto).
//   g++ -O2 -std=c++17 -I Source test/harmonics_test.cpp -o harmonics_test
#include "VariMuCore.h"
#include <cstdio>
#include <complex>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;

static void steady (double over, double sat, double* H, double& gr)
{
    VariMuCore c; c.prepare (FS); c.setMode (1); c.setSaturation (sat);
    const double verge = std::pow (10.0, cfg::kVergeDbFS / 20.0);
    const double a = verge * std::pow (10.0, over / 20.0), f = 1000.0;
    const int N = (int) (10.0 * FS), M = (int) std::lround (200 * FS / f);
    std::complex<double> h[8];
    for (int n = 0; n < N; ++n)
    {
        double s[1] = { a * std::sin (2 * PI * f * n / FS) };
        c.processSample (s, 1);
        if (n >= N - M)
            for (int k = 1; k <= 7; ++k) h[k] += s[0] * std::exp (std::complex<double> (0, -2 * PI * k * f * n / FS));
    }
    for (int k = 1; k <= 7; ++k) H[k] = 2 * std::abs (h[k]) / M;
    gr = c.gainReductionDb();
}

int main()
{
    for (double sat : { 0.0, 0.5 })
    {
        std::printf ("Grid Drive %.0f %%\n  acima   GR      H2      H3      H4      H5      H6      H7    THD\n", sat * 100);
        for (double over : { -6.0, 0.0, 3.0, 6.0, 10.0, 15.0, 20.0, 25.0 })
        {
            double H[8], gr; steady (over, sat, H, gr);
            double t = 0; for (int k = 2; k <= 7; ++k) t += H[k] * H[k];
            std::printf ("  %+4.0f  %5.1f", over, gr);
            for (int k = 2; k <= 7; ++k) std::printf ("  %6.1f", 20 * std::log10 (H[k] / H[1] + 1e-12));
            std::printf ("  %5.2f %%\n", 100 * std::sqrt (t) / H[1]);
        }
    }
}

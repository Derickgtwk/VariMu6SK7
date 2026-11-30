// BAL-LIM: comprime, corta o sidechain, religa. Mostra GR e nivel de saida ao longo do tempo.
#include "../Source/VariMuCore.h"
#include <cstdio>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;
int main()
{
    VariMuCore c; c.prepare (FS); c.setMode (1);
    const double a = std::pow (10.0, (cfg::kVergeDbFS + 15) / 20.0);
    auto run = [&] (double sec, const char* tag, double reportEveryMs)
    {
        const int N = (int) (sec * FS), step = (int) (reportEveryMs * 1e-3 * FS);
        static long n0 = 0; double pk = 0;
        for (int n = 0; n < N; ++n, ++n0)
        {
            double s[1] = { a * std::sin (2 * PI * 1000.0 * n0 / FS) };
            c.processSample (s, 1);
            pk = std::max (pk, std::abs (s[0]));
            if (step > 0 && (n % step) == step - 1) { std::printf ("%s t=%4.0f ms  GR %6.2f dB  pico saida %+6.2f dB rel. verge\n", tag, (n + 1) / FS * 1e3, c.gainReductionDb(), 20 * std::log10 (pk / std::pow (10.0, cfg::kVergeDbFS / 20.0))); pk = 0; }
        }
    };
    run (3.0, "LIM ", 0);
    std::printf ("estado LIM: GR %.2f dB\n", c.gainReductionDb());
    c.setBalance (true);
    run (0.040, "-> BAL", 4);
    run (0.5, "BAL ", 0);
    std::printf ("estado BAL: GR %.2f dB, V1 %.3f\n", c.gainReductionDb(), c.getV1());
    c.setBalance (false);
    run (0.012, "-> LIM", 2);
    run (0.5, "LIM ", 0);
    std::printf ("de volta em LIM: GR %.2f dB\n", c.gainReductionDb());
}

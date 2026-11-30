#include "../Source/VariMuCore.h"
#include <cstdio>
#include <vector>
#include <complex>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;
static double lin (double d) { return std::pow (10.0, d / 20.0); }

int main()
{
    { Big6J7 b; b.prepare (lin (cfg::kVergeDbFS)); std::printf ("ganho de tensao de uma 6J7 (carga %.0f k): %.1f (%.1f dB)\n", cfg::kBigLoadOhms / 1000, b.stageGain(), 20 * std::log10 (b.stageGain())); }
    std::printf ("modo | acima do verge | out dB rel. verge | THD%% | H2%% | H3%% | H4%%\n");
    for (int hot = 0; hot < 2; ++hot)
    for (int se = 0; se < 2; ++se)
        for (double over : { -10.0, 0.0, 12.0 })
        {
            VariMuCore c; c.setMode (1); c.setSaturation (0.0); c.setBig (true, se == 1, hot == 1); c.prepare (FS);
            // sem compressao: sinal abaixo do verge nao aciona AGC; para +6/+12 dB usa Input alto -> AGC age (mostra o conjunto)
            const double a = lin (cfg::kVergeDbFS + over), f = 1000.0;
            const int N = (int) (8.0 * FS), cyc = 200, M = (int) std::lround (cyc * FS / f), n0 = N - M;
            std::vector<double> y;
            for (int n = 0; n < N; ++n)
            {
                double s[1] = { a * std::sin (2 * PI * f * n / FS) };
                c.processSample (s, 1);
                if (n >= n0) y.push_back (s[0]);
            }
            double A[6] = {};
            for (int h = 1; h <= 5; ++h)
            {
                std::complex<double> acc (0, 0);
                for (int n = 0; n < M; ++n)
                    acc += y[(size_t) n] * std::exp (std::complex<double> (0, -2 * PI * h * f * (n0 + n) / FS));
                A[h] = 2 * std::abs (acc) / M;
            }
            const double thd = 100 * std::sqrt (A[2]*A[2] + A[3]*A[3] + A[4]*A[4] + A[5]*A[5]) / A[1];
            std::printf (" %s %s | %+5.0f | %+7.2f | %6.3f | %6.3f | %6.3f | %6.3f\n", hot ? "HOT" : "   ", se ? "SE" : "PP", over,
                         20 * std::log10 (A[1]) - cfg::kVergeDbFS, thd, 100 * A[2] / A[1], 100 * A[3] / A[1], 100 * A[4] / A[1]);
        }
}

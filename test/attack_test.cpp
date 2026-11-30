#include "../Source/VariMuCore.h"
#include <cstdio>
#include <vector>
using namespace varimu;
static const double PI = 3.14159265358979323846;
int main()
{
    const double FS = 88200.0;
    for (double f : { 2000.0, 5000.0, 10000.0 })
    for (double over : { 5.0, 10.0, 20.0 })
    {
        VariMuCore c; c.prepare (FS);
        const double aLo = std::pow (10.0, (cfg::kVergeDbFS - 30) / 20.0), aHi = std::pow (10.0, (cfg::kVergeDbFS + over) / 20.0);
        const int pre = (int) (0.05 * FS), N = (int) (0.06 * FS);
        std::vector<double> gr;
        for (int n = 0; n < pre + N; ++n)
        {
            const double a = n < pre ? aLo : aHi;
            double s[1] = { a * std::sin (2 * PI * f * n / FS) };
            c.processSample (s, 1);
            if (n >= pre) gr.push_back (c.gainReductionDb());
        }
        const double ref = gr[(size_t) (0.02 * FS)];
        double t63 = -1;
        for (size_t n = 0; n < gr.size(); ++n) if (gr[n] >= 0.632 * ref) { t63 = n / FS; break; }
        std::printf ("f=%5.0f step +%2.0f dB: GR@20ms=%.2f t63=%.0f us\n", f, over, ref, t63 * 1e6);
    }
}

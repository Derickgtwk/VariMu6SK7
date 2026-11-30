#include "../Source/VariMuCore.h"
#include <cstdio>
#include <vector>
#include <complex>

using namespace varimu;
static const double PI = 3.14159265358979323846;
static const double FS = 88200.0;

// amplitude de pico em dBFS -> amplitude
static double dbToLin (double d) { return std::pow (10.0, d / 20.0); }

// DFT numerica em frequencia unica (Goertzel simplificado) sobre N amostras
static double harmAmp (const std::vector<double>& y, double f, double fs)
{
    std::complex<double> acc (0, 0);
    for (size_t n = 0; n < y.size(); ++n)
        acc += y[n] * std::exp (std::complex<double> (0, -2 * PI * f * n / fs));
    return 2.0 * std::abs (acc) / y.size();
}

struct Run { double outPk, grDb, thdPct, h2Pct; };

static Run steady (double inDb, double f = 1000.0, double seconds = 12.0)
{
    VariMuCore c; c.prepare (FS);
    const int N = (int) (seconds * FS);
    const double a = dbToLin (inDb);
    std::vector<double> y;
    // coleta os ultimos 0.2 s com numero inteiro de ciclos
    const int cyc = 200;                       // 200 ciclos de 1 kHz = 0.2 s
    const int M = (int) std::lround (cyc * FS / f);
    for (int n = 0; n < N; ++n)
    {
        double s[1] = { a * std::sin (2 * PI * f * n / FS) };
        c.processSample (s, 1);
        if (n >= N - M) y.push_back (s[0]);
    }
    // fase: reconstruir o indice de tempo inicial
    std::vector<double> yy (y.size());
    // recalcula DFT com fase correta
    const int n0 = N - M;
    std::complex<double> h1 (0, 0), h2 (0, 0), h3 (0, 0), h4(0,0), h5(0,0);
    for (int n = 0; n < M; ++n)
    {
        const double t = (n0 + n) / FS;
        h1 += y[(size_t) n] * std::exp (std::complex<double> (0, -2 * PI * f * t));
        h2 += y[(size_t) n] * std::exp (std::complex<double> (0, -2 * PI * 2 * f * t));
        h3 += y[(size_t) n] * std::exp (std::complex<double> (0, -2 * PI * 3 * f * t));
        h4 += y[(size_t) n] * std::exp (std::complex<double> (0, -2 * PI * 4 * f * t));
        h5 += y[(size_t) n] * std::exp (std::complex<double> (0, -2 * PI * 5 * f * t));
    }
    const double A1 = 2 * std::abs (h1) / M, A2 = 2 * std::abs (h2) / M, A3 = 2 * std::abs (h3) / M,
                 A4 = 2 * std::abs (h4) / M, A5 = 2 * std::abs (h5) / M;
    Run r;
    r.outPk  = A1;
    r.grDb   = c.gainReductionDb();
    r.thdPct = 100.0 * std::sqrt (A2*A2 + A3*A3 + A4*A4 + A5*A5) / A1;
    r.h2Pct  = 100.0 * A2 / A1;
    return r;
}

int main()
{
    std::printf ("verge = %.2f dBFS\n", cfg::kVergeDbFS);
    std::printf ("--- curva estatica 1 kHz (dB acima do verge | saida dB rel. verge | GR dB | THD%% | H2%%)\n");
    double lastOut = 0;
    for (double over = -10; over <= 40; over += 5)
    {
        Run r = steady (cfg::kVergeDbFS + over);
        const double outDb = 20 * std::log10 (r.outPk) - cfg::kVergeDbFS;
        std::printf ("%+5.0f  | %+7.2f | GR %5.2f | THD %.3f | H2 %.3f", over, outDb, r.grDb, r.thdPct, r.h2Pct);
        if (over > -10) std::printf ("  | dOut/dIn=%.3f", (outDb - lastOut) / 5.0);
        std::printf ("\n");
        lastOut = outDb;
    }

    // attack: degrau de -30 dB para +10 dB acima do verge
    {
        std::printf ("--- attack (degrau +10 dB acima do verge, 1 kHz)\n");
        VariMuCore c; c.prepare (FS);
        const double aLo = dbToLin (cfg::kVergeDbFS - 30), aHi = dbToLin (cfg::kVergeDbFS + 10);
        const int pre = (int) (0.05 * FS), N = (int) (0.12 * FS);
        std::vector<double> gr;
        for (int n = 0; n < pre + N; ++n)
        {
            const double a = n < pre ? aLo : aHi;
            double s[1] = { a * std::sin (2 * PI * 1000.0 * n / FS) };
            c.processSample (s, 1);
            if (n >= pre) gr.push_back (c.gainReductionDb());
        }
        const double ref = gr[(size_t) (0.02 * FS)];      // GR 20 ms apos o degrau (fase rapida)
        double t63 = -1;
        for (size_t n = 0; n < gr.size(); ++n) if (gr[n] >= 0.632 * ref) { t63 = n / FS; break; }
        std::printf ("GR@20ms = %.2f dB, t63 = %.0f us\n", ref, t63 * 1e6);
    }

    for (double over : { 5.0, 10.0, 20.0 })
    {
        VariMuCore c; c.prepare (FS);
        const double aLo = dbToLin (cfg::kVergeDbFS - 30), aHi = dbToLin (cfg::kVergeDbFS + over);
        const int pre = (int) (0.05 * FS), N = (int) (0.12 * FS);
        std::vector<double> gr;
        for (int n = 0; n < pre + N; ++n)
        {
            const double a = n < pre ? aLo : aHi;
            double s[1] = { a * std::sin (2 * PI * 1000.0 * n / FS) };
            c.processSample (s, 1);
            if (n >= pre) gr.push_back (c.gainReductionDb());
        }
        const double ref = gr[(size_t) (0.02 * FS)];
        double t63 = -1;
        for (size_t n = 0; n < gr.size(); ++n) if (gr[n] >= 0.632 * ref) { t63 = n / FS; break; }
        std::printf ("  step +%2.0f dB: GR@20ms = %.2f dB, t63 = %.0f us\n", over, ref, t63 * 1e6);
    }
    {
        std::printf ("--- THD vs frequencia a +15 dB acima do verge\n");
        for (double f : { 50.0, 100.0, 400.0, 1000.0, 5000.0 })
        {
            Run r = steady (cfg::kVergeDbFS + 15, f, 12.0);
            std::printf ("  %5.0f Hz: GR %.2f dB, THD %.3f %%, H2 %.3f %%\n", f, r.grDb, r.thdPct, r.h2Pct);
        }
    }
    // release rapido (burst 20 ms) e sustentado
    auto releaseTest = [&](double burstSec, const char* name)
    {
        VariMuCore c; c.prepare (FS);
        const double aHi = dbToLin (cfg::kVergeDbFS + 12);
        const int N1 = (int) (burstSec * FS), N2 = (int) (12.0 * FS);
        double gr0 = 0; bool done = false; double t = 0; double v10 = 0;
        for (int n = 0; n < N1 + N2; ++n)
        {
            const double a = n < N1 ? aHi : 0.0;
            double s[1] = { a * std::sin (2 * PI * 1000.0 * n / FS) };
            c.processSample (s, 1);
            if (n == N1) { v10 = c.getV1(); }
            if (n >= N1 && !done && c.getV1() <= v10 / std::exp (1.0)) { t = (n - N1) / FS; done = true; }
        }
        std::printf ("%s: V1 solta = %.2f V, 1/e em %.3f s\n", name, v10, t);
    };
    std::printf ("--- release (V1 cai a 1/e)\n");
    releaseTest (0.020, "burst 20 ms");
    releaseTest (8.0,   "sustentado 8 s");
    return 0;
}

// Confere o modelo contra a folha de especificacoes do RCA BA-6A:
//   - limitacao: 20 dB acima do verge -> saida sobe 2 dB
//   - THD < 0,75 % com 10 dB de GR, < 1,0 % com 15 dB de GR (100 Hz..15 kHz)
//   - attack 0,6 ms
//   - relacao sinal/thump: 21 dB minimo, 26 dB tipico (valvulas nao selecionadas, +5 e +10 dB acima do verge)
//   g++ -O2 -std=c++17 -I Source test/ba6a_spec_test.cpp -o ba6a_spec_test
#include "VariMuCore.h"
#include <cstdio>
#include <complex>
#include <vector>
using namespace varimu;
static const double PI = 3.14159265358979323846, FS = 88200.0;
static double verge() { return std::pow (10.0, cfg::kVergeDbFS / 20.0); }

// regime: saida (dB rel. verge), GR e THD (%) para um seno 1 kHz a 'over' dB do verge
static void steady (double over, double& outDb, double& gr, double& thd)
{
    VariMuCore c; c.prepare (FS); c.setMode (1);
    const double a = verge() * std::pow (10.0, over / 20.0), f = 1000.0;
    const int N = (int) (10.0 * FS), M = (int) std::lround (200 * FS / f);
    std::complex<double> h[6];
    for (int n = 0; n < N; ++n)
    {
        double s[1] = { a * std::sin (2 * PI * f * n / FS) };
        c.processSample (s, 1);
        if (n >= N - M)
            for (int k = 1; k <= 5; ++k) h[k] += s[0] * std::exp (std::complex<double> (0, -2 * PI * k * f * n / FS));
    }
    double A[6]; for (int k = 1; k <= 5; ++k) A[k] = 2 * std::abs (h[k]) / M;
    outDb = 20 * std::log10 (A[1] / verge());
    gr = c.gainReductionDb();
    thd = 100 * std::sqrt (A[2]*A[2] + A[3]*A[3] + A[4]*A[4] + A[5]*A[5]) / A[1];
}

static double attackUs (double over)
{
    VariMuCore c; c.prepare (FS); c.setMode (0);
    const double aLo = verge() * std::pow (10.0, -30 / 20.0), aHi = verge() * std::pow (10.0, over / 20.0);
    const int pre = (int) (0.05 * FS), N = (int) (0.05 * FS);
    std::vector<double> gr;
    for (int n = 0; n < pre + N; ++n)
    {
        double s[1] = { (n < pre ? aLo : aHi) * std::sin (2 * PI * 1000.0 * n / FS) };
        c.processSample (s, 1);
        if (n >= pre) gr.push_back (c.gainReductionDb());
    }
    const double ref = gr[(size_t) (0.02 * FS)];
    for (size_t n = 0; n < gr.size(); ++n) if (gr[n] >= 0.632 * ref) return n / FS * 1e6;
    return -1;
}

// relacao sinal/thump: burst 1 kHz (liga e desliga); pico do sinal em regime / pico do conteudo < 30 Hz
static double signalToThumpDb (double over)
{
    VariMuCore c; c.prepare (FS); c.setMode (1);
    const double a = verge() * std::pow (10.0, over / 20.0);
    const double w = std::tan (PI * 30.0 / FS);
    struct BQ { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double p (double x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } } bq[2];
    const double qs[2] = { 0.5411961, 1.3065630 };
    for (int k = 0; k < 2; ++k)
    {
        const double n = 1.0 / (1.0 + w / qs[k] + w * w);
        bq[k].b0 = w * w * n; bq[k].b1 = 2 * bq[k].b0; bq[k].b2 = bq[k].b0;
        bq[k].a1 = 2 * (w * w - 1) * n; bq[k].a2 = (1 - w / qs[k] + w * w) * n;
    }
    double lf = 0, sig = 0;
    const int N = (int) (FS * 8.0);
    for (int n = 0; n < N; ++n)
    {
        const double t = n / FS;
        const bool on = (t > 0.5 && t < 4.5);
        double s[1] = { on ? a * std::sin (2 * PI * 1000.0 * t) : 0.0 };
        c.processSample (s, 1);
        const double l = bq[1].p (bq[0].p (s[0]));
        if (t > 0.3) lf = std::max (lf, std::abs (l));
        if (t > 4.0 && t < 4.5) sig = std::max (sig, std::abs (s[0]));
    }
    return 20 * std::log10 (sig / lf);
}

int main()
{
    // figura 4 do manual (IB-24735-2): verge em -24,4 dBm de entrada / 29,35 dBm de saida;
    // pontos lidos do grafico, em dB acima do verge -> subida da saida (dB)
    const double fig4[][2] = { { 0.4, 0.20 }, { 2.4, 0.40 }, { 4.4, 0.60 }, { 8.4, 0.95 }, { 12.4, 1.30 },
                               { 16.4, 1.65 }, { 20.4, 2.10 }, { 24.4, 2.45 } };
    std::printf ("curva estatica (1 kHz, modo dual) x figura 4 do manual:\n");
    double o0 = 0, gr, thd;
    steady (0.0, o0, gr, thd);
    for (auto& pt : fig4)
    {
        double o; steady (pt[0], o, gr, thd);
        std::printf ("  in %+5.1f dB  out %+5.2f dB (manual %+5.2f)  GR %5.2f dB  THD %.2f %%\n", pt[0], o - o0, pt[1], gr, thd);
    }
    double o20; steady (20.0, o20, gr, thd);
    std::printf ("=> 20 dB acima do verge: saida sobe %.2f dB (BA-6A: 2 dB)\n", o20 - o0);

    // THD com 10 e 15 dB de GR (procura o nivel de entrada)
    for (double target : { 10.0, 15.0 })
    {
        double lo = 0, hi = 30, o;
        for (int it = 0; it < 18; ++it) { const double m = 0.5 * (lo + hi); steady (m, o, gr, thd); (gr < target ? lo : hi) = m; }
        steady (0.5 * (lo + hi), o, gr, thd);
        std::printf ("=> GR %.1f dB: THD %.2f %% (BA-6A: < %.2f %%)\n", gr, thd, target == 10.0 ? 0.75 : 1.0);
    }
    std::printf ("=> attack t63 (degrau +10 dB, single): %.0f us (BA-6A: 600 us)\n", attackUs (10.0));
    std::printf ("=> sinal/thump: +5 dB %.1f dB, +10 dB %.1f dB (BA-6A: min 21, tipico 26)\n", signalToThumpDb (5.0), signalToThumpDb (10.0));
}

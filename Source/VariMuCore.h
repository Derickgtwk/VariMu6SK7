// =============================================================================
//  VariMuCore.h  -  nucleo DSP (sem dependencia do JUCE)
//
//  Modelo "folha em branco" de um leveling amplifier vari-mu estilo RCA BA-6A:
//    - amplificadores, trafos e NFB sao IDEAIS (ganho unitario, linear, sem cor)
//    - o unico carater vem do que reduz o ganho:
//        * estagio push-pull de 6SK7 (remote cutoff, ~6K7) com grid de passo variavel
//        * retificador 6H6 com tensao de delay, lei de Child-Langmuir (i ~ v^1.5)
//        * rede RC de modo "dual" do BA-6A (rapido 0,6 ms / 0,33 s + lento 0,9 s / 2 s)
//        * laco AGC realimentado (detector olha a saida, como no BA-6A)
// =============================================================================
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace varimu
{
// ---------------------------------------------------------------------------
//  Parametros do modelo (todos em um lugar para facilitar ajuste fino)
// ---------------------------------------------------------------------------
namespace cfg
{
    // Calibracao digital: pico (em amplitude) na saida do estagio onde o AGC comeca a agir
    constexpr double kVergeDbFS      = -12.0;     // "verge of limiting" (Input = 0 dB)

    // 6SK7 (Vp 250 V, Vg2 100 V): Ip(-3 V)=9,2 mA, Ig2(-3 V)=2,6 mA, gm(-3 V)=2,0 mS, gm(-35 V)~10 uS
    // Ponto de operacao do BA-6A (manual RCA IB-24735-2, tabela de tensoes, sem sinal): placa 135 V,
    // tela 103 V, catodo 5,15 V. O bias e de catodo: as duas 6SK7 dividem o resistor de catodo
    // (R12 240 ohm + R2/R4 16 ohm + pot BAL A 100 ohm) e a tensao de AGC entra pelo center-tap do T1.
    // Quando o AGC empurra o grid para baixo a corrente cai, o catodo desce e parte do controle se perde
    // (degeneracao de modo comum) - o par diferencial do audio nao sente isso.
    constexpr double kCathodeRestV   = 5.15;      // tensao de catodo em repouso (V)
    constexpr double kScreenRatio    = 2.6 / 9.2; // Ig2/Ip (corrente de tela tambem passa pelo catodo)
    // Tela: 103 V em repouso, alimentada a partir da linha regulada de 150 V (0D3/VR150) por divisor/resistores.
    // Com o AGC a corrente de tela cai e a tensao de tela sobe, o que pede mais tensao de controle para o
    // mesmo GR (o efeito classico das vari-mu). Correntes escalam como (Vg2/100)^1,5 * I(Vg1 * 100/Vg2).
    constexpr double kScreenRestV    = 103.0;
    constexpr double kScreenSupplyV  = 140.0;     // Thevenin da alimentacao de tela (ajustado pela fig. 4 do manual com a curva GE)
    constexpr double kGridPeakAtVerge= 0.30;      // V de pico por grid (push-pull) no verge

    // Controle de SATURACAO: aumenta a excursao de sinal no grid das 6SK7 (sem mudar o verge nem o ganho
    // de sinal pequeno). 0 % = kGridPeakAtVerge; 100 % = +kSatMaxDb de excursao.
    constexpr double kSatMaxDb       = 18.0;
    // Conducao de grid: acima de 0 V o grid passa a conduzir e a excursao positiva e comprimida (tanh, V)
    constexpr double kGridConductV   = 0.7;
    constexpr double kSatSmoothSec   = 0.02;      // suavizacao do knob

    // Descasamento entre as duas 6SK7 (BA-6A nao exige selecao de valvulas).
    // 0 = par perfeitamente casado; 1 = +2,5 % de emissao e 0,12 V de corte. Gera 2a harmonica
    // residual e o "thump" quando o AGC muda de valor. 0,3 bate com a folha do BA-6A (relacao
    // sinal/thump 21 dB minimo, 26 dB tipico, valvulas nao selecionadas, +5 e +10 dB acima do verge).
    constexpr double kTubeMismatch   = 0.3;

    // Detector 6H6 + delay. Manual: catodos da 6H6 a 66 V (polarizacao fixa positiva que impede a conducao
    // ate o verge); o sinal vem das placas das 6V6 (saida, laco realimentado) por C14/C15 e R55/R56 10 kohm.
    constexpr double kDelayVolts     = 66.0;

    // ---- Modos de constante de tempo -----------------------------------------
    // Rede RC (C1 normalizado = 1, tempos em segundos):
    //   C1 (rapido) com R1 para o terra; C2 (lento) acoplado por R2 ao no do C1;
    //   invR3 = condutancia de descarga propria de C2 (0 = so descarrega via R2).
    //   tauA > 0: carga resistiva (diodo + resistor em serie), i = excesso / tauA  [BA-6A]
    //   tauA = 0: carga pela lei do diodo, i = K * excesso^1,5  [BA-5A]
#ifndef VM_DIODE_K_5A
 #define VM_DIODE_K_5A 92.0          // 300 com delay de 30 V; reescalado por (30/66)^1,5 para o mesmo attack
#endif
    struct TimeSet { double K, R1, R2, invR3, C2, tauA = 0.0; };

    // RCA BA-6A, valores do esquema (C1 = 0,1 uF normalizado = 1):
    //   carga: R55/R56 10 kohm * C1 = 1 ms (attack de catalogo 0,6 ms);  descarga: R11 3,3 Mohm * C1 = 0,33 s
    //   DUAL: R37 3,3 Mohm em serie com C18 0,27 uF em paralelo com C1: R37*C18 = 0,89 s (catalogo 0,9 s)
    //   e C18 descarrega por R37 + R11 = 1,8 s (catalogo 2 s)
    constexpr double kBa6aTauA = 10.0e3 * 0.1e-6;
    constexpr TimeSet kBa6aSingle { 0.0, 0.33, 1.0e12, 0.0, 1.0, kBa6aTauA };
    constexpr TimeSet kBa6aDual   { 0.0, 0.33, 0.33,   0.0, 2.7, kBa6aTauA };

    // GE BA-5A, release automatico (manual): attack < 150 us;
    //   picos curtos isolados: 63 % de recuperacao em 0,3 s (faixa do manual 0,2-0,4 s);
    //   picos sustentados/recorrentes: ~40 % em ~0,3 s, 90 % em ~7 s.
    //   O manual nao da o tempo de carga do componente lento; sai do ajuste (~2,8 s).
    constexpr TimeSet kBa5aAuto { VM_DIODE_K_5A, 0.5085606, 0.6762242, 0.1774139, 4.6797499, 0.0 };

    // DC block (acoplamento por capacitor/trafo ideal). 1 Hz: -0,01 dB em 20 Hz (resposta plana na banda
    // de audio); com 5 Hz caia -0,27 dB em 20 Hz
    constexpr double kDcBlockHz      = 1.0;

    constexpr double kBalSec         = 0.008;     // BAL-LIM: rampa ao cortar/religar o sidechain (evita estalo)
}

// ---------------------------------------------------------------------------
//  Curva Ip(Vg1) da 6SK7: grid de passo variavel = distribuicao continua de cortes. Cada secao segue
//  Child-Langmuir (i ~ (Vg1 + Vc)^1,5); a soma da o corte remoto. Pesos ajustados (minimos quadrados
//  nao negativos, com suavidade entre secoes vizinhas) as curvas medias da GE (folha ET-T818, Eb 250 V):
//  gm x Vg1 e Ip x Vg1 com tela em 50 / 75 / 100 / 125 V, mais as ancoras da RCA (Ip(-3 V) = 9,2 mA,
//  gm(-3 V) = 2,0 mS, gm(-35 V) = 10 uS). A mesma tabela com a lei de tela (Vg2/100)^1,5 * I(Vg1*100/Vg2)
//  reproduz as quatro curvas de tela (erro tipico de gm < 5 % entre 10 uS e 2 mS). A distribuicao suave
//  evita o "serrilhado" de gm que poucas secoes davam (curvatura irregular = H3 irregular com o GR).
//  Pre-tabelada (Hermite).
// ---------------------------------------------------------------------------
struct TubeTable
{
    static constexpr int    kSections = 27;
    static constexpr double kVc[kSections] = { 2.2553, 2.5587, 2.9028, 3.2933, 3.7362, 4.2387, 4.8089, 5.4557, 6.1895,
                                         7.0220, 7.9664, 9.0379, 10.2536, 11.6327, 13.1973, 14.9724, 16.9862, 19.2709,
                                         21.8629, 24.8035, 28.1396, 31.9245, 36.2184, 41.0899, 46.6166, 52.8866, 60.0000 };
    static constexpr double kA [kSections] = { 6.791706e-07, 1.250578e-05, 3.004283e-05, 4.645351e-05, 5.838012e-05, 6.563596e-05,
                                         6.934686e-05, 7.053666e-05, 6.965386e-05, 6.674531e-05, 6.183668e-05, 5.522506e-05,
                                         4.520876e-05, 3.174975e-05, 2.201210e-05, 1.521337e-05, 1.047241e-05, 7.013055e-06,
                                         4.399325e-06, 2.612022e-06, 1.646396e-06, 1.889390e-06, 5.938848e-07, 3.662776e-07,
                                         3.821057e-07, 4.092387e-07, 4.337499e-07 };
    static constexpr double kKnee = 1.0;   // suavidade do joelho (V)

    static constexpr double vMin = -90.0, vMax = 3.0, h = 0.05;

    std::vector<double> ip, gm;

    static double softplus (double z) { return z > 30.0 ? z : std::log1p (std::exp (z)); }
    static double sigmoid  (double z) { return 1.0 / (1.0 + std::exp (-z)); }

    // scale: multiplica as correntes (descasamento de emissao), shiftV: desloca o corte (V)
    void build (double scale, double shiftV)
    {
        const int n = (int) std::lround ((vMax - vMin) / h) + 2;
        ip.assign ((size_t) n, 0.0);
        gm.assign ((size_t) n, 0.0);
        for (int i = 0; i < n; ++i)
        {
            const double vg = vMin + h * i;
            double I = 0.0, G = 0.0;
            for (int k = 0; k < kSections; ++k)
            {
                const double z = (vg + kVc[k] + shiftV) / kKnee;
                const double e = softplus (z) * kKnee;
                I += kA[k] * e * std::sqrt (e);
                G += kA[k] * 1.5 * std::sqrt (e) * sigmoid (z);
            }
            ip[(size_t) i] = I * scale;
            gm[(size_t) i] = G * scale;
        }
    }

    inline double current (double vg) const
    {
        vg = std::min (std::max (vg, vMin), vMax - 1.5 * h);
        const double x = (vg - vMin) / h;
        const int    i = (int) x;
        const double t = x - i, t2 = t * t, t3 = t2 * t;
        const double p0 = ip[(size_t) i], p1 = ip[(size_t) i + 1];
        const double m0 = gm[(size_t) i] * h, m1 = gm[(size_t) i + 1] * h;
        return (2*t3 - 3*t2 + 1) * p0 + (t3 - 2*t2 + t) * m0 + (-2*t3 + 3*t2) * p1 + (t3 - t2) * m1;
    }

    inline double transconductance (double vg) const
    {
        vg = std::min (std::max (vg, vMin), vMax - 1.5 * h);
        const double x = (vg - vMin) / h;
        const int    i = (int) x;
        const double t = x - i;
        return gm[(size_t) i] * (1.0 - t) + gm[(size_t) i + 1] * t;
    }
};

// ---------------------------------------------------------------------------
//  Bias de catodo compartilhado: tensao de AGC (V, >= 0) -> Vgk comum das duas 6SK7.
//  Resolve Vk = Rk * (Ik1 + Ik2) com Ik = Ip (1 + Ig2/Ip), Rk calibrado para Vk = kCathodeRestV sem AGC.
// ---------------------------------------------------------------------------
struct CathodeBias
{
    static constexpr double vMax = 120.0, h = 0.02;
    std::vector<double> vgk, sc, sc15;   // Vgk comum, escala de tela s = Vg2/100 e s^1,5
    double rk = 240.0, rs = 10000.0;

    void build (const TubeTable& a, const TubeTable& b)
    {
        const double k = 1.0 + cfg::kScreenRatio;
        auto ipTot = [&] (double vg, double s) { return s * std::sqrt (s) * (a.current (vg / s) + b.current (vg / s)); };
        const double s0  = cfg::kScreenRestV / 100.0;
        const double ip0 = ipTot (-cfg::kCathodeRestV, s0);
        rk = cfg::kCathodeRestV / (k * ip0);
        rs = (cfg::kScreenSupplyV - cfg::kScreenRestV) / (cfg::kScreenRatio * ip0);

        const int n = (int) std::lround (vMax / h) + 2;
        vgk.assign ((size_t) n, 0.0);  sc.assign ((size_t) n, s0);  sc15.assign ((size_t) n, s0 * std::sqrt (s0));
        double s = s0;
        for (int i = 0; i < n; ++i)
        {
            const double v = h * i;
            double vk = cfg::kCathodeRestV;
            for (int outer = 0; outer < 40; ++outer)
            {
                double lo = 0.0, hi = cfg::kCathodeRestV * 2.0;
                for (int it = 0; it < 50; ++it)
                {
                    const double m = 0.5 * (lo + hi);
                    (m - rk * k * ipTot (-v - m, s) > 0.0 ? hi : lo) = m;
                }
                vk = 0.5 * (lo + hi);
                const double vg2 = cfg::kScreenSupplyV - rs * cfg::kScreenRatio * ipTot (-v - vk, s);
                s += 0.5 * (vg2 / 100.0 - s);
            }
            vgk[(size_t) i] = -v - vk;  sc[(size_t) i] = s;  sc15[(size_t) i] = s * std::sqrt (s);
        }
    }

    // AGC (V) -> Vgk, s e s^1,5
    inline void at (double v, double& g, double& s, double& s15) const
    {
        v = std::min (std::max (v, 0.0), vMax - 2.0 * h);
        const double x = v / h;
        const int    i = (int) x;
        const double t = x - i;
        g   = vgk [(size_t) i] * (1.0 - t) + vgk [(size_t) i + 1] * t;
        s   = sc  [(size_t) i] * (1.0 - t) + sc  [(size_t) i + 1] * t;
        s15 = sc15[(size_t) i] * (1.0 - t) + sc15[(size_t) i + 1] * t;
    }
};

// conducao de grid: identidade ate 0 V; acima disso, compressao suave (C1) que satura em ~kGridConductV
inline double gridConduction (double v)
{
    return v <= 0.0 ? v : cfg::kGridConductV * std::tanh (v / cfg::kGridConductV);
}

// ---------------------------------------------------------------------------
//  Compressor (ate 2 canais, detector linkado)
// ---------------------------------------------------------------------------
class VariMuCore
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;  dt = 1.0 / fs;

        const double m = cfg::kTubeMismatch;
        tubeA.build (1.0, 0.0);
        tubeB.build (1.0 + 0.025 * m, 0.12 * m);      // tubo B: +2,5 % emissao, corte 0,12 V mais longe

        cathode.build (tubeA, tubeB);
        double s0, s015;
        cathode.at (0.0, restVgk, s0, s015);
        gm0        = std::sqrt (s0) * tubeA.transconductance (restVgk / s0);      // referencia do medidor de GR
        gmAvg0     = 0.5 * (gm0 + std::sqrt (s0) * tubeB.transconductance (restVgk / s0));
        verge      = std::pow (10.0, cfg::kVergeDbFS / 20.0);
        gridScale  = cfg::kGridPeakAtVerge / verge;            // V no grid por unidade digital
        detScale   = cfg::kDelayVolts / verge;                 // V no detector por unidade digital
        outNorm    = 1.0 / (2.0 * gmAvg0 * gridScale);         // ganho unitario (sinal pequeno) em repouso, mesmo com descasamento
        driveSmoothA = 1.0 - std::exp (-dt / cfg::kSatSmoothSec);
        thrGain = thrTarget;
        drive = driveTarget;

        dcA = std::exp (-2.0 * 3.14159265358979323846 * cfg::kDcBlockHz / fs);
        balA = 1.0 - std::exp (-dt / cfg::kBalSec);  balMix = balTarget;
        reset();
    }

    // 0..1 -> excursao de grid de x1 ate x10^(kSatMaxDb/20)
    // THRESHOLD: nivel de pico (dBFS) do verge. Implementado como ganho no caminho do sinal ate a 6H6
    // (como um atenuador antes do retificador): o delay de 66 V e a lei de controle nao mudam, entao o
    // ratio do manual (20 dB -> ~2 dB) vale em qualquer threshold. Padrao = kVergeDbFS.
    void setThreshold (double dbfs) { thrTarget = std::pow (10.0, (cfg::kVergeDbFS - dbfs) / 20.0); }

    void setSaturation (double s01)
    {
        s01 = std::min (std::max (s01, 0.0), 1.0);
        driveTarget = std::pow (10.0, cfg::kSatMaxDb * s01 / 20.0);
    }

    // BAL-LIM: bal = true corta o sidechain (detector desligado, tensao de AGC -> 0): a 6SK7 continua no
    // caminho do sinal, em repouso (bias -3 V, ganho unitario), com Grid Drive, descasamento etc.
    void setBalance (bool bal) { balTarget = bal ? 1.0 : 0.0; }

    // 0 = RCA BA-6A single, 1 = RCA BA-6A dual, 2 = GE BA-5A release automatico
    // escala da corrente de carga do detector (1 = BA-6A original)
    void setAttackScale (double k) { attackScale = k; }

    void setMode (int m) { ts = (m == 0) ? cfg::kBa6aSingle : (m == 2) ? cfg::kBa5aAuto : cfg::kBa6aDual; }

    void reset()
    {
        v1 = v2 = vEff = 0.0;
        for (int c = 0; c < 2; ++c) hpX[c] = hpY[c] = 0.0;
    }

    // processa 1 amostra (sobreamostrada) de 'n' canais, no lugar
    inline void processSample (double* x, int n)
    {
        // BAL-LIM: com o sidechain cortado a tensao de AGC aplicada aos grids vai a zero (com rampa)
        if (balTarget > 0.5)
        {
            balMix += balA * (1.0 - balMix);                            // rampa ao cortar o sidechain
            if (balMix > 0.9995) { balMix = 1.0; v1 = v2 = 0.0; }
        }
        else if (balMix >= 1.0)  balMix = 0.0;                          // religou de BAL pleno: controle ja e zero, sem rampa
        else                     balMix += balA * (0.0 - balMix);       // religou no meio da rampa
        if (balMix < 1e-6) balMix = 0.0;
        vEff = v1 * (1.0 - balMix);

        double vb, sg, sg15;                                    // Vgk comum (bias de catodo + AGC) e escala de tela
        cathode.at (vEff, vb, sg, sg15);
        const double invS = 1.0 / sg;
        double peak = 0.0;
        drive += driveSmoothA * (driveTarget - drive);          // saturacao: excursao de grid (suavizada)
        thrGain += driveSmoothA * (thrTarget - thrGain);        // threshold (suavizado)

        for (int c = 0; c < n; ++c)
        {
            const double xg = x[c] * gridScale * drive;          // push-pull: +xg / -xg
            const double i1 = sg15 * tubeA.current (gridConduction (vb + xg) * invS);
            const double i2 = sg15 * tubeB.current (gridConduction (vb - xg) * invS);
            const double y  = (i1 - i2) * outNorm / drive;       // amp diferencial ideal, ganho = 1 em repouso

            // acoplamento AC ideal (remove o DC do descasamento -> "thump")
            const double yo = dcA * (hpY[c] + y - hpX[c]);
            hpX[c] = y;  hpY[c] = yo;
            x[c] = yo;
            peak = std::max (peak, std::abs (yo));
        }

        // ---- detector 6H6 (onda completa, linkado) + delay -------------------
        const double vd  = peak * detScale * thrGain;
        const double exc = vd - cfg::kDelayVolts - v1;           // tensao sobre o diodo
        double iCharge = 0.0, gd = 0.0;
        if (exc > 0.0 && balTarget < 0.5)                         // BAL: detector desligado do controle
        {
            if (ts.tauA > 0.0)
            {
                gd      = attackScale / ts.tauA;                 // carga pelo resistor em serie (10 kohm)
                iCharge = gd * exc;
            }
            else
            {
                const double s = std::sqrt (exc);
                const double K = ts.K * attackScale;
                iCharge = K * exc * s;                           // i = K v^1.5  (Child-Langmuir)
                gd      = 1.5 * K * s;
            }
        }

        // ---- rede RC dual:  C1(=1) || R1  ,  C1 --R2-- C2 -------------------
        const double iR2   = (v1 - v2) / ts.R2;
        const double dv1   = (iCharge - v1 / ts.R1 - iR2) * dt / (1.0 + gd * dt);      // semi-implicito no diodo
        const double dv2   = (iR2 - v2 * ts.invR3) / ts.C2 * dt;
        v1 = std::max (0.0, std::min (v1 + dv1, 110.0));
        v2 = std::max (0.0, std::min (v2 + dv2, 110.0));

    }

    // reducao de ganho instantanea (dB, >= 0) a partir do bias de grade atual
    double gainReductionDb() const
    {
        double vg, sg, sg15;
        cathode.at (vEff, vg, sg, sg15);
        const double g = std::sqrt (sg) * tubeA.transconductance (vg / sg);
        return std::max (0.0, -20.0 * std::log10 (g / gm0));
    }

    double getV1() const { return v1; }
    double getV2() const { return v2; }
    double getVerge() const { return verge; }

private:
    double fs = 88200.0, dt = 1.0 / 88200.0;
    TubeTable tubeA, tubeB;
    CathodeBias cathode;
    double restVgk = -5.15;
    double gm0 = 2e-3, gmAvg0 = 2e-3, verge = 0.25, gridScale = 1.0, detScale = 1.0, outNorm = 1.0, dcA = 0.999;
    double drive = 1.0, driveTarget = 1.0, driveSmoothA = 0.01;
    double thrGain = 1.0, thrTarget = 1.0;
    double v1 = 0.0, v2 = 0.0, vEff = 0.0;
    double balTarget = 0.0, balMix = 0.0, balA = 0.01;
    cfg::TimeSet ts = cfg::kBa6aDual;
    double attackScale = 1.0;
    double hpX[2] = { 0, 0 }, hpY[2] = { 0, 0 };

};
} // namespace varimu

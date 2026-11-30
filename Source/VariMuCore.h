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

    // 6SK7 (Vp 250 V, Vg2 100 V): Ip(-3 V)=9,2 mA, gm(-3 V)=2,0 mS, gm(-35 V)~10 uS
    constexpr double kRestBiasV      = 3.0;       // bias de repouso (V negativos) - sem reducao de ganho
    constexpr double kGridPeakAtVerge= 0.30;      // V de pico por grid (push-pull) no verge

    // Controle de SATURACAO: aumenta a excursao de sinal no grid das 6SK7 (sem mudar o verge nem o ganho
    // de sinal pequeno). 0 % = kGridPeakAtVerge; 100 % = +kSatMaxDb de excursao.
    constexpr double kSatMaxDb       = 18.0;
    // Conducao de grid: acima de 0 V o grid passa a conduzir e a excursao positiva e comprimida (tanh, V)
    constexpr double kGridConductV   = 0.7;
    constexpr double kSatSmoothSec   = 0.02;      // suavizacao do knob

    // Descasamento entre as duas 6SK7 (BA-6A nao exige selecao de valvulas).
    // 0 = par perfeitamente casado; 1 = descasamento leve tipico. Gera 2a harmonica
    // residual e o "thump" quando o AGC muda de valor.
    constexpr double kTubeMismatch   = 1.0;

    // Detector 6H6 + delay
    constexpr double kDelayVolts     = 30.0;      // tensao de delay do diodo (V) no verge

    // ---- Modos de constante de tempo -----------------------------------------
    // Rede RC (C1 normalizado = 1, tempos em segundos):
    //   C1 (rapido) com R1 para o terra; C2 (lento) acoplado por R2 ao no do C1;
    //   invR3 = condutancia de descarga propria de C2 (0 = so descarrega via R2).
    //   K = constante do diodo [1/(s*V^0.5)] -> define o attack.
#ifndef VM_DIODE_K
 #define VM_DIODE_K 68.0
#endif
#ifndef VM_DIODE_K_5A
 #define VM_DIODE_K_5A 300.0
#endif
    struct TimeSet { double K, R1, R2, invR3, C2; };

    // RCA BA-6A, modo SINGLE: um unico RC (sem estagio lento) - attack 0,6 ms / release 0,33 s
    constexpr TimeSet kBa6aSingle { VM_DIODE_K, 0.33, 1.0e12, 0.0, 1.0 };

    // RCA BA-6A, modo DUAL: attack 0,6 ms / release 0,33 s (rapido) e attack 0,9 s / release 2 s (sustentado)
    constexpr TimeSet kBa6aDual { VM_DIODE_K, 0.7227016, 0.4487887, 0.0, 2.0053981 };

    // GE BA-5A, release automatico (manual): attack < 150 us;
    //   picos curtos isolados: 63 % de recuperacao em 0,3 s (faixa do manual 0,2-0,4 s);
    //   picos sustentados/recorrentes: ~40 % em ~0,3 s, 90 % em ~7 s.
    //   O manual nao da o tempo de carga do componente lento; sai do ajuste (~2,8 s).
    constexpr TimeSet kBa5aAuto { VM_DIODE_K_5A, 0.5085606, 0.6762242, 0.1774139, 4.6797499 };

    // DC block (acoplamento por capacitor/trafo ideal). 1 Hz: -0,01 dB em 20 Hz (resposta plana na banda
    // de audio); com 5 Hz caia -0,27 dB em 20 Hz (-0,53 dB com o PREAMP, que tem um segundo DC block)
    constexpr double kDcBlockHz      = 1.0;

    // ---- BIG: estagio de amplificacao com 6J7 (pentodo sharp-cutoff), fora do laco do AGC --------------
    // Ancoras RCA (Vp 250 V, Vg2 100 V, Vg1 -3 V): Ip = 2,0 mA, gm = 1225 uS, rp = 1 Mohm
    constexpr double kJ7Ip           = 2.0e-3;
    constexpr double kJ7Gm           = 1.225e-3;
    constexpr double kJ7Rp           = 1.0e6;
    constexpr double kJ7KneeV        = 45.0;      // joelho do pentodo (Vp, V): corrente cai abaixo disso
    constexpr double kJ7Soft         = 0.5;       // suavidade do corte de grid (V)
    constexpr double kBigBplus       = 250.0;     // B+ (V)
    constexpr double kBigLoadOhms    = 50000.0;   // carga de placa por valvula (ponto quiescente ~150 V)
    constexpr double kBigBiasV       = 3.0;       // bias de grid (V negativos), cap de catodo ideal
    constexpr double kBigGridPeakAtVerge = 1.0;   // V de pico no grid no verge (define o quanto o estagio "trabalha")
    constexpr double kBigHotDb       = 4.0;       // HOT: +dB de excursao de grid no 6J7 (ganho de sinal pequeno inalterado)
    constexpr double kBalSec         = 0.008;     // BAL-LIM: rampa ao cortar/religar o sidechain (evita estalo)
    constexpr double kBigMixSec      = 0.008;     // crossfade ao ligar/desligar e ao trocar PP/SE

    // ANTI-THUMP: rampa ao ligar/desligar o cancelamento (s)
    constexpr double kThumpSec       = 0.020;
}

// ---------------------------------------------------------------------------
//  Curva Ip(Vg1) da 6SK7: soma de secoes Child-Langmuir com cortes diferentes
//  (equivale ao grid de passo variavel -> corte remoto). Pre-tabelada (Hermite).
// ---------------------------------------------------------------------------
struct TubeTable
{
    static constexpr int    kSections = 9;
    static constexpr double kVc[kSections] = { 3.2, 5.0, 7.5, 10.5, 14.0, 19.0, 25.0, 32.0, 41.0 };
    static constexpr double kA [kSections] = { 3.950812e-04, 1.891048e-04, 1.692438e-04, 8.183948e-05,
                                               5.275156e-05, 2.062727e-05, 7.812141e-06, 7.263121e-07,
                                               3.339777e-06 };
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

// conducao de grid: identidade ate 0 V; acima disso, compressao suave (C1) que satura em ~kGridConductV
inline double gridConduction (double v)
{
    return v <= 0.0 ? v : cfg::kGridConductV * std::tanh (v / cfg::kGridConductV);
}

// ---------------------------------------------------------------------------
//  Estagio BIG: 6J7 com carga resistiva. Sem memoria (sem capacitancias) -> a curva de
//  transferencia Vp(Vg1) e resolvida uma vez (reta de carga + pentodo) e pre-tabelada.
//    Ip(Vg1,Vp) = K (softplus((Vg1+Vc)/s) s)^1,5 * tanh(Vp/Vk) * (1 + (Vp-250)/(rp Ip0))
// ---------------------------------------------------------------------------
struct Pentode6J7Table
{
    static constexpr double vMin = -24.0, vMax = 4.0, h = 0.005;
    std::vector<double> vp;

    void build (double kScale, double vcShift)
    {
        // K e Vc a partir de Ip e gm em Vg1 = -3 V  (Ip ~ K e^1,5, gm = 1,5 K e^0,5  ->  e = 1,5 Ip/gm)
        const double e0 = 1.5 * cfg::kJ7Ip / cfg::kJ7Gm;
        const double Vc = e0 + 3.0 + vcShift;
        const double K  = kScale * cfg::kJ7Ip / (e0 * std::sqrt (e0));
        const double lambda = 1.0 / (cfg::kJ7Rp * cfg::kJ7Ip);

        const int n = (int) std::lround ((vMax - vMin) / h) + 2;
        vp.assign ((size_t) n, 0.0);
        for (int i = 0; i < n; ++i)
        {
            const double vg = vMin + h * i;
            const double e  = TubeTable::softplus ((vg + Vc) / cfg::kJ7Soft) * cfg::kJ7Soft;
            const double I0 = K * e * std::sqrt (e);

            auto f = [&] (double ip)
            {
                const double v = cfg::kBigBplus - cfg::kBigLoadOhms * ip;
                return I0 * std::tanh (std::max (v, 0.0) / cfg::kJ7KneeV) * (1.0 + lambda * (v - 250.0)) - ip;
            };
            double lo = 0.0, hi = cfg::kBigBplus / cfg::kBigLoadOhms;
            for (int it = 0; it < 60; ++it)
            {
                const double mid = 0.5 * (lo + hi);
                (f (mid) > 0.0 ? lo : hi) = mid;
            }
            vp[(size_t) i] = cfg::kBigBplus - cfg::kBigLoadOhms * 0.5 * (lo + hi);
        }
    }

    inline double at (double vg) const
    {
        vg = std::min (std::max (vg, vMin), vMax - 2.0 * h);
        const double x = (vg - vMin) / h;
        const int    i = (int) x;
        const double t = x - i;
        return vp[(size_t) i] * (1.0 - t) + vp[(size_t) i + 1] * t;
    }
};

class Big6J7
{
public:
    void prepare (double verge)
    {
        const double m = cfg::kTubeMismatch;
        tabA.build (1.0, 0.0);
        tabB.build (1.0 + 0.025 * m, 0.10 * m);

        vq = -cfg::kBigBiasV;
        const double d = 0.01;
        gA  = -(tabA.at (vq + d) - tabA.at (vq - d)) / (2.0 * d);     // ganho de tensao de cada valvula (V/V)
        gB  = -(tabB.at (vq + d) - tabB.at (vq - d)) / (2.0 * d);
        vpQA = tabA.at (vq);
        vpQB = tabB.at (vq);
        scale = cfg::kBigGridPeakAtVerge / verge;                      // V de grid por unidade digital
    }

    // single-ended: uma 6J7, polaridade preservada, ganho de sinal pequeno = 1
    inline double singleEnded (double x, double drive = 1.0) const
    {
        const double v = x * scale * drive;
        return (vpQA - tabA.at (gridConduction (vq + v))) / (gA * scale * drive);
    }

    // push-pull: duas 6J7 em oposicao, saida diferencial ideal (pares se cancelam, resta o descasamento)
    inline double pushPull (double x, double drive = 1.0) const
    {
        const double v  = x * scale * drive;
        const double p1 = tabA.at (gridConduction (vq + v));
        const double p2 = tabB.at (gridConduction (vq - v));
        return (p2 - p1 - (vpQB - vpQA)) / ((gA + gB) * scale * drive);
    }

    double stageGain() const { return gA; }

private:
    Pentode6J7Table tabA, tabB;
    double vq = -3.0, gA = 50.0, gB = 50.0, vpQA = 150.0, vpQB = 150.0, scale = 1.0;
};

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

        gm0        = tubeA.transconductance (-cfg::kRestBiasV);                 // referencia do medidor de GR
        gmAvg0     = 0.5 * (gm0 + tubeB.transconductance (-cfg::kRestBiasV));
        verge      = std::pow (10.0, cfg::kVergeDbFS / 20.0);
        gridScale  = cfg::kGridPeakAtVerge / verge;            // V no grid por unidade digital
        detScale   = cfg::kDelayVolts / verge;                 // V no detector por unidade digital
        outNorm    = 1.0 / (2.0 * gmAvg0 * gridScale);         // ganho unitario (sinal pequeno) em repouso, mesmo com descasamento
        driveSmoothA = 1.0 - std::exp (-dt / cfg::kSatSmoothSec);
        drive = driveTarget;

        dcA = std::exp (-2.0 * 3.14159265358979323846 * cfg::kDcBlockHz / fs);
        thumpA = 1.0 - std::exp (-dt / cfg::kThumpSec);  thumpMix = thumpTarget;
        quiescentDiff0 = tubeA.current (-cfg::kRestBiasV) - tubeB.current (-cfg::kRestBiasV);
        big.prepare (verge);
        bigA = 1.0 - std::exp (-dt / cfg::kBigMixSec);
        bigMix = bigTarget;  seMix = seTarget;  hotDrive = hotTarget;
        balA = 1.0 - std::exp (-dt / cfg::kBalSec);  balMix = balTarget;
        reset();
    }

    // 0..1 -> excursao de grid de x1 ate x10^(kSatMaxDb/20)
    void setSaturation (double s01)
    {
        s01 = std::min (std::max (s01, 0.0), 1.0);
        driveTarget = std::pow (10.0, cfg::kSatMaxDb * s01 / 20.0);
    }

    // BIG: liga/desliga o estagio 6J7; singleEnded=false -> push-pull
    // hot = true -> +kBigHotDb de excursao de grid no estagio (mais saturacao, mesmo ganho de sinal pequeno)
    void setBig (bool on, bool singleEnded, bool hot = false)
    {
        bigTarget = on ? 1.0 : 0.0;
        seTarget  = singleEnded ? 1.0 : 0.0;
        hotTarget = hot ? std::pow (10.0, cfg::kBigHotDb / 20.0) : 1.0;
    }

    // BAL-LIM: bal = true corta o sidechain (detector desligado, tensao de AGC -> 0): a 6SK7 continua no
    // caminho do sinal, em repouso (bias -3 V, ganho unitario), com Grid Drive, descasamento etc.
    void setBalance (bool bal) { balTarget = bal ? 1.0 : 0.0; }

    // ANTI-THUMP: equivale ao trimpot de "thump balance" ajustado com perfeicao em qualquer ponto de GR.
    // Com o par de 6SK7 descasado, a diferenca das correntes de repouso (i1 - i2 com sinal zero) muda
    // quando o AGC move o bias -> degrau de baixa frequencia na saida (o "thump"). Ligado, essa parcela
    // e calculada a partir do bias atual e subtraida (relativa ao repouso, entao ligar/desligar sem
    // compressao nao produz degrau). Nao mexe no sinal de audio: a 2a harmonica do descasamento fica.
    void setThumpCancel (bool on) { thumpTarget = on ? 1.0 : 0.0; }

    // 0 = RCA BA-6A single, 1 = RCA BA-6A dual, 2 = GE BA-5A release automatico
    void setMode (int m) { ts = (m == 0) ? cfg::kBa6aSingle : (m == 2) ? cfg::kBa5aAuto : cfg::kBa6aDual; }

    void reset()
    {
        v1 = v2 = vEff = 0.0;
        for (int c = 0; c < 2; ++c) { hpX[c] = hpY[c] = 0.0; hp2X[c] = hp2Y[c] = 0.0; }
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

        const double vb = -(cfg::kRestBiasV + vEff);            // bias de grid comum (rest + AGC)
        double peak = 0.0;
        drive += driveSmoothA * (driveTarget - drive);          // saturacao: excursao de grid (suavizada)

        // ANTI-THUMP: corrente diferencial de repouso no bias atual (sinal zero), relativa ao repouso
        thumpMix += thumpA * (thumpTarget - thumpMix);
        if (thumpTarget < 0.5 && thumpMix < 1e-6) thumpMix = 0.0;
        const double q0    = thumpMix > 0.0 ? tubeA.current (vb) - tubeB.current (vb) : 0.0;
        const double qDiff = thumpMix * (q0 - quiescentDiff0);

        for (int c = 0; c < n; ++c)
        {
            const double xg = x[c] * gridScale * drive;          // push-pull: +xg / -xg
            const double i1 = tubeA.current (gridConduction (vb + xg));
            const double i2 = tubeB.current (gridConduction (vb - xg));
            const double y  = (i1 - i2 - qDiff) * outNorm / drive; // amp diferencial ideal, ganho = 1 em repouso

            // acoplamento AC ideal (remove o DC do descasamento -> "thump")
            const double yo = dcA * (hpY[c] + y - hpX[c]);
            hpX[c] = y;  hpY[c] = yo;
            x[c] = yo;
            peak = std::max (peak, std::abs (yo));
        }

        // ---- detector 6H6 (onda completa, linkado) + delay -------------------
        const double vd  = peak * detScale;
        const double exc = vd - cfg::kDelayVolts - v1;           // tensao sobre o diodo
        double iCharge = 0.0, gd = 0.0;
        if (exc > 0.0 && balTarget < 0.5)                         // BAL: detector desligado do controle
        {
            const double s = std::sqrt (exc);
            iCharge = ts.K * exc * s;                            // i = K v^1.5  (Child-Langmuir)
            gd      = 1.5 * ts.K * s;
        }

        // ---- rede RC dual:  C1(=1) || R1  ,  C1 --R2-- C2 -------------------
        const double iR2   = (v1 - v2) / ts.R2;
        const double dv1   = (iCharge - v1 / ts.R1 - iR2) * dt / (1.0 + gd * dt);      // semi-implicito no diodo
        const double dv2   = (iR2 - v2 * ts.invR3) / ts.C2 * dt;
        v1 = std::max (0.0, std::min (v1 + dv1, 70.0));
        v2 = std::max (0.0, std::min (v2 + dv2, 70.0));

        // ---- BIG (6J7), depois do ponto de tomada do detector --------------
        bigMix += bigA * (bigTarget - bigMix);
        seMix  += bigA * (seTarget  - seMix);
        hotDrive += bigA * (hotTarget - hotDrive);
        if (bigTarget < 0.5 && bigMix < 1e-5) bigMix = 0.0;
        if (bigMix > 0.0)
        {
            for (int c = 0; c < n; ++c)
            {
                const double yd = x[c];
                double yB;
                if (seMix < 1e-5)            yB = big.pushPull (yd, hotDrive);
                else if (seMix > 1.0 - 1e-5) yB = big.singleEnded (yd, hotDrive);
                else                         yB = (1.0 - seMix) * big.pushPull (yd, hotDrive) + seMix * big.singleEnded (yd, hotDrive);

                const double yh = dcA * (hp2Y[c] + yB - hp2X[c]);   // tira o DC da retificacao do estagio
                hp2X[c] = yB;  hp2Y[c] = yh;
                x[c] = yd + bigMix * (yh - yd);
            }
        }
        else
        {
            for (int c = 0; c < 2; ++c) hp2X[c] = hp2Y[c] = 0.0;
        }
    }

    // reducao de ganho instantanea (dB, >= 0) a partir do bias de grade atual
    double gainReductionDb() const
    {
        const double g = tubeA.transconductance (-(cfg::kRestBiasV + vEff));
        return std::max (0.0, -20.0 * std::log10 (g / gm0));
    }

    double getV1() const { return v1; }
    double getV2() const { return v2; }
    double getVerge() const { return verge; }

private:
    double fs = 88200.0, dt = 1.0 / 88200.0;
    TubeTable tubeA, tubeB;
    double gm0 = 2e-3, gmAvg0 = 2e-3, verge = 0.25, gridScale = 1.0, detScale = 1.0, outNorm = 1.0, dcA = 0.999;
    double drive = 1.0, driveTarget = 1.0, driveSmoothA = 0.01;
    double v1 = 0.0, v2 = 0.0, vEff = 0.0;
    double balTarget = 0.0, balMix = 0.0, balA = 0.01;
    double thumpTarget = 0.0, thumpMix = 0.0, thumpA = 0.01, quiescentDiff0 = 0.0;
    cfg::TimeSet ts = cfg::kBa6aDual;
    double hpX[2] = { 0, 0 }, hpY[2] = { 0, 0 };

    Big6J7 big;
    double bigTarget = 0.0, seTarget = 0.0, bigMix = 0.0, seMix = 0.0, bigA = 0.01;
    double hotTarget = 1.0, hotDrive = 1.0;
    double hp2X[2] = { 0, 0 }, hp2Y[2] = { 0, 0 };
};
} // namespace varimu

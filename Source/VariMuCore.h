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
    constexpr double kScreenSupplyV  = 128.0;     // Thevenin da alimentacao de tela (ajustado pela fig. 4 do manual)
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

    // FAST ATK: multiplica a constante do diodo (K). BA-6A = 0,6 ms; Fairchild 660/670 (TC1/TC2) = 0,2 ms -> x3.
    // Medido (test/fast_attack_test.cpp, degrau +15 dB a 5 kHz): t63 261 us -> 68 us; sobra de pico em 1 ms
    // cai de +3,2 para +1,7 dB e em 2 ms de +1,7 para +0,8 dB acima do nivel final
    constexpr double kFastAttackK    = 3.0;
}

// ---------------------------------------------------------------------------
//  Curva Ip(Vg1) da 6SK7: soma de secoes Child-Langmuir com cortes diferentes
//  (equivale ao grid de passo variavel -> corte remoto). Pre-tabelada (Hermite).
// ---------------------------------------------------------------------------
struct TubeTable
{
    static constexpr int    kSections = 9;
    // ultima secao em 39 V: gm(-35 V) = 10 uS como na folha da RCA (com 41 V dava 12 uS)
    static constexpr double kVc[kSections] = { 3.2, 5.0, 7.5, 10.5, 14.0, 19.0, 25.0, 32.0, 39.0 };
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
        big.prepare (verge);
        bigA = 1.0 - std::exp (-dt / cfg::kBigMixSec);
        bigMix = bigTarget;  seMix = seTarget;  hotDrive = hotTarget;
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

    // 0 = RCA BA-6A single, 1 = RCA BA-6A dual, 2 = GE BA-5A release automatico
    // FAST: attack mais rapido (detector com mais corrente de carga), pico inicial menor
    void setFastAttack (bool on) { setAttackScale (on ? cfg::kFastAttackK : 1.0); }
    void setAttackScale (double k) { attackScale = k; }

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

    Big6J7 big;
    double bigTarget = 0.0, seTarget = 0.0, bigMix = 0.0, seMix = 0.0, bigA = 0.01;
    double hotTarget = 1.0, hotDrive = 1.0;
    double hp2X[2] = { 0, 0 }, hp2Y[2] = { 0, 0 };
};
} // namespace varimu

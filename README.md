# Vari-Mu 6SK7

Compressor vari-mu minimalista: **3 knobs (Input / Threshold / Output) + trimpot de Grid Drive +
knob de passos TIME (com OFF) + botões PREAMP / PP-SE / HOT / FAST ATK + 1 VU de redução de ganho**.
Modelo "folha em branco" inspirado no RCA BA-6A: amplificadores, transformadores e NFB são **ideais**
(ganho unitário, sem cor). Todo o caráter vem do que reduz o ganho (e, se você ligar, do estágio 6J7 opcional).

## O que está modelado
| Parte | Modelo |
|---|---|
| Célula de ganho | par **push-pull de 6SK7** (remote cutoff, o primo sem top-cap da 6K7). Ip(Vg1) = soma de 9 seções Child-Langmuir com cortes diferentes (grid de passo variável), pré-tabelada em Hermite. Âncoras do datasheet: Ip(−3 V)=9,2 mA, gm(−3 V)=2,0 mS, gm(−35 V)≈10 µS. **Ponto de operação do BA-6A** (manual RCA IB-24735-2): tela 103 V, catodo 5,15 V. Bias de catodo compartilhado (Rk calculado = 351 Ω; esquema: R12 240 Ω + 16 Ω + pot BAL A 100 Ω) com o AGC entrando pelo center-tap do T1, então o catodo desce quando o AGC sobe (degeneração de modo comum). A tela é alimentada por resistência em série, então sobe quando a corrente cai; as correntes escalam com (Vg2/100)^1,5 |
| Descasamento | as duas válvulas não são idênticas (BA-6A não exige seleção): descasamento leve (`kTubeMismatch = 0,3`: +0,75 % de emissão e 36 mV de corte), calibrado pela folha do BA-6A: relação sinal/thump 21 dB mínimo / 26 dB típico com válvulas não selecionadas (medido: 28,1 dB a +5 dB e 23,7 dB a +10 dB acima do verge). Gera H2 residual e o "thump" quando o AGC muda. `cfg::kTubeMismatch = 0` deixa o par perfeito |
| Detector | 6H6 em onda completa, linkado L/R, catodos polarizados a **66 V** (delay, tabela de tensões do manual), sinal tirado das placas das 6V6 (saída, laço realimentado). BA-6A: carga resistiva pelos 10 kΩ de R55/R56 em C1 0,1 µF; BA-5A: lei `i = K·v^1,5` |
| Tempos | chave de 3 modos (abaixo), sobre a mesma rede RC de 2 nós: C1 rápido (+R1) e C2 lento acoplado por R2 (opcionalmente com descarga própria R3) |
| Sem controles | sem attack, release, ratio, threshold nem NFB |

## Modos de constante de tempo (ordem da chave)
| | **RCA BA-6A single** | **RCA BA-6A dual** | **GE BA-5A auto** |
|---|---|---|---|
| Attack | 10 kΩ × 0,1 µF = 1 ms (catálogo: 0,6 ms) | igual | < 150 µs (~130 µs a +10 dB) |
| Release, pico curto | 0,33 s (R11 3,3 MΩ × C1) | ~0,17 s (C1 descarrega por R11 e por R37 no C18 vazio) | 63 % em 0,3 s (manual: 0,2–0,4 s) |
| Release, sustentado | 0,33 s (igual) | C18 0,27 µF por R37 + R11 (~1,8 s; catálogo 2 s); medido 63 % em 0,83 s, 90 % em 3,3 s | ~40 % em 0,3 s, 90 % em ~7 s |
| Natureza | um único RC | dois estados fixos (rápido / lento) | contínuo, depende do programa |

* **Single** = só o RC rápido do BA-6A (`kBa6aSingle`): o release não depende da duração do pico (medido: 63 % em 0,334 s com burst de 20 ms, 0,5 s ou 2 s).
* **Dual** (`kBa6aDual`): valores reais do esquema, R37 3,3 MΩ em série com C18 0,27 µF em paralelo com C1. O "attack lento 0,9 s" do catálogo é R37 × C18.
* **BA-5A** (`kBa5aAuto`): o manual não dá o tempo de carga do componente lento nem o ponto exato onde a recuperação desacelera; o ajuste reproduz os três números do manual e deixa o resto sair da rede (carga do lento ≈ 2,8 s). O BA-5A original **não é vari-mu** (é limitador por realimentação variável com atraso na entrada); aqui só os tempos são dele, a célula continua sendo a 6SK7.

## Controles
* **Input** −12…+24 dB: quanto você empurra a célula.
* **Threshold** −36…0 dBFS (padrão −12, o verge fixo das versões anteriores): nível de pico na saída onde a limitação começa. Funciona como um atenuador no caminho até a 6H6, então o delay de 66 V e a lei de controle não mudam e o ratio do manual (~2 dB de subida para 20 dB acima) vale em qualquer posição (medido: 2,10 / 2,16 / 2,39 dB com −24 / −12 / −3 dBFS; no alto a 6SK7 recebe mais sinal e curva um pouco mais). A saída acompanha o threshold; compense no Output.
* **Grid Drive** (trimpot com fenda no centro do painel) 0…100 %: aumenta a excursão de sinal no grid das 6SK7 (0 % = original; 100 % = +18 dB), **sem mudar o verge nem o ganho de sinal pequeno**. Mais excursão = mais curvatura do gm (3ª harmônica), corte no lado negativo e condução de grid (limite suave em ~0,7 V) no positivo.
* **Output** −24…+24 dB: ganho depois do detector e do PREAMP.
* **Chave de tempo**: BA-6A single / BA-6A dual / BA-5A auto (na GUI; para o host: RCA BA-6A single / RCA BA-6A dual / GE BA-5A auto).
* **TIME** (knob de passos SINGLE / DUAL / BA-5A / **OFF**): os três primeiros passos escolhem a constante de tempo; **OFF** é o antigo BAL-LIM em BAL, compressão desligada, como no BA-6A. Só o **sidechain** é cortado (detector desligado do controle; a tensão de AGC cai a zero com rampa de ~8 ms, sem estalo). A célula de **6SK7 continua no caminho do sinal**, em repouso (bias −3 V, ganho de sinal pequeno unitário), com Grid Drive, descasamento e todo o resto; o VU vai a 0. Voltar para um dos outros passos = **LIM**, compressão normal; ao voltar, o attack parte do zero. Medido: com sinal +15 dB acima do verge, BAL devolve a saída ao nível de entrada (GR 0,00 dB, +0,1 dB de curvatura da 6SK7).
* **BYPASS** (botão com lâmpada amarela, também é o bypass do host): sinal seco atrasado pela mesma latência do oversampling (49 amostras a 2x) e crossfade de 10 ms, sem estalo nem deslocamento de fase.
* **Tampa PREAMP ADJ.** (à esquerda do VU): esconde PREAMP, push-pull/single-end e HOT. Clique na tampa para abrir e em CLOSE para fechar; a posição é salva com a sessão.
* **Painel**: visual de painel de broadcast em olive drab martelado com medidor iluminado (escala 20..0 dB), knobs pretos sobre placas de latão e fitas de rótulo. Os parâmetros do host continuam os mesmos (`mode` + `bal`), então sessões antigas abrem na posição certa.
* **FAST ATK** (botão com lâmpada azul): attack ~3× mais rápido, na faixa do Fairchild 660/670 (0,2 ms nos TC1/TC2, contra 0,6 ms do BA-6A), com pico inicial menor; o release de cada modo não muda. Medido (`test/fast_attack_test.cpp`, degrau +15 dB acima do verge): t63 a 5 kHz 261 µs → 68 µs; sobra de pico acima do nível final em 1 ms +3,2 → +1,7 dB, em 2 ms +1,7 → +0,8 dB. O primeiro meio ciclo ainda passa (o detector olha a saída, como no BA-6A e no 670). Desligado por padrão, então sessões antigas abrem com o mesmo som.
* **Resposta plana**: os DC blocks (acoplamento ideal) foram de 5 Hz para 1 Hz. Antes: −0,27 dB em 20 Hz (−0,53 dB com PREAMP). Agora o processador completo fica dentro de ±0,1 dB de 10 Hz a 20 kHz (`test/freq_test.cpp`).
* **PREAMP** (botão com lâmpada): liga um estágio de amplificação com **6J7** (pentodo sharp-cutoff, Vp 250 V, Vg2 100 V, Ip 2 mA, gm 1225 µS, rp 1 MΩ), carga de 50 kΩ, bias −3 V, ganho de sinal pequeno normalizado para 1. Fica **depois** do ponto de tomada do detector (fora do laço do AGC), então ligar/desligar não muda o comportamento da compressão.
* **6J7 PUSH-PULL / SINGLE-ENDED** (botão ao lado): *push-pull* = duas 6J7 em oposição com saída diferencial ideal (pares se cancelam, sobra 3ª e um pouco de 2ª do descasamento); *single-ended* = uma 6J7 (2ª harmônica dominante).
* **HOT** (botão com lâmpada vermelha): aumenta um pouco a saturação da 6J7 do PREAMP: **+4 dB** de excursão de grid (`kBigHotDb`), ganho de sinal pequeno inalterado. Só tem efeito com o PREAMP ligado.
* **VU**: redução de ganho 0–30 dB (escala simétrica do medidor do BA-6A, com CHECK e HEATER), balística VU (2ª ordem, 300 ms). O ponteiro **repousa à direita (0 dB) e anda para trás** (esquerda) conforme a redução aumenta; a zona vermelha (15–20 dB) fica à esquerda. Moldura e mostrador com cantos arredondados.
* **Visual**: painel dourado champanhe escovado (estilo Raytheon RL-10), botões e knobs escuros. `test/snapshot.cpp` renderiza a janela para PNG sem abrir host.

Processa a 2× (FIR fase linear, latência informada ao host). Estéreo linkado ou mono.

## Medições (1 kHz)
* Calibração contra o manual do RCA BA-6A (`test/ba6a_spec_test.cpp`). Curva estática x figura 4 do manual (dB acima do verge → subida da saída):

  | entrada | +2,4 | +4,4 | +8,4 | +12,4 | +16,4 | +20,4 | +24,4 |
  |---|---|---|---|---|---|---|---|
  | manual (fig. 4) | +0,40 | +0,60 | +0,95 | +1,30 | +1,65 | +2,10 | +2,45 |
  | modelo | +0,32 | +0,56 | +1,01 | +1,41 | +1,77 | +2,05 | +2,39 |

  | | BA-6A (folha) | modelo |
  |---|---|---|
  | 20 dB acima do verge | saída sobe 2 dB (fig. 4: 1,9 dB) | 2,01 dB |
  | THD com 10 dB de GR | < 0,75 % | 0,21 % |
  | THD com 15 dB de GR | < 1,0 % | 0,49 % |
  | Sinal/thump (+5 / +10 dB) | 21 dB mín., 26 dB típico | 28,1 / 24,0 dB |
  | gm da 6SK7 em −35 V | 10 µS | 9,9 µS |

  Valores tirados direto do esquema/tabela de tensões: catodo 5,15 V, tela 103 V, delay 66 V, 10 kΩ / 0,1 µF / 3,3 MΩ / 0,27 µF. O único valor ajustado pela curva é o Thevenin da alimentação de tela (128 V), que o esquema não deixa ler com certeza. Sem o efeito de tela a subida em +20 dB seria 1,6 dB.
* Grid Drive (`test/sat_test.cpp`, modo dual): THD no verge 0,03 % / 0,18 % / 0,49 % com 0 / 50 / 100 %; a +10 dB acima do verge 0,27 % / 1,7 % / 10 % (quase tudo 3ª harmônica).
* PREAMP (`test/big_test.cpp`, excursão base 1,0 V, no verge): push-pull 1,2 % THD, single-ended 3,0 % (H2 dominante). Com HOT: push-pull 3,5 % (H3), single-ended 4,7 % (H2 3,4 % + H3 3,2 %).
* Modos de tempo (`test/mode_test.cpp`), BAL-LIM (`test/bal_test.cpp`) e processador completo (`test/proc_test.cpp`).

## Compilar (Windows, via GitHub)
1. Suba esta pasta para um repositório do GitHub.
2. Aba **Actions → Build VST3 (Windows) → Run workflow** (ou só dê push).
3. Baixe o artefato `VariMu6SK7-VST3-Windows` e copie `Vari-Mu 6SK7.vst3` para `C:\Program Files\Common Files\VST3`.

## Ajuste fino
Tudo está em `namespace varimu::cfg` (Source/VariMuCore.h): `kBa6aSingle` / `kBa6aDual` / `kBa5aAuto` (tempos), `kSatMaxDb` / `kGridConductV` (Grid Drive), `kBigGridPeakAtVerge` / `kBigHotDb` / `kBigLoadOhms` / `kBigBiasV` (PREAMP), verge, bias de repouso, sinal de grid no verge, descasamento, delay do 6H6, constante do diodo, corner do DC block.

## Compatibilidade de projetos
Os IDs internos dos parâmetros não mudaram (`input`, `saturation`, `output`, `mode`, `big`, `bigse`, `hot`, `bal`), só os nomes exibidos. Na v1.1.0 entraram `threshold`, `fast` e `bypass` (versão 2 do ParameterID); sessões antigas abrem com eles no padrão (−12 dBFS / desligado / desligado), que é o som da v1.0. O parâmetro `mode` agora tem 3 posições (single = 0, dual = 1, BA-5A = 2; padrão = dual): projetos salvos antes dessa versão com a chave em dual/BA-5A abrem uma posição deslocada.

## Suposições (vale conferir)
* O BA-6A original usa **6SK7**, não 6K7 (mesma família remote cutoff; a 6SK7 é a versão sem top-cap). A curva é um ajuste nas âncoras de datasheet, não uma digitalização das curvas RCA.
* Os tempos do manual foram tratados como constantes de tempo (1/e).
* Ponto de operação (tensão de delay, nível de grid no verge, carga e B+ do 6J7) estimado; não há esquema aqui.
* Em Input muito alto (> ~25 dB acima do verge) a célula distorce forte, como a original distorceria fora da faixa especificada.

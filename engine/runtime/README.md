# Hospedagem do runtime SNESRecomp no motor LV2

Este diretório contém a cola que permite ao motor LV2 hospedar o runtime do
SNESRecomp (o jogo original recompilado) no mesmo NRO.

## Como funciona

- `snes_runtime.c` é compilado no conjunto do runtime (ele precisa dos
  headers do SNESRecomp), não pelo Makefile do motor.
- O Makefile do motor linka os objetos do runtime através de
  `LV2_RUNTIME_DIR` (variável, com valor padrão local).
- O modo só ativa quando existe `snes_runtime.flag` no SD:
  `sdmc:/switch/lost-vikings-2-nx/snes_runtime.flag`.
- A ROM é lida de `sdmc:/switch/lost-vikings-2-nx/roms/LostVikings2.sfc`.
- O log fica em `sdmc:/switch/lost-vikings-2-nx/snes_runtime.log`.

## O que NÃO está no repositório

- Os objetos do runtime (`LV2_RUNTIME_DIR`): são gerados localmente a partir
  do framework SNESRecomp e das dependências pinadas (ver docs de RE do
  projeto). Nunca commitar ROM, objetos gerados ou executáveis do jogo.
- A ROM: é do usuário e vive no SD.

## Estado validado localmente (Eden)

- ROM lida e validada (`kSnesRom_Ok`).
- `RtlRegisterGame` + `SnesInit` ok.
- 1200 quadros executados e apresentados; frame completo renderizado.
- Áudio audível (callback SDL2 -> `RtlRenderAudio`).
- Input funcionando: `joypad_set_pad` + `g_snes->input1_currentState`
  (o `joypad_latch` sobrescreve `g_jp.pad` a partir desse campo).

## Desempenho (medido, 1200 quadros no Eden)

Ranking com A/A calibrado (ruido de 0,1% na media):

| Configuracao | ms/quadro | fps |
|---|---|---|
| `-O1` | 26,40 | 37,9 |
| `-O2` completo | 25,22 | 39,6 |
| **`-O3` no runtime SNES (resto `-O2`)** | **23,22** | **43,1** |
| `-O3` completo | 23,86 | 41,9 |

Decisao: manter **`-O3` apenas no caminho quente do runtime SNES** (o
`-O3` geral regride ~3%, provavelmente por inchaco de codigo). Ganhos
adicionais devem vir de cobertura AOT, nao de flags.

Audio: ~90% do tempo e execucao guest; a ~40 fps o S-DSP produz ~66% do
audio em tempo real, o que causa os estalos (underrun). A correcao real
e o fps, nao o buffer.

## Fallback

Sem o arquivo-sinal o motor roda normalmente (visualizador LVM2).

## Baseline de desempenho (Eden)

Benchmark reportado em 23/12/2026, com 1200 quadros por configuração e
calibração A/A indicando ruído de 0,1% na média:

| Configuração | ms/quadro | FPS |
|---|---:|---:|
| `-O1` | 26,40 | 37,9 |
| `-O2` completo | 25,22 | 39,6 |
| **`-O3` somente no runtime SNES (restante em `-O2`)** | **23,22** | **43,1** |
| `-O3` completo | 23,86 | 41,9 |

**Decisão de build:** manter `-O3` somente nos objetos do runtime SNESRecomp e
`-O2` no restante do motor. Nesta amostra, a configuração seletiva reduz o
tempo médio por quadro em 12,0% frente ao `-O1` (23,22 contra 26,40 ms) e em
7,9% frente ao `-O2` completo (23,22 contra 25,22 ms). O `-O3` global ficou
cerca de 2,8% mais lento que o `-O3` seletivo.

O ranking é evidência de benchmark reportada, não resultado reproduzido por
CI. Como os objetos SNESRecomp são gerados fora deste repositório, a receita
local que os compila deve preservar a seleção de flags por objeto. O Makefile
do motor, isoladamente, não demonstra quais flags foram usados na geração de
`LV2_RUNTIME_DIR`.

O próximo vetor de otimização é aumentar a cobertura AOT do código guest para
reduzir o trabalho do interpretador, em vez de aplicar `-O3` globalmente.

## Telemetria de desempenho e trace PPU

O trace detalhado dos registradores PPU é **opt-in**:
- padrão: `RT_PPU_TRACE=0`, sem leituras/comparações e gravações do trace no loop;
- diagnóstico curto: recompilar o objeto externo `snes_runtime.o` com
  `-DRT_PPU_TRACE=1`; por padrão, isso registra mudanças de modo/mapa sem
  escrever uma linha a cada alteração de scroll;
- diagnóstico de scroll: adicionar também `-DRT_PPU_TRACE_SCROLL=1`, somente
  para capturas curtas; scroll contínuo pode gerar escrita no SD a cada quadro;
- não usar trace PPU/scroll ligado para medir FPS.

A telemetria leve de desempenho fica ligada por padrão
(`RT_PERF_TRACE=1`) e grava uma linha por 120 quadros com médias por quadro:
- `run_frame`: execução recompilada do jogo;
- `ppu_trace`: custo do trace detalhado (zero com trace desligado);
- `draw_ppu`: composição/desenho da PPU;
- `present`: upload da textura e apresentação SDL;
- `loop`: tempo total do loop, incluindo eventos/input;
- `fps`: taxa efetiva da janela medida.
- a cada intervalo, uma linha `guest` mostra a divisão incremental dos ciclos
  S-CPU entre interpretador, código compilado/AOT e idle/replay, além de
  Esses percentuais são contabilidade de ciclos modelados do SNES, não tempo
  de CPU do Switch; os tempos reais do host vêm de `perf[]` (`run_frame`,
  `draw_ppu`, `present`, `loop`, `fps`).
  instruções interpretadas, tier-downs e ciclos interpretados do SA-1.
  A leitura usa os contadores sempre ativos do próprio SNESRecomp; não ativa
  profiling por opcode nem gera arquivos de coverage.

As flags são aplicadas ao compilar o objeto externo `snes_runtime.c`, não
ao Makefile da engine. Para benchmark limpo, manter `RT_PPU_TRACE=0`;
`RT_PERF_TRACE=0` remove até a amostragem por contador de alta resolução.

## Estado da expansão widescreen

A saída 342x224 (43 px extras por lado) é o padrão dos builds atuais.
O define legado `RT_SNES_NATIVE_256` é ignorado para evitar que receitas antigas
desativem silenciosamente a expansão. O modo 256x224 só pode ser selecionado
deliberadamente com `-DRT_SNES_FORCE_NATIVE_256=1`; não usar essa opção no NRO
destinado ao Eden quando o objetivo for widescreen.

O runtime não aplica mais Repeat/Mirror global em BG2. A política anterior
(`wsLayerRepeat = 0x02`) substituía a amostragem natural do tilemap nas
margens pela repetição da linha nativa e, portanto, impedia a expansão real
da área de mundo nessa camada.

Com `PpuSetExtraSpace(43)`, o renderer upstream deixa BG1/BG2 amostrarem
naturalmente o tilemap nas colunas extras usando o scroll PPU do guest; BG3
permanece no comportamento padrão/clamp. Isso é a primeira configuração de
expansão de mundo sem duplicação artificial. Ainda não é uma política final:
os limites do mundo, HUD e telas sem cenário precisam ser identificados pelo
trace antes de habilitar view-anchor ou world-mirror/clip. Não há build nem
validação Eden deste ajuste neste commit.

## Diagnóstico PPU para widescreen

O runtime registra em `snes_runtime.log` as transições observadas nos
registradores PPU ao fim de cada `run_frame()`, sem escrever uma linha quando
os valores monitorados permanecem iguais. Cada entrada inclui:

- `bgmode`, `mosaic`, `setini` e `obsel`;
- máscaras de BG/OBJ habilitadas em main/sub screen;
- para BG1..BG4: BGxSC bruto, endereço-base do tilemap em VRAM, dimensões
  32/64 tiles e scroll X/Y;
- BG12NBA/BG34NBA bruto e base de caracteres em VRAM decodificada por BG;
- política widescreen ativa (repeat/mirror e margens efetivas).

A leitura usa os campos de registradores públicos de `Ppu` no snapshot
SNESRecomp `953078cc49d8da84658d8fb3609339abd59109cf`. O trace é amostrado
no limite do frame: ele identifica configuração e scroll finais, mas NÃO
captura mudanças raster/HDMA transitórias ocorridas e revertidas dentro do
mesmo frame. Se o jogo usar splits raster, o próximo passo será instrumentar
as escritas PPU no ponto de despacho, com PC/scanline, sem alterar a ordem do
barramento.

O trace grava no SD e pode afetar desempenho; não usar esse build para
benchmark. A injeção temporária de START e a leitura serial de diagnóstico
foram removidas do loop normal.


### Limites de mundo na cena com BG1/BG2 64x32

A captura/trace da cena de cemitério identificou BG1 em `$1800` e BG2 em
`$1000`, ambos 64x32 entradas, tiles 8x8 (`bgmode=$09`), portanto 512x256 px.
O runtime aplica `PpuSetWidescreenLayerWorldClipBand()` separadamente às duas
camadas, com limites horizontais `[0,512)` e cada camada usando o próprio
scroll PPU como referência.

A política só é ativada quando o layout observado coincide: Mode 1, BG1/BG2
com tiles 8x8, mapas 64x32 e as bases acima. BG3/HUD não é expandido. O clipping
só remove pixels sintéticos nas margens fora do mundo; não recorta as colunas
nativas 0..255 nem arte legítima do mundo que já apareça na margem.

O ajuste está publicado, mas ainda precisa de rebuild do NRO e validação no
Eden. A hipótese de mapa 512 px está comprovada para esta configuração PPU,
não para todos os níveis/telas. `WorldClipBand` contém margens; não é edge
extension constante. Se o resultado visual exigir preenchimento em vez de
transparência/backdrop, a alternativa a avaliar é `WorldMirrorBand` ou uma
política explícita de extensão de borda.

## Overlay in-game em Rust

O overlay inicial está separado em duas partes:

- rust-overlay/: máquina de estados Rust no_std, sem alocação; recebe edges normalizados do controle e retorna IDs de ação.
- source/overlay_sdl.c: desenho SDL2 com fonte bitmap 5x7 e painel translúcido.
- include/lv2_overlay.h: ABI C/Rust (Lv2OverlayState, botões e ações).

O primeiro menu foi deliberadamente reduzido a duas opções realmente implementadas: CONTINUAR e AUDIO LIGADO/MUDO. O toggle silencia a saída inteira do runtime (música e efeitos), não apenas a música. Não há ainda inventário, troca de viking, restart ou retorno ao título; não aparecem como ações falsas no menu.

Com LV2_WITH_RUST_OVERLAY, snes_runtime.c:
- converte apenas transições de botões (D-pad, A, B e Start) em eventos Rust;
- congela run_frame() enquanto o painel está aberto, preservando o último framebuffer e mantendo o callback SDL de áudio ativo;
- neutraliza o input do guest enquanto o menu está aberto, inclusive no frame em que o menu fecha;
- desenha o painel por cima da imagem já apresentada.

### Habilitação opt-in

O Makefile aceita RUST_OVERLAY=1 e linka o arquivo rust-overlay/target/aarch64-nintendo-switch-freestanding/release/liblv2_overlay.a. O build do crate deve ser feito antes:

    cd engine/rust-overlay
    cargo build --release --target aarch64-nintendo-switch-freestanding

Depois, buildar o objeto externo snes_runtime.c com -DLV2_WITH_RUST_OVERLAY -Iengine/include e incluir o header SNESRecomp como na receita local atual. Por fim, executar o Makefile do motor com RUST_OVERLAY=1. O runtime SNES é compilado fora do Makefile do motor, então a flag precisa estar presente também nessa compilação externa.

A integração permanece opt-in: sem a flag, o NRO e o caminho atual não referenciam símbolos Rust. Não foi possível executar cargo test ou compilar o target Switch neste ambiente porque rustc/cargo não estão instalados. O target Rust Switch é Tier 3; disponibilidade de core depende da toolchain. O NRO ainda não foi compilado nem testado no Eden com o overlay.

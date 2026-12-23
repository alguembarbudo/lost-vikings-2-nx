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

## Fallback

Sem o arquivo-sinal o motor roda normalmente (visualizador LVM2).

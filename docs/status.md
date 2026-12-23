# Status do port

Atualizado em 2026-12.

## Feito

### SNES (fonte visual principal)

- Extrator autocontido a partir da ROM: `tools/lv2_assets.py`
  (TOC PAK, 341 assets, nomes, descompressão RLE/LZ).
- Conversor `tools/snes_convert.py`:
  - 341 assets descomprimidos (304 comprimidos);
  - 63 paletas;
  - 47 níveis (tilemap/tiles/paleta/prévia), incluindo menus 8bpp;
  - 131 assets de gráfico + folhas de contato;
  - 453 frames de personagem (erik, baelog, olaf, fang, scorch, special);
  - 478 entradas de texto.
- Validação visual contra 45 sheets ripadas do jogo; paletas de NPCs
  corrigidas.

### DOS (complemento de mídia)

- `tools/dos_audio.py` valida e extrai:
  - 15 trilhas `.SON` (SIFF) regravadas em WAV; 14/15 idênticas aos WAV originais;
  - 725 falas WAV (PCM 8-bit mono 22050);
  - 35 bancos `.SLV` → 1852 amostras nomeadas em WAV;
  - 10 FMVs `.VB` analisados, trilha de áudio extraída e vídeo VBV1
    decodificado (5084 quadros, stream consumido exatamente);
  - `TRAILER.SFA` (MVE): chunks/opcodes mapeados;
  - `DATA.DAT` inspecionado;
  - inventário de níveis `DOS/` e `WIN95/`.

### Motor (Switch)

- Esqueleto do motor em `engine/` (C, SDL2 + libnx): tela inicial em revisão para fidelidade SNES 1:1 (níveis SNES de menu/logos;
  FMV DOS removido do fluxo automático, disponível apenas por atalho de dev), e no jogo lê os 47 níveis SNES exportados
  (`LVM2`: tiles indexados + tilemaps) do SD card, compõe a imagem, cria os
  três vikings nos pontos de spawn do jogo (`LSP2`, troca com L/R ou C) com
  física de plataforma (gravidade, pulo, colisão com chão e rampas),
  escreve o nome do nível com a fonte do jogo (`LFT2`), mostra as mensagens
  do jogo nos pontos de InfoBox (`A` lê o texto) e toca as músicas
  DOS em loop, com mixer de SFX (8 vozes) e audição dos sons extraídos.
  Compila para `lost-vikings-2-nx.nro` com devkitA64.
- Decodificador VBV1 em C (`engine/source/vb.c`), validado hash a hash
  contra a implementação em Python (1205 quadros do INTRO).
- HUD com a arte original do jogo (`hud_border`, `hud_items`,
  `hud_portrait_*`), no topo ou embaixo: três retratos 32x24, grade 2x2 de
  itens por viking, lixeira e pontos de HP. O layout nativo 256x48 segue o
  `hud.cpp` do AmiVikings2 (MPL-2.0) e foi conferido contra um frame dump da
  versão SNES; a tilemap da borda foi reconstruída casando os tiles do asset.
- Habilidades por viking conforme os textos do jogo (ver `docs/abilities.md`):
  Erik pula (B) e usa turbo boots no ar/turbo correndo (Y); Baelog golpeia com
  a espada (B) e usa o braço biônico de longo alcance (Y); Olaf bloqueia com o
  escudo (B), planeia na queda, encolhe (baixo) e usa impulso de gás (Y).
- Inventário 2x2 por viking com seleção, navegação e uso do item (X);
  efeitos dos itens ainda são PROTOTIPO.
- Self-test no NRO acionado por `selftest.flag`: 83 checks cobrindo
  hashes/quadro e duração do vídeo, áudio, texto dos objetos, colisão,
  montagem de entidades, overlay, progressão, inventário, layout do HUD,
  habilidades e mapeamentos de baixa confiança; última execução no Eden e no
  Lichii: 83 checks, 0 falhas. O CI também executa testes host-side da física.
- A reprodução automática da abertura DOS foi compilada para NRO; falta
  confirmar no Eden o enquadramento e sincronismo da sequência na tela.

## Pendente

### Qualidade e reprodutibilidade

- Validador padrão para os contratos `LVM2`, `LSP2`, `LFT2` e `TXT2` em
  `tools/validate_engine_assets.py`, com testes negativos e execução sem ROM
  em `tests/test_engine_formats.py`.
- Dependência Pillow declarada em `requirements.txt` e verificações
  automatizadas em `.github/workflows/ci.yml`.
- Validador de manifesto cruza os `kind` das 47 fases com
  `assets/entities/entities.txt`; na extração local atual encontrou 164 kinds
  distintos, sendo 72 ainda sem sprite/papel exportado. O modo `--strict` fica
  reservado ao gate de conteúdo depois que a matriz de RE fechar essas lacunas.
- `tools/content_smoke.py` valida o `levels.txt`, referências de arquivos,
  dimensões declaradas, encadeamento `next` e todos os contratos binários em
  uma única execução host-side.
- `tools/check_reproducible_assets.py` executa duas conversões isoladas e
  compara o conjunto completo de saídas e dumps brutos por tamanho/SHA-256;
  requer a ROM local e não altera `build/`.

### Motor (Switch)

- Tela cheia/modo dock, configurações e menu de opções.
- Colisão de teto e dos demais atributos do tilemap (água/perigo/escada).
- Runtime inicial de entidades: lista separada de `LevelObject`, papel derivado
  do asset, coletável confirmado (`kind=29/param1=32`), contador de chaves e
  transição mínima por porta/saída.
- Completar o dispatcher dos objetos do nível: inimigos com dano/morte, itens
  além da chave, portas condicionais, gatilhos e semântica dos parâmetros ainda
  precisam de evidência e implementação.
- Efeitos reais dos itens (hoje o uso consome o item como PROTOTIPO), barra de
  HP original (`hud_hpbar`), save/senhas e o restante do HUD.
- Reproduzir SFX e voz (WAV/ADPCM).

### Vídeo

- Decodificar o vídeo MVE (`TRAILER.SFA`) se o demo for aproveitado.

### Mídia

- Comprimir áudio para ADPCM/opus própria do port (não há encoder externo
  disponível no ambiente; hoje tudo fica em WAV PCM).
- Decodificar o áudio comprimido do MVE (tabela de deltas documentada).

### Conteúdo

- Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
- Revisar as paletas provisórias de água (w1/w4/w5) e "burning rope".
- Usar o texto SNES para localização (pt-BR).

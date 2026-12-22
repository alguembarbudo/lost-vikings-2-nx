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

- Esqueleto do motor em `engine/` (C, SDL2 + libnx): tela inicial (arte do
  menu + título + intro em FMV), e no jogo lê os 47 níveis SNES exportados
  (`LVM2`: tiles indexados + tilemaps) do SD card, compõe a imagem, posiciona
  três vikings com spawn genérico provisório (a leitura dos marcadores STRT
  com `y=-128` ainda não está resolvida; troca com C/Y), física de plataforma
  (gravidade, pulo, colisão com chão e rampas), nome do nível com `LFT2`,
  mensagens de InfoBox com `TXT2` (A lê o texto) e músicas DOS em loop, com
  mixer de SFX (8 vozes). Compila para `lost-vikings-2-nx.nro` com devkitA64.
- Decodificador VBV1 em C (`engine/source/vb.c`), validado hash a hash
  contra a implementação em Python (1205 quadros do INTRO).

## Pendente

### Motor (Switch)

- Tela cheia/modo dock, configurações e menu de opções.
- Colisão de teto e dos demais atributos do tilemap (água/perigo/escada).
- Despacho completo de entidades ainda pendente: os registros são lidos como
  `x/y/center_x/center_y/kind/param1/param2`. Auditoria local corrigida dos 47 níveis (1718 objetos, 47 valores e 245 pares
  (`param1`, `kind`)): 4 confirmados, 2 evidências fortes, 33 hipóteses e
  8 desconhecidos. Exige concordância de todos os kinds de um mesmo param1
  com o mesmo asset; `n >= 3` conta níveis que sustentam o asset por kind,
  não objetos do param1. Isso não decodifica o dispatcher nem prova
  identidade/comportamento; os 8 permanecem desconhecidos. `kind=36` e
  `kind=21/24` continuam sem interpretação de `param2`. CSVs/relatório privados não foram enviados ao GitHub.
- Inimigos, itens e HUD.
- Reproduzir SFX e voz (WAV/ADPCM).

### Engenharia reversa de entidades

- Revisão de geometria identificou uma inconsistência ainda aberta:
  `entityInfoBoxCreate()` na referência usa caixa 16×16 em
  `(x-center_x, y-center_y)`, mas os retângulos de destaque/debug do port
  usam `2*center_x/2*center_y` como dimensões. Isso trata offsets como
  meia dimensão. Registrado para correção posterior; **engine não alterado**.
  A referência `entityVikingCreate()` usa `uwPosX/uwPosY` diretamente
  e ignora os offsets centrais; a fórmula de spawn atual do port não é
  sustentada. Os marcadores STRT `y=-128` continuam ignorados, sem
  transformação/posição confirmada.

- A auditoria estatística de `param1` foi concluída nos 47 níveis:
  1718 objetos, 47 valores distintos e 245 pares `(param1, kind)`.
  Resultado corrigido: 4 confirmados (`36`, `2087`, `2093`, `2095`), 2 evidências
  fortes (`42`, `104`), 33 hipóteses e 8 desconhecidos (`162, 2083, 2071,
  2081, 2096, 2145, 2080, 2147`). A concordância entre todos os kinds de cada
  param1 impede promoção baseada apenas no asset top agregado.
- A auditoria não alterou o engine. Nenhum handler foi implementado nem
  validado em runtime. Os arquivos `param1_classes.csv`,
  `param1_evidence.csv` e `param1_report.md` são privados e não estão no Git.
- A linha das quatro sequências de 43 entradas de `LOSTV95.EXE` foi
  encerrada: não há referências PE absolutas/relativas à base; parecem
  sequências de código, não uma tabela indexada de handlers. O crosscheck
  das 78 relocações MZ de `LOSTV.EXE` também não encontrou ponteiros far
  convencionais próximos de `MOBD/CPLC/dosMAPD`. Próximo passo: evidência
  dinâmica do executável original ou análise do leitor 65816 da lista SNES.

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


### Limite da referência de entidades

Auditoria do código público AmiVikings2 (2026-12-22): sua tabela `s_pEntityDefs` é indexada por um enum interno, mas o jogo de referência instancia Erik/Baelog/Olaf/InfoBox manualmente em `state_game.cpp`. O `TODO` ainda marca o carregamento de entidades a partir do arquivo como pendente. Portanto, ela **não revela o dispatcher dos registros SNES** nem mapeia `kind/param1/param2` brutos para o enum interno. A referência continua útil para detalhes específicos de InfoBox/vikings, não como tabela global. Engine inalterado.


### Auditoria de relocações de LOSTV.EXE (2026-12-22)

Crosscheck local relatado pelo usuário: 78 relocações MZ, dois candidatos de palavra adjacente por entrada; zero proximidades (limiar 0x100 bytes) de `MOBD`/`CPLC`/`dosMAPD` e zero alvos inválidos. A área examinada é compatível com nomes de recursos e strings do loader, não com uma tabela de handlers alcançada por ponteiros far convencionais. Com a ausência de referências PE às quatro sequências de 43 entradas de `LOSTV95.EXE`, as duas hipóteses estáticas específicas foram encerradas. Isso não exclui outros dispatchers em regiões não examinadas. Relatório local não publicado; engine inalterado.

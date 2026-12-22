# Handoff - The Lost Vikings 2 para Nintendo Switch

Resumo do estado do port para outra pessoa/IA continuar.

## Objetivo

Port 1:1 de **The Lost Vikings 2** (Interplay/Beam Software) para o
**Nintendo Switch**, com motor próprio em **SDL2 + libnx**.

- Repositório: https://github.com/alguembarbudo/lost-vikings-2-nx
- Cópia de trabalho: `C:\Users\dias\AppData\Local\Temp\lvnx-lv2-port\repo`

## Fontes de dados (do usuário, nunca commitadas)

- ROM SNES: `E:\Games\Blizzard Arcade Collection\assets\roms\SNES\LostVikings2.bin`
  (MD5 `12853ccf...`; difere da USA validada `6808b453...` só no tileset do
  logo da Interplay - todo o resto é idêntico).
- Instalação DOS: `C:\Users\dias\Downloads\LV2iso`.

## Ferramentas do repo

- `tools/lv2_assets.py` - leitura da ROM: TOC PAK em `0x58000`, base LoROM
  `0x8B8000`, 341 assets, tabela de nomes, descompressão RLE/LZ (janela 4 KiB).
- `tools/snes_convert.py` - extrai/converte: 47 níveis, 131 gfx, 453 frames
  de personagem, 478 textos, 63 paletas; exporta assets do motor (`LVM2`,
  `LSP2`, `LFT2`, `TXT2`).
- `tools/dos_audio.py` - valida/extrai a mídia DOS: 15 músicas (SIFF/`SOUN`),
  725 falas WAV, 35 bancos `SLV` (1852 amostras nomeadas), 10 FMVs `VB`
  (vídeo VBV1 decodificado, 5084 quadros), `TRAILER.SFA` (MVE), `DATA.DAT`
  e o diretório dos 35 `LVL`.
- `tools/deploy_eden.ps1` - copia o NRO + assets para o SD do Eden.
- `engine/` - motor em C (SDL2 + libnx), Makefile do devkitA64.

## Motor (estado atual)

- Tela inicial (arte do menu, título na fonte do jogo, PRESS START).
- Intro em FMV (decodificador VBV1 em C, validado hash a hash contra o Python).
- 47 níveis SNES desenhados a partir de tiles + tilemaps (`LVM2`).
- Três vikings controláveis (`LSP2`) com gravidade, pulo e colisão (chão e
  rampas pelos atributos do tilemap), troca de viking ativo, câmera e zoom.
- Progressão pela ordem do jogo (`next_level`), mensagens dos objetos com
  texto (`TXT2`), música DOS em loop e mixer de 8 vozes de SFX.
- Log de execução em `sdmc:/switch/lost-vikings-2-nx/engine.log`.

Assets no SD do Eden (`sdmc:/switch/lost-vikings-2-nx/assets/`): `levels/`,
`sprites/`, `music/`, `sfx/`, `fmv/`, `font.lft2`, `levels.txt`, `texts.txt2`.

## Formatos documentados em `docs/`

- `snes_formats.md`: PAK, RLE/LZ, paletas, níveis, `LVM2`, `LSP2`, `LFT2`,
  `TXT2`, objetos e colisão.
- `dos_audio.md`: `SON`, `WAV`, `SLV`, `VB`, MVE, `DATA.DAT`, `LVL`.
- `reverse_engineering.md`: dossiê das entidades.

## Descobertas-chave sobre entidades

- Lista de objetos no def do nível:
  `[x i16, y i16, center_x i16, center_y i16, kind u16, param1 u16,
  param2 u16]`, terminada em `x = -1`.
- Esquema documentado pelo AmiVikings2: `center_x/y` são offsets assinados.
  No Help STRT, `param1=36`, `kind=31` e `param2=0x0106` identifica a
  cadeia `0x106`, que leva à mensagem 6. Isso não estabelece uma regra
  global para outros kinds. O `kind` bruto não é o enum interno da referência.
- No STRT: Erik/Baelog/Olaf aparecem na ordem `kind=0/1/2` e
  `param1=2087/2093/2095`; Help usa `kind=31`, `param1=36`,
  `param2=262`. Os três marcadores de spawn têm `y=-128`; o motor ainda
  ignora essas coordenadas negativas e usa spawn genérico provisório.
- Auditoria local de `param1`: 1718 objetos, 47 valores e 245 pares
  `(param1, kind)` nos 47 níveis. Classificação: 4 valores confirmados por
  referência/código (`36`, `2087`, `2093`, `2095`); 18 com evidência
  forte de coocorrência visual (100%, lift >= 4, n >= 3); 1 hipótese (`32`);
  24 desconhecidos. A lista dos desconhecidos é
  `2088, 100, 2048, 2159, 2091, 164, 162, 99, 2151, 2157, 2083, 2089,
  2153, 2082, 101, 2071, 2081, 2155, 2096, 103, 109, 2145, 2080, 2147`.
  **Não promover esses 24** por correlação de asset isolada.
- Há uma inconsistência no relatório de confiança: `param1=105` foi incluído entre os 18 fortes, mas tem `n=2`, abaixo do critério declarado `n >= 3`. A classificação foi preservada como reportada e precisa de revisão; pelo limiar literal, 17 linhas o satisfazem.
- Associações visuais fortes incluem `34/98/33/97 -> tile_elevator_updown1`,
  `0 -> obstacle_spike_ball_underwater_2`, `41/43/47 -> items_specials_w4`,
  `37 -> obstacle_flame`, `35/45 -> npc_time_machine`,
  `40/42 -> enemy_pirate`, `39 -> enemy_fish`, `107/105 -> npc_witch`,
  `46 -> projectile_dunno2` e `104 -> enemy_robot`. São associações
  estatísticas de assets, não identidade de entidade nem comportamento
  confirmado; `param1` ainda pode ser chave visual, classe, parâmetro ou
  combinação dependente de `kind`.
- Em `kind=29/30`, três valores de `param1` têm múltiplos textos; 28 textos
  são compartilhados por mais de um `param1` (ex.: “PRESS 'B' TO JUMP” em
  32 e 36). Portanto, preservar o par `(param1, kind)`, não tratar
  `param1` isoladamente como ID de texto.
- Os CSVs completos e o relatório permanecem privados em
  `build/analysis/`; nenhum dado derivado da ROM/instalação privada foi
  enviado ao GitHub. Nenhum handler foi implementado com base nessa auditoria.
- `param2` permanece dependente de `kind`: `kind=29/30` têm IDs de texto
  puros em casos `param1=36`; `kind=31` inclui o Help STRT; `kind=36`
  e `kind=21/24` continuam sem interpretação. Sequências longas de texto
  não provam uma conversa única.

## Diálogo e áudio: nova evidência da auditoria local

- Os nomes de SPEECH/*.WAV seguem <id_texto><personagens>.WAV. O sufixo
  observado usa B/E/F/O/S para os cinco jogáveis, N para narrador,
  T para Tomator, G para Gypsy e TM/SO/TR/DA para outros personagens.
- 445 dos 478 textos têm voz associada; 33 ainda não têm correspondência
  identificada. IDs 261–263 são exemplo de sequência textual com vozes
  alternadas ("I'm rubber..." / "Does not!" / "Does too!").
- Próximo trabalho: gerar tabela texto ↔ WAV ↔ falante e agrupar conversas
  candidatas. IDs consecutivos são apenas heurística; validar coerência textual,
  alternância de falantes e contexto do nível/gatilho antes de marcar uma
  cadeia como confirmada.
- kind=36: nos 68 casos auditados, o byte baixo é sempre par. Não tratar
  param2 como ID simples de texto. Dois subcampos (por exemplo, animação e
  quadro) são apenas hipótese.
- kind=21/24: valores observados são potências de dois isoladas, com byte
  baixo zero quando o bit está no byte alto. Compatível com flags/capacidades;
  significado dos bits ainda desconhecido.
- Esses resultados vieram da auditoria local relatada pelo usuário/OpenCode.
  WAVs e relatórios derivados da instalação privada permanecem fora do GitHub.

## Bloqueios

- **Comportamento das entidades** (inimigos, itens, portas): precisa do
  código original - desassemblar a ROM (65816) ou o `LOSTV.EXE` (x86).
  Já falharam: correlação com gráficos pré-carregados, atributos de colisão,
  tabelas indexadas na ROM, strings dos EXEs.
- **HUD**: o arranjo dos retratos não sai dos assets (está no código).
- **Senha**: algoritmo desconhecido.

## Próximos passos sugeridos

1. Investigar o despacho real de entidades nos executáveis DOS/Win95,
   especialmente as quatro tabelas candidatas de 43 ponteiros em
   `LOSTV95.EXE`; seguir referências até os handlers e distinguir seleção
   visual de comportamento.
2. Auditar os 245 pares `(param1, kind)` em busca de contraexemplos e
   tabelas intermediárias. Os resultados atuais são evidência estatística,
   não dispatcher decodificado.
3. Manter os 24 valores classificados como desconhecidos e `param1=32`
   como hipótese até haver evidência independente. Não implementar handlers
   por coocorrência de asset.
4. Depois de encontrar evidência de código, implementar entidades
   conservadoras e validar no Eden; confirmar também os marcadores STRT
   `y=-128` antes de alterar spawn/âncora.
5. Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
6. Codificar áudio em ADPCM para o port.

Os relatórios `param1_classes.csv`, `param1_evidence.csv` e
`param1_report.md` são artefatos locais privados; não adicioná-los ao Git.

## Como compilar/rodar

DevkitPro com devkitA64, libnx e SDL2 (já instalados nesta máquina):

```powershell
$env:DEVKITPRO = "C:/devkitPro"
$env:DEVKITA64 = "C:/devkitPro/devkitA64"
$env:PATH = "C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;C:\devkitPro\portlibs\switch\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
cd engine; make
```

O `.nro` gerado roda no emulador Eden (`C:\Emuladores\Switch\eden.exe`).

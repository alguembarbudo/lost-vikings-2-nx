# Handoff - The Lost Vikings 2 para Nintendo Switch

Resumo do estado do port para outra pessoa/IA continuar.

## Objetivo

Port 1:1 de **The Lost Vikings 2** (Interplay/Beam Software) para o
**Nintendo Switch**, com motor prÃ³prio em **SDL2 + libnx**.

- RepositÃ³rio: https://github.com/alguembarbudo/lost-vikings-2-nx
- CÃ³pia de trabalho: `<pasta do repo>`

## Fontes de dados (do usuÃ¡rio, nunca commitadas)

- ROM SNES: `<caminho da ROM>`
  (difere da USA validada sÃ³ no tileset do
  logo da Interplay - todo o resto Ã© idÃªntico).
- InstalaÃ§Ã£o DOS: `<pasta da instalaÃ§Ã£o DOS>`.

## Ferramentas do repo

- `tools/lv2_assets.py` - leitura da ROM: TOC PAK em `0x58000`, base LoROM
  `0x8B8000`, 341 assets, tabela de nomes, descompressÃ£o RLE/LZ (janela 4 KiB).
- `tools/snes_convert.py` - extrai/converte: 47 nÃ­veis, 131 gfx, 453 frames
  de personagem, 478 textos, 63 paletas; exporta assets do motor (`LVM2`,
  `LSP2`, `LFT2`, `TXT2`).
- `tools/dos_audio.py` - valida/extrai a mÃ­dia DOS: 15 mÃºsicas (SIFF/`SOUN`),
  725 falas WAV, 35 bancos `SLV` (1852 amostras nomeadas), 10 FMVs `VB`
  (vÃ­deo VBV1 decodificado, 5084 quadros), `TRAILER.SFA` (MVE), `DATA.DAT`
  e o diretÃ³rio dos 35 `LVL`.
- `tools/deploy_eden.ps1` - copia o NRO + assets para o SD do Eden.
- `engine/` - motor em C (SDL2 + libnx), Makefile do devkitA64.

## Motor (estado atual)

- Tela inicial (arte do menu, tÃ­tulo na fonte do jogo, PRESS START).
- Intro em FMV (decodificador VBV1 em C, validado hash a hash contra o Python).
- 47 nÃ­veis SNES desenhados a partir de tiles + tilemaps (`LVM2`).
- TrÃªs vikings controlÃ¡veis (`LSP2`) com gravidade, pulo e colisÃ£o (chÃ£o e
  rampas pelos atributos do tilemap), troca de viking ativo, cÃ¢mera e zoom.
- ProgressÃ£o pela ordem do jogo (`next_level`), mensagens dos objetos com
  texto (`TXT2`), mÃºsica DOS em loop e mixer de 8 vozes de SFX.
- Log de execuÃ§Ã£o em `sdmc:/switch/lost-vikings-2-nx/engine.log`.

Assets no SD do Eden (`sdmc:/switch/lost-vikings-2-nx/assets/`): `levels/`,
`sprites/`, `music/`, `sfx/`, `fmv/`, `font.lft2`, `levels.txt`, `texts.txt2`.

## Formatos documentados em `docs/`

- `snes_formats.md`: PAK, RLE/LZ, paletas, nÃ­veis, `LVM2`, `LSP2`, `LFT2`,
  `TXT2`, objetos e colisÃ£o.
- `dos_audio.md`: `SON`, `WAV`, `SLV`, `VB`, MVE, `DATA.DAT`, `LVL`.
- `reverse_engineering.md`: dossiÃª das entidades.

## Descobertas-chave sobre entidades

- Lista de objetos no def do nÃ­vel:
  `[x i16, y i16, w, h, f5, f6, f7]`, terminada em `x = -1`.
- `f6` = tipo de entidade (47 valores distintos em 1718 objetos).
- `f5` = Ã­ndice na tabela de textos para objetos conversÃ¡veis; nos spawns de
  viking Ã© o slot (0..2).
- `f7` = slot/subtipo ou flags.
- Tipos identificados: 2087/2093/2095 = spawns dos trÃªs vikings;
  2091 = Scorch; 2153 = Fang; 2096 = tela de senha; 2080/2081/2083 =
  continue/game over; 2089/2091/2153/2155/2157/2159 = opÃ§Ãµes YES/NO;
  2071 = cutscene; 36 = InfoBox (dica).
- ColisÃ£o: `attr = v >> 10` no tilemap - `0x01` chÃ£o plano, `0x30..0x35`
  rampas; `0x10`, `0x03`, `0x20`, `0x0C` ainda sem semÃ¢ntica.

## Bloqueios

- **Comportamento das entidades** (inimigos, itens, portas): precisa do
  cÃ³digo original - desassemblar a ROM (65816) ou o `LOSTV.EXE` (x86).
  JÃ¡ falharam: correlaÃ§Ã£o com grÃ¡ficos prÃ©-carregados, atributos de colisÃ£o,
  tabelas indexadas na ROM, strings dos EXEs.
- **HUD**: o arranjo dos retratos nÃ£o sai dos assets (estÃ¡ no cÃ³digo).
- **Senha**: algoritmo desconhecido.

## PrÃ³ximos passos sugeridos

1. Desassemblar o despacho de objetos e mapear tipo -> comportamento.
2. Com isso: inimigos, itens, portas, objetivos e habilidades por viking.
3. Mapear os 35 nÃ­veis DOS (`DOS/*.LVL`) com as fases SNES.
4. Codificar Ã¡udio em ADPCM para o port.

## Como compilar/rodar

DevkitPro com devkitA64, libnx e SDL2 (jÃ¡ instalados nesta mÃ¡quina):

```powershell
$env:DEVKITPRO = "C:/devkitPro"
$env:DEVKITA64 = "C:/devkitPro/devkitA64"
$env:PATH = "C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;C:\devkitPro\portlibs\switch\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
cd engine; make
```

O `.nro` gerado roda no emulador Eden (`<caminho do emulador Eden>`).

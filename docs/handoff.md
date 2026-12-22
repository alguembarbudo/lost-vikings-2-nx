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
- Esquema documentado pelo AmiVikings2: `center_x/y` são offsets assinados;
  `param1/param2` são parâmetros. Para Help, `param1=36` e `param2` contém
  o ID do diálogo. O `kind` bruto não deve ser confundido com o enum interno
  do projeto de referência.
- No exemplo STRT: Erik/Baelog/Olaf aparecem na ordem `kind=0/1/2` e
  `param1=2087/2093/2095`; Help usa `kind=31`, `param1=36`,
  `param2=262`. Os demais valores associados a Scorch, Fang, senha, continue,
  cutscene e opções ainda precisam ser classificados como parâmetros, não
  como classes globais.
- Os três spawns STRT têm `y=-128`. O motor ainda os ignora e usa o spawn
  genérico; o build atual registra esses marcadores no `engine.log` para
  orientar o próximo teste no Eden. A posição/âncora não deve ser alterada
  até confirmar como a coordenada negativa é tratada pelo jogo original.
- Nova hipótese para `param2`: byte baixo = ID da mensagem, byte alto =
  flags/qualificadores; byte baixo zero parece significar sem diálogo.
  Amostras `0x0106/0x4A18/0x5A0A/0x0C24/0x384E` apontam, respectivamente,
  para mensagens 6/24/10/36/78 e combinam com os textos da referência
  AmiVikings2. A cadeia `0x106` da referência também aponta para Box1 e usa
  a mensagem 6. A referência AmiVikings2 confirma diretamente apenas `0x106 -> Box1 -> mensagem 6`; sua tabela de cadeias tem tamanho `0x120`, portanto as outras quatro coincidências do byte baixo com `s_pMessages` seguem como evidência, não prova do dispatcher.
 O motor agora tenta resolver `param2 & 0xFF` nos InfoBoxes
  e registra o byte superior. Ainda falta validar todos os 565 candidatos
  e decifrar o significado dos bits altos. A correspondência anterior
  `0x106 -> TXT2[31]` foi descartada; `kind=31` não substitui o ID de texto.
- Modelo de dois níveis em investigação: `kind` apresenta coocorrência
  consistente com famílias de sprites/animações pré-carregadas; `param1`
  parece indicar classe/comportamento (36 no Help, 2087/2093/2095 nos spawns);
  `param2` fornece parâmetros. Para InfoBoxes, a hipótese de byte baixo como
  ID da mensagem tem cinco amostras positivas; byte alto ainda sem semântica.
  A tabela global `param1 -> comportamento` continua pendente. A evidência
  `kind -> asset` é correlação visual, não prova de índice direto de sprite.
  A ferramenta `tools/audit_snes_object_param2.py` cruza os metadados locais
  exportados com `text/texts.json`; execute após `snes_convert.py levels text`.

- Colisão: `attr = v >> 10` no tilemap - `0x01` chão plano, `0x30..0x35`
  rampas; `0x10`, `0x03`, `0x20`, `0x0C` ainda sem semântica.

## Bloqueios

- **Comportamento das entidades** (inimigos, itens, portas): precisa do
  código original - desassemblar a ROM (65816) ou o `LOSTV.EXE` (x86).
  Já falharam: correlação com gráficos pré-carregados, atributos de colisão,
  tabelas indexadas na ROM, strings dos EXEs.
- **HUD**: o arranjo dos retratos não sai dos assets (está no código).
- **Senha**: algoritmo desconhecido.

## Próximos passos sugeridos

1. Desassemblar o despacho de objetos e mapear tipo -> comportamento.
2. Com isso: inimigos, itens, portas, objetivos e habilidades por viking.
3. Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
4. Codificar áudio em ADPCM para o port.

## Como compilar/rodar

DevkitPro com devkitA64, libnx e SDL2 (já instalados nesta máquina):

```powershell
$env:DEVKITPRO = "C:/devkitPro"
$env:DEVKITA64 = "C:/devkitPro/devkitA64"
$env:PATH = "C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;C:\devkitPro\portlibs\switch\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
cd engine; make
```

O `.nro` gerado roda no emulador Eden (`C:\Emuladores\Switch\eden.exe`).

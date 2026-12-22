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
  `param1/param2` são parâmetros. No Help STRT, `param1=36`,
  `kind=31` e `param2=0x0106` identifica a cadeia de diálogo `0x106`,
  que leva à mensagem 6. Isso não estabelece uma regra global para outros
  kinds. O `kind` bruto não é o enum interno da referência.
- No exemplo STRT: Erik/Baelog/Olaf aparecem na ordem `kind=0/1/2` e
  `param1=2087/2093/2095`; Help usa `kind=31`, `param1=36`,
  `param2=262`. Os demais valores associados a Scorch, Fang, senha, continue,
  cutscene e opções ainda precisam ser classificados como parâmetros, não
  como classes globais.
- Os três spawns STRT têm `y=-128`. O motor ainda os ignora e usa o spawn
  genérico; o build atual registra esses marcadores no `engine.log` para
  orientar o próximo teste no Eden. A posição/âncora não deve ser alterada
  até confirmar como a coordenada negativa é tratada pelo jogo original.
- Auditoria local completa dos 565 candidatos `param1=36` nos 47 níveis:
  400 byte-baixo -> texto não vazio, 156 byte baixo zero e 9 entradas vazias.
  A codificação depende de `kind`: 29 (82 objetos) e 30 (32) têm IDs de texto
  puros 1..40 com byte alto zero; 21/24 parecem bitmasks; 36 (68 objetos)
  permanece desconhecido (IDs pares 4..80, byte alto variável); 31 inclui
  o Help STRT `0x0106`, cujo byte baixo 6 corresponde à mensagem esperada.
  O motor limita a resolução a `param1=36` e `kind=29/30/31`: valor integral
  em 29/30, byte baixo em 31. Outros kinds não são interpretados como texto.
  As cinco amostras 6/24/10/36/78 conferem com textos, mas só `0x106 -> Box1
  -> mensagem 6` é diretamente confirmado pelo dispatcher AmiVikings2.
  O relatório privado não foi enviado ao GitHub. A correspondência anterior
  `0x106 -> TXT2[31]` foi descartada; `kind=31` não é índice de texto.
- Modelo de dois níveis em investigação: `kind` apresenta coocorrência
  consistente com famílias de sprites/animações pré-carregadas; `param1`
  parece indicar classe/comportamento, mas a tabela global continua pendente.
  `param2` tem codificação dependente de `kind`, não uma máscara global.
  A auditoria dos 565 candidatos `param1=36` mostrou: `kind=29/30` têm
  IDs de texto puros; `kind=21/24` parecem bitmasks; `kind=36` permanece
  desconhecido; `kind=31` contém o Help STRT. O motor limita a consulta de
  texto a `kind=29/30/31`, usando o valor integral em 29/30 e byte baixo
  em 31. A evidência `kind -> asset` é correlação visual, não prova de
  índice direto de sprite. A ferramenta de auditoria usa apenas metadados
  locais exportados; o relatório privado não foi enviado ao repositório.

- Colisão: `attr = v >> 10` no tilemap - `0x01` chão plano, `0x30..0x35`
  rampas; `0x10`, `0x03`, `0x20`, `0x0C` ainda sem semântica.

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

1. Fechar a auditoria `param1 -> classe/comportamento` nos 47 níveis, cruzando
   `(param1, kind)` com textos de `kind=29/30`, falantes/vozes e ocorrências
   por fase. Preservar registros brutos, coordenadas e nível; separar evidência
   confirmada, forte, hipótese e desconhecida. Não inferir classe por mera
   proximidade ou coocorrência.
2. Só depois da tabela de evidências, implementar handlers conservadores para
   entidades conhecidas (inimigos, itens, portas, objetivos e habilidades).
3. Confirmar no Eden os marcadores STRT dos vikings (`y=-128`) e a seleção
   visual dos spawns; o spawn genérico atual é provisório.
4. Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
5. Codificar áudio em ADPCM para o port.

## Como compilar/rodar

DevkitPro com devkitA64, libnx e SDL2 (já instalados nesta máquina):

```powershell
$env:DEVKITPRO = "C:/devkitPro"
$env:DEVKITA64 = "C:/devkitPro/devkitA64"
$env:PATH = "C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;C:\devkitPro\portlibs\switch\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
cd engine; make
```

O `.nro` gerado roda no emulador Eden (`C:\Emuladores\Switch\eden.exe`).

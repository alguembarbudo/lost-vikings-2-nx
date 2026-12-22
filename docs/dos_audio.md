# Mídia da versão DOS

Documentação dos formatos que `tools/dos_audio.py` valida e extrai da
instalação DOS de The Lost Vikings 2. Os números abaixo vêm da instalação
usada no desenvolvimento.

## Inventário

| Diretório | Conteúdo |
|---|---|
| `MUSIC/` | 15 `.SON` + 15 `.WAV` pareados |
| `SPEECH/` | 725 `.WAV` de fala |
| `SOUND/` | 35 bancos `.SLV` |
| `FMV/` | 10 filmes `.VB` |
| `SFADEMO/` | `TRAILER.SFA`, `DATA.DAT` e executáveis |
| `DOS/`, `WIN95/` | 35 `.LVL` em cada |

## `MUSIC/*.SON` - música

Container **SIFF**:

```
"SIFF" u32 BE (tamanho do arquivo - 8) "SOUN"
  "SHDR" u32 BE 8   u32 LE duração_em_bytes  u16 taxa  u8 bits  u8 flags
  "BODY" u32 BE n   PCM 8-bit unsigned
```

- taxa 22050 Hz, 8 bits, mono (bit 0 de `flags` = estéreo).
- O `u32` de duração do `SHDR` é igual ao tamanho do `BODY`.
- O `.WAV` pareado é RIFF/WAVE com `fmt ` (PCM mono 8 bits 22050), `data` e
  `smpl` (36 bytes). Em 14 dos 15 pares o `data` é idêntico ao `BODY`; em
  `01THEME` difere em bytes isolados (±1..5 LSB) - o WAV parece ter sido
  regravado/limitado. O chunk `smpl` não é um sampler padrão: em
  `01THEME` e `13PIRA_M` carrega dados de amostra, nos outros é metadado.
- `dos_audio.py` regrava cada `.SON` como WAV canônico (é a fonte limpa).

## `SPEECH/*.WAV` - falas

WAV PCM 8-bit mono 22050 Hz. 707 arquivos têm `fmt ` + `data` + `LIST`
(metadados), 18 têm só `fmt ` + `data`. Total: ~45:57 de fala.

### Nomeação dos arquivos e vínculo com TXT2

A auditoria local mais recente identificou a convenção dos nomes como
<id_texto><personagens>.WAV. O prefixo numérico aponta para o texto e
o sufixo identifica quem fala. As letras observadas são:

| Sufixo | Falante |
|---|---|
| B/E/F/O/S | os cinco personagens jogáveis |
| N | narrador |
| T | Tomator |
| G | Gypsy |
| TM/SO/TR/DA | outros personagens |

Dos 478 textos extraídos para TXT2, 445 possuem voz associada segundo o
cruzamento local. Isso não significa que todos os textos devam ser
reproduzidos automaticamente: o sufixo precisa ser preservado para selecionar
a voz correta e há 33 textos sem arquivo de fala identificado.

Textos consecutivos com vozes alternadas fornecem candidatos fortes a turnos
de conversa. Exemplo observado: 261–263 formam a sequência
"I'm rubber..." / "Does not!" / "Does too!". A sequência é evidência para
reconstrução de diálogo, mas a proximidade dos IDs, sozinha, não prova que
todo bloco consecutivo seja uma conversa ou que a ordem numérica seja a ordem
de execução em todos os contextos.

Os nomes e as contagens acima vêm da auditoria local do usuário/OpenCode;
os arquivos WAV e os metadados privados não foram enviados ao repositório.

## `SOUND/*.SLV` - bancos de efeitos

Banco de amostras `.smp` nomeadas. Layout observado:

```
0    "DATA"
4    u32  (aponta 16 bytes depois do u32 seguinte)
8    u32  (offset do trailer no fim do arquivo)
12   registros de amostra ...
     trailer: "SOUN" u32 ponteiro ... "RRLC" u32 BE tamanho u32 LE n n*u32
```

Registro de amostra:

```
+0    u32 tamanho do PCM
+4    u32 taxa (22000/22050 e variações de ±10)
+8    u32 bits (8)
+12   u32 canais (1)
+16   u32 = cabeçalho + 62 (fim do nome)
+20   20 bytes zero
+40   10 bytes zero
+50   nome ASCII (12 bytes, ex. "firedth.smp")
+62   8 bytes reservados (sempre zero)
+70   PCM
      padding de 0..3 bytes: próximo = cabeçalho + 70 + n + ((4 - n % 4) % 4)
```

Diretório `RRLC` (no fim):

- `u32 BE` tamanho do payload = `4 + 4*n`;
- `u32 LE n` número de entradas;
- entradas `u32`: para cada amostra, `cabeçalho + 8`; as **4 últimas** são
  metadados (`[0x40000000 | x]`, um valor pequeno, `0` e um ponteiro final).

Resultado: 35 bancos, 1852 amostras nomeadas (~24 min de áudio). O mesmo nome
aparece em vários bancos (ex. `firedth.smp`), então a extração é feita por
banco: `sfx/<banco>/<NNN>_<nome>.wav`.

## `FMV/*.VB` - filmes

Container **SIFF/VBV1**:

```
"SIFF" u32 BE (tamanho - 8) "VBV1"
  "VBHD" u32 BE 32
      u16 versão, u16 largura, u16 altura, u16 x, u16 y, u16 quadros,
      u8 bits_áudio, u8 flags_áudio, u16 taxa, 16 bytes reservados
  "BODY" u32 BE n
      blocos...
```

Bloco: `u32 tamanho` (inclui os 6 bytes do preâmbulo) + `u16 flags` + partes:

| bit | parte |
|---|---|
| 0 (`0x01`) | campo u32 extra (desconhecido, varia por bloco) |
| 2 (`0x04`) | áudio: `u32 tamanho` + PCM 8-bit mono |
| 3 (`0x08`) | vídeo: `u32 tamanho` + dados |
| 4 (`0x10`) | paleta: `u32 tamanho` + dados |
| 5 (`0x20`) | duração `u16` (ms) |
| 7 (`0x80`) | marcador, sem payload |

O tamanho de cada parte inclui o próprio `u32`. Todos os 10 filmes têm
320x240, 22050 Hz, 8 bits; o número de blocos de vídeo bate com o campo
`quadros` do `VBHD` (229 a 1205).

- A trilha de áudio (PCM 8-bit mono) foi extraída para WAV
  (`fmv/*.wav`, ~6:06 no total).
- A paleta muda por blocos: `[u8 início][u8 nº de cores][RGB...]`, acumulada
  ao longo do filme.
- O vídeo também é decodificado (algoritmo do `vb.c` do FFmpeg): a imagem é
  feita de blocos 4x4 e, a cada 4 blocos, um byte de tipos traz 2 bits por
  bloco (do mais significativo): 0 = copiar do quadro anterior,
  1 = bloco cru ou compensação de movimento, 2 = preencher, 3 = padrão
  (64 padrões). O vetor de movimento global (bit 0) desloca a origem da
  cópia.
- Validação: os 5084 quadros dos 10 filmes decodificam com o payload
  consumido exatamente; as folhas de contato (6 quadros por filme) ficam em
  `fmv/*_sheet.png`.

## `SFADEMO/TRAILER.SFA` - filme Interplay MVE

- Header de 26 bytes: `"Interplay MVE File\x1a\0"` + `1a 00 00 01 33 11`.
- Chunks: `u16 tamanho` + `u16 tipo` (tamanho não inclui os 4 bytes).
  Tipos: 0 init áudio, 1 áudio, 2 init vídeo, 3 vídeo, 4 shutdown, 5 fim.
- Opcodes: `u16 tamanho` + `u8 tipo` + `u8 versão` + payload (tamanho = só o
  payload).

Estatísticas do arquivo: 1205 chunks (1167 de vídeo), 9393 opcodes,
timer `8503 us x 8` = 68,0 ms por quadro (14,7 fps), modo de vídeo 640x480,
áudio 22050 Hz estéreo 16 bits comprimido (tabela de deltas documentada em
`multimedia.cx/interplay-mve.txt`), 1140 quadros de vídeo (~77,5 s) e 1167
quadros de áudio (~79,4 s).

É o filme "trailer" do demo DOS: 1140 quadros de vídeo decodificáveis (alguns
chunks só trocam paleta/áudio) em 640x480, com áudio comprimido.

## `SFADEMO/DATA.DAT`

83.782 bytes. Container binário próprio do demo; o diretório embutido cita
`COLOR.PAL` e `FONT0.FON` seguidos de dados de paleta/fonte, mas o layout
completo não está mapeado.

## `DOS/*.LVL` e `WIN95/*.LVL`

35 níveis em cada diretório, com os mesmos nomes, mas **nenhum arquivo é
idêntico** entre as versões DOS e Windows.

Os `.LVL` do DOS são o mesmo container `DATA` dos bancos de som, com um
diretório nomeado no fim (antes do marcador `RRLC`): `MAPD` (mapa), `MOBD`
(objetos móveis/entidades), `CPLC` (paleta), `BOXD` (em 33 dos 35) e `RECD`
(em 7). Os ponteiros usam o mesmo estilo do `SLV` (entradas com bit 30 como
flag). O `MOBD` é a base das entidades do jogo; o layout interno dos blocos
ainda não está decodificado.

## Ferramenta

```powershell
python tools/dos_audio.py --dos "C:\jogos\LV2iso" --out build\dos_audio
```

- `--dos`: instalação (default: `$LV2_DOS` ou `~/Downloads/LV2iso`).
- `--out`: diretório de saída (default `build/dos_audio`).
- `--no-copy`: não copia os WAV de fala.

Gera `index.json` (detalhes por arquivo), `report.md`, `music/*.wav`,
`speech/*.wav`, `sfx/<banco>/*.wav` e `fmv/*.wav`.

As músicas geradas em `music/*.wav` podem ser copiadas para o SD em
`sdmc:/switch/lost-vikings-2-nx/assets/music/` e o motor as toca em loop.
Os efeitos de `sfx/<banco>/*.wav` vão para `.../assets/sfx/<banco>/` e são
tocados com o mixer do motor.

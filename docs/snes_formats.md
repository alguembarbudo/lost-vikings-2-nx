# Formatos SNES - The Lost Vikings 2

Documentação do que `tools/lv2_assets.py` e `tools/snes_convert.py` leem na ROM
SNES (USA).

## ROM

- `Lost Vikings II, The (U) [!].smc`, 1 MiB, LoROM.
- MD5 esperado: `6808b453828d6a6f228e3225055df4c4` (`ROM_MD5` em `lv2_assets.py`).

## PAK de assets

Os assets ficam num "PAK": uma tabela de offsets de 32 bits no endereço LoROM
`0x8B8000` (offset `0x58000` na ROM).

- O primeiro u32 é `AssetCount * 4`.
- Cada offset é relativo à base do PAK; para ler da ROM usa-se o mapeamento
  LoROM: `((addr >> 16) & 0x7F) << 15 | (addr & 0x7FFF)`.
- São **341 assets**; o último tem 38 bytes.
- Os nomes vêm de `ASSET_NAMES` (341 entradas, 307 com nome; as demais são
  `unk`). A tabela foi adaptada do `rom_metadata.cpp` do AmiVikings2
  (MPL-2.0).

## Compressão

`decompress()` implementa o esquema RLE/LZ do jogo:

- Os 2 primeiros bytes (u16 LE) são o tamanho descomprimido.
- Em seguida vem uma sequência de grupos de 8 comandos, controlados por um
  byte de máscara (bit 0 = primeiro comando).
- Comando `1`: copia 1 byte literal e o grava no buffer circular de 4096 B.
- Comando `0`: lê 2 bytes: posição de 12 bits no buffer circular + nibble de
  tamanho; copia `nibble + 3` bytes a partir dessa posição (LZ77 com janela de
  4 KiB).

Dos 341 assets, 304 estão comprimidos.

## Paletas

São 63 assets de paleta. Cada paleta de 256 cores é montada a partir de
fragmentos:

- `palette_level_*`: 128 cores a partir do índice 0;
- `dunno_*`: 16 cores;
- slots 176/224/240: Erik/Baelog/Olaf;
- `palette_sprite_*`: 16 cores;
- `palette_hud`: no índice 0.

Prévia: `snes_to_rgb` converte 5 bits por canal para 8 bits com
`v * 255 // 31`. Para comparar exatamente com as sheets do jogo use
`v >> 3`.

## Níveis

47 definições (fases, salas de menu e cenas). Cada fase tem `defs` + `tiles`:

- tilemap de 16 bits por minitile: `attr = v >> 10`, `paleta = attr & 7`,
  flip horizontal = bit 4, flip vertical = bit 5;
- no tilemap 4bpp o atributo é ignorado (`v & 0x3FF` é o tile);
- as telas de menu (245/246) usam 8bpp e também ignoram o atributo.

## Gráficos e sprites

- 131 assets de gráfico (objetos, inimigos, NPCs, menus, animações) + folhas de
  contato.
- Frames dos personagens: erik 92, baelog 87, olaf 90, fang 82, scorch 74,
  special 28.
- As sheets de referência usam magenta `(255,0,255)` como transparente nas
  sheets de personagem e `(14,8,17)` como fundo nas de nível.

## Textos

478 entradas decodificadas da tabela de texto do jogo (475 não vazias); a
tabela termina em `0xEEEA`.

## Saída de `snes_convert.py`

```
build/snes_assets/
  decompressed/  341 .bin após RLE/LZ
  palettes/      63 paletas (.pal/.json/.png)
  sprites/       frames por personagem
  levels/        47 níveis (tilemap, tiles, paleta, prévia)
  gfx/           131 assets + folhas de contato
  text/          478 entradas de texto
```

Passos: `levels`, `gfx`, `sprites`, `text` (extração/descompressão/paletas
acontecem sempre antes).

## Exportação para o motor (LVM2)

O passo `levels` também grava `build/engine_assets/`, consumido por
`engine/`:

- `levels.txt`: manifesto TSV (`id`, `short`, `name`, `arquivo`, largura,
  altura);
- `levels/<id>_<short>.lvm2`: cabeçalho de 24 bytes (`'LVM2'`, largura,
  altura, `tile_px`, `map_w`, `map_h`, nº de tiles, nº de cores, `bg_w`,
  `bg_h`, `bpp`) seguido da paleta RGB, do tilemap de frente, do tilemap de
  fundo (se houver), dos tiles indexados (transparente = índice 0) e, no fim,
  a lista de objetos do nível: `u16 nº` + por objeto
  `i16 x, i16 y, i16 center_x, i16 center_y, u16 kind, u16 param1, u16 param2`.

O motor compõe a imagem a partir dos tilemaps (fundo primeiro, frente por
cima) e aplica flip só nos níveis 8bpp - o tilemap 4bpp ignora atributos. A
composição é validada contra o `preview.png`: os 47 níveis saem idênticos
pixel a pixel.

## Sprites do motor (LSP2)

O passo `sprites` também grava `build/engine_assets/sprites/<personagem>.lsp2`:

- `'LSP2'` + `u16 largura` + `u16 altura` + `u16 nº de quadros` + `u16 reservado`;
- quadros RGBA 32x32 em sequência (os mesmos de `snes_assets/sprites/`).

## Fonte do motor (LFT2)

A fonte (asset `font`, 80 glifos 8x8 2bpp) é exportada para
`build/engine_assets/font.lft2`: `'LFT2'` + `u16 largura` + `u16 altura` +
`u16 nº de glifos` + glifos RGBA em tira horizontal. O índice do glifo é o
código usado nos textos do jogo (codificação própria, sem minúsculas); a
tabela glifo→caractere vem do AmiVikings2 (MPL-2.0) e está embutida no motor.

- `texts.txt2`: `'TXT2'` + `u16 nº` + por texto
  `u16 índice, i16 caixa_w, i16 caixa_h, u16 tamanho, texto latin1`.

## Lista de objetos do nível

Cada nível tem uma lista de objetos terminada por `x = -1`. O registro tem
sete palavras little-endian:

`i16 x, i16 y, i16 center_x, i16 center_y, u16 kind, u16 param1, u16 param2`.

São 1718 objetos nos 47 níveis. **`center_x/center_y` não são largura/altura.**
A implementação independente AmiVikings2 nomeia os campos como
`wX/wY/wCenterX/wCenterY/uwEntityKind/uwParam1/uwParam2` e documenta exemplos
do nível STRT em [tech_info.md](https://github.com/Last-Minute-Creations/AmiVikings2/blob/main/doc/tech_info.md).

Os campos `center_x/center_y` são `i16` no cabeçalho de referência, não `u16`; o conversor preserva os bits do registro e o motor agora faz extensão de sinal ao ler esses dois campos.

Exemplos documentados:

- Erik: `kind=0`, `param1=2087`; Baelog: `kind=1`, `param1=2093`;
  Olaf: `kind=2`, `param1=2095`.
- Help/InfoBox: `kind=31`, `param1=36`, `param2=262`.
  O código de [entity_info_box.cpp](https://github.com/Last-Minute-Creations/AmiVikings2/blob/main/src/game/entity/entity_info_box.cpp)
  usa o segundo parâmetro como `uwDialogueId`; portanto, `param2` identifica
  uma cadeia de diálogo, não um índice direto de texto. `param1=36` é apenas
  um valor observado no registro STRT, não um discriminador universal.

**Ressalva de dados:** uma auditoria local posterior encontrou 565 candidatos
InfoBox; 136 têm `param2` sem correspondência exata em `TXT2`; isso não prova
que sejam flags, pois podem ser IDs de cadeia válidos.
Na referência AmiVikings2, a cadeia `0x106` aponta para Box1, cuja entrada
usa a mensagem 6; portanto o valor 262 não é o índice do texto "DOES NOT!".
Neste port, a correlação observada para o Help de STRT é
`dialogue 0x106 -> TXT2[31]`. O motor só usa esse crosswalk explícito;
outros IDs ficam não resolvidos até reconstruirmos a tabela de cadeias SNES.
Não há máscara nem regra geral de identidade confirmada.

A enumeração interna do AmiVikings2

**Nova correlação visual (análise dos assets pré-carregados):** determinados
valores de `kind` coocorrem consistentemente com famílias gráficas. É uma
evidência de que `kind` seleciona ou participa da seleção da aparência/
animação; ainda não prova que seja um índice direto de sprite.

| `kind` | Família gráfica associada |
|---:|---|
| 175 | `npc_witch` |
| 176 | `npc_mage` |
| 177, 194 | `npc_time_machine` |
| 178 | `npc_gypsy` |
| 179 | `npc_shaman` |
| 180 | `npc_connor` |
| 182 | `npc_kid` |
| 107 | `enemy_vine` |
| 115 | `enemy_fish` |
| 52 / 53 | `enemy_skeleton` / `enemy_vamp` |
| 69 | `enemy_wizard` |
| 86 / 87 | `enemy_pirate` |
| 117 / 120 | `enemy_robot` / `enemy_xeno` |
| 3 | `frames_fang` |

Modelo de trabalho: `kind` = provável chave visual/animação;
`param1` = provável classe/identificador de comportamento (por exemplo,
36 no Help/STRT e 2087/2093/2095 nos marcadores de spawn); `param2` =
parâmetro dessa classe. A tabela completa `param1 -> comportamento` ainda
precisa ser decifrada. O nome `uwEntityKind` usado pela referência AmiVikings2
e sua enumeração interna não devem ser confundidos com uma prova de índice
direto de sprite no formato bruto deste port.

 (`Erik=1`, `Baelog=2`, `Olaf=3`, `InfoBox=8`) não é o campo bruto `kind`: em STRT os valores são `0/1/2` para os vikings e `31` para Help. O projeto de referência instancia esses objetos manualmente e ainda não possui um despacho genérico da lista. Portanto, `kind -> comportamento` continua desconhecido.

Os valores `2091` (associado a Scorch), `2153` (Fang), `2088` (marcador
`enemy_poof`), `2096` (tela de senha), `2080/2081/2083` (continue/game over)
e `2071` (cutscene) continuam como correlações observadas com assets e telas
pré-carregados. São valores do campo `param1`, não classes globais confirmadas.
O mapa completo `kind -> comportamento` ainda está pendente.

## Colisão

Os bits altos do tilemap de frente são atributos de colisão
(`attr = v >> 10`). Os valores com significado conhecido:

- `0x01`: chão plano (superfície no topo do tile);
- `0x30`..`0x35`: rampas (tabela de altura por x, derivada do jogo original);
- `0`: vazio.

Outros valores aparecem nos mapas (ex. `0x10`, `0x03`, `0x20`, `0x0C`) e
ainda não têm semântica mapeada (água/perigo/escada?). O motor já implementa
chão, rampas, gravidade e pulo; teto e os demais atributos ficam pendentes.

## Validação

A conversão foi conferida visualmente contra 45 sheets ripadas do jogo
(níveis, objetos, inimigos, NPCs, animações, HUD). As paletas de NPC foram
corrigidas por comparação com as sheets; as paletas de alguns objetos (água das
fases w1/w4/w5 e "burning rope") ainda são provisórias - ver `status.md`.

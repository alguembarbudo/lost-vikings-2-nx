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
  `i16 x, i16 y, u16 w, u16 h, u16 f5, u16 f6, u16 f7`.

O motor compõe a imagem a partir dos tilemaps (fundo primeiro, frente por
cima) e aplica flip só nos níveis 8bpp - o tilemap 4bpp ignora atributos. A
composição é validada contra o `preview.png`: os 47 níveis saem idênticos
pixel a pixel.

### Limites aceitos pelo runtime LVM2

Antes de compor a imagem, o parser C valida o arquivo completo:

- `bpp` deve ser 4 ou 8 e o byte reservado deve ser zero;
- as dimensões precisam corresponder a `map_w * tile_px` e
  `map_h * tile_px`;
- a área em pixels não pode exceder `INT_MAX`, pois os offsets e limites dos
  loops do renderer ainda usam `int` assinado;
- os tamanhos dos buffers RGBA32 e dos atributos precisam caber em `size_t`;
- cada pixel de tile não transparente deve referenciar uma entrada existente da paleta;
- a seção final de objetos é obrigatória, tem `u16` de contagem, no máximo 512
  entradas de 14 bytes, e não pode ter truncamento nem bytes sobrando.

Mesmo um nível sem objetos termina com a contagem `u16` igual a zero. Um arquivo
que viola esses contratos é rejeitado antes de alocar os buffers do renderer.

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

Cada nível tem uma lista de objetos terminada por `x = -1`: `x, y, w, h` e
mais 3 campos `u16` ainda não mapeados. São 1718 objetos nos 47 níveis, com
tamanhos de 8x8 a 256x128 (alguns são regiões/portas, outros sprites).

Mapeamento parcial (cruzando o 3º campo, `f6`, com os gráficos que cada nível
pré-carrega e com as posições nas telas de menu):

- `f5` = índice na tabela de textos do jogo (478 entradas) para os objetos
  conversáveis; os 565 InfoBox (`f6 = 36`) têm todos caixa de texto válida e
  1639 objetos não-spawn resolvem para um texto. Exceção: nos spawns
  (`f6` = 2087/2093/2095) `f5` é o slot do viking (0..2);
- `2087`/`2093`/`2095` = os três pontos de spawn dos vikings (aparecem em
  22-27 níveis, normalmente em `y` negativo);
- `2091` = Scorch e `2153` = Fang (100% dos níveis com esses objetos
  pré-carregam os frames correspondentes);
- `2088` = marcador ligado a `enemy_poof` (97%);
- `2096` = tela de senha (`logo_lv2`, `cursor_password`);
- `2080`/`2081`/`2083` = continue/game over;
- `2159` e `2095` na tela de continue = os 8 slots de personagem, com `f7`
  valendo 0..3 (índice do slot);
- `2071` = cutscene (`cutscene_fist`).

Os valores altos (ex. `0x0827`) sugerem que `f6` é um id de tipo de entidade
do jogo (47 tipos distintos), `f5` varia por instância (animação/estado?) e
`f7` é um subíndice/flags. Falta a tabela de comportamento para
desenhar/instanciar cada tipo.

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

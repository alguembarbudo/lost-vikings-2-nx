# Catálogo visual SNES

Levantamento reproduzível dos assets visuais já extraídos da versão SNES do
Lost Vikings 2. Nenhum asset do jogo é copiado para o repositório: só
metadados, contagens e hashes.

- Ferramenta: `tools/visual_catalog.py`
- Manifesto legível por máquina: `docs/manifests/snes_visual_manifest.json`
- Fonte local: saída de `tools/snes_convert.py` (`build/snes_assets`) e os
  assets do motor (`build/engine_assets` ou `sdmc:/switch/lost-vikings-2-nx/assets`)

## Números (reproduzíveis)

| Categoria | Itens | Observação |
| --- | ---: | --- |
| Assets descomprimidos da ROM | 341 | `decompressed/` |
| Gráficos convertidos | 131 | 772 frames de prévia no total |
| Níveis | 47 | todos com `preview.png` validado por cor exata |
| Frames de personagem | 453 | erik, baelog, olaf, fang, scorch, special |
| Paletas | 63 | `.pal`, `.json` e `.png` por palette |
| Textos | 478 | metadados + hash; conteúdo não é versionado |
| HUD (fonte) | 21 assets | borda, cursor, 17 retratos, hpbar, itens |
| HUD no motor | 4 partes | borda, retratos, itens, cursor |

Entradas do manifesto: **1268** (extraído, convertido, validado ou pronto
para o motor).

## Matriz de cobertura

| Família | Extraído | Convertido | Validado | No motor |
| --- | :---: | :---: | :---: | :---: |
| Níveis | sim | sim | sim (47/47) | sim (47 `LVM2`) |
| Gráficos/objetos | sim | sim (131) | parcial | parcial |
| Frames de personagem | sim | sim (453) | sim (contra sheets) | 5 conjuntos `LSP2` |
| Paletas | sim | sim (63) | parcial | por asset |
| Textos | sim (478) | sim | não | sim (`TXT2`) |
| HUD | sim | sim | parcial | 4 de 5 partes |
| Fonte | sim | sim | não | sim (80 glifos) |

"Validado" significa comparação documentada contra a referência visual, não
apenas conversão de formato.

## Lacunas priorizadas

1. **`hud_hpbar` não exportado.** O asset 022 existe (6 tiles = 48x8), mas o
   motor ainda desenha o HP com retângulos vermelhos (PROTOTIPO no código).
2. **Conjunto `special` sem `LSP2`.** São 6 conjuntos de frames convertidos e
   apenas 5 sprites no motor.
3. **UI do motor é mínima.** Só logo e cursor; telas de menu, senha,
   continue/game over e cutscenes não são exportadas como UI.
4. **Manifesto de entidades em formato antigo.** O `entities.txt` atual tem 6
   campos (`kind file w h role confidence`, 126 entradas) e
   `tools/validate_entity_manifest.py` espera 5, então a validação falha. Dos
   47 tipos de objeto usados nos níveis (1718 objetos, campo `f6`), 28 não têm
   sprite/papel no manifesto; 14 deles já foram identificados como especiais
   (spawns de viking, InfoBox, opções YES/NO, senha, continue/game over).
5. **Cobertura do alfabeto de glifos testada estaticamente.** O teste
   `tests/test_snes_glyph_coverage.py` compara o conjunto aceito por
   `tools/snes_convert.py` com a tabela `GLYPH_TO_CHAR` real do runtime:
   todos os 49 caracteres permitidos estão mapeados nos 80 glifos. A CI não
   lê a ROM nem os textos extraídos; a extração local continua rejeitando bytes
   fora do conjunto permitido.
6. **Papéis das paletas.** 63 paletas convertidas, mas só parte tem papel
   nomeado (sprite de cada personagem, HUD, água etc.).
7. **Layout do HUD é inferido.** Retrato 32x24 e item 16x16 batem com os
   assets; as coordenadas vêm do frame SNES e do `hud.cpp` do AmiVikings2
   (ver `docs/abilities.md` e o PR do HUD).

## Cenas golden

Referências fixas para comparação pixel a pixel futura (SHA-1 truncado em 12
hex; os arquivos são gerados localmente):

| Cena | ID | Formato | Dimensões | sha1(12) |
| --- | --- | --- | --- | --- |
| Fase inicial (w1_a0_strt) | `snes.level.028` | PNG indexado | 512x224 | `2b12e6627c52` |
| Tela de menu | `snes.level.245` | PNG indexado | 256x240 | `547dbdfc2b2b` |
| Folha do Erik | `snes.sprite.erik.sheet` | PNG indexado | 960x960 | `1e187be2df23` |
| Borda do HUD | `engine.hud.hud_border` | RGBA8888 | 256x48 | `d3df6e8b6f72` |
| Retratos | `engine.hud.hud_portraits` | RGBA8888 | 32x408 | `e45f2cb0a367` |
| Itens | `engine.hud.hud_items` | RGBA8888 | 96x96 | `c9e4b7dab669` |
| Fonte | `engine.font` | LFT2 | 640x8 | `7874495b6571` |
| Textos | `engine.texts` | TXT2 | - | `a410520878f5` |
| Entidades | `engine.entities` | manifesto | - | `e67ed85a3f7c` |

## Como reproduzir

```powershell
# extracao SNES (ver README para a ROM)
python tools/snes_convert.py --rom "<ROM SNES>" --out build/snes_assets

# catalogo (manifesto + resumo)
python tools/visual_catalog.py snes `
    --snes build/snes_assets --engine build/engine_assets `
    --json build/catalog_snes.json --md build/catalog_snes.md
```

O manifesto versionado é o JSON gerado com a árvore de assets do motor
completa; ele não contém pixels nem textos do jogo, apenas IDs, dimensões,
status e hashes.

## Confiança

- Contagens e dimensões: **alta** (lidas dos arquivos e cabeçalhos).
- Correspondência frame/animação: **média** (nomes de sprite; sem tabela de
  animação por ação).
- Papel de cada kind de entidade: **baixa** onde não há sprite; **alta** para
  os especiais já identificados na engenharia reversa.
- Layout do HUD: **inferido** a partir de frame dump + AmiVikings2.

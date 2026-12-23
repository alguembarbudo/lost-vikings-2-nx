# Inventário visual DOS

Auditoria da instalação DOS do Lost Vikings 2 para descobrir o que existe de
fato como recurso visual e se há geometria 3D real. Nenhum arquivo do jogo é
copiado para o repositório.

- Ferramenta: `tools/dos_visual_catalog.py`
- Catálogo gerado: `build/catalog_dos.json` (local; metadados e hashes)
- Correspondência SNES↔DOS: `docs/manifests/snes_dos_correspondence.json`
  (IDs SNES do catálogo do PR #22)
- Formato/áudio DOS: `docs/dos_audio.md`

## O que foi inspecionado

A instalação completa (DOS + WIN95 + FMV + MUSIC + SOUND + SPEECH + SFADEMO +
DirectX) e a extração de mídia existente (`build/dos_audio`).

| Categoria | Arquivos | Tamanho |
| --- | ---: | ---: |
| `.WAV` (falas/SFX/áudio de FMV) | 740 | 99,5 MB |
| `.LVL` (35 DOS + 35 WIN95) | 70 | 140,5 MB |
| `.SLV` (bancos de SFX) | 35 | 30,5 MB |
| `.SON` (música) | 15 | 41,5 MB |
| `.VB` (FMV) | 10 | 70,0 MB |
| `.SFA` (trailer MVE) | 1 | 18,9 MB |
| `.EXE` | 16 | 3,5 MB |
| DLL/VXD/DRV/386 | 647 | 33,9 MB |
| Dados/config (`.DAT`, `.INI`, `.INF`, `.TXT`, ...) | ~100 | ~2 MB |

## FMV (vídeo pré-renderizado)

Os 10 filmes `.VB` são SIFF/VBV1, todos 320x240, áudio 22050 Hz:

| Filme | Quadros |
| --- | ---: |
| `INTRO.VB` | 1205 |
| `INTRO_A.VB` | 1117 |
| `END.VB` | 726 |
| `IPLOGO.VB` | 601 |
| `JUNG.VB` | 370 |
| `DOOM.VB` | 256 |
| `FANT.VB` | 256 |
| `BEAM.VB` | 229 |
| `TRAN.VB` | 224 |
| `INTRO_B.VB` | 100 |
| **Total** | **5084** |

O `TRAILER.SFA` é Interplay MVE 640x480 com 1140 quadros de vídeo
(documentado em `docs/dos_audio.md`). Tudo isso é imagem pré-renderizada,
não geometria em tempo real.

## Níveis

- 70 `.LVL` (35 em `DOS/` e 35 em `WIN95/`), mesmos nomes e **0 arquivos
  idênticos** entre as versões (verificado por hash).
- Blocos presentes: `MAPD` 70, `MOBD` 70, `CPLC` 70, `BOXD` 66, `RECD` 14.
- `MAPD` = mapa, `MOBD` = objetos móveis/entidades, `CPLC` = paleta. O layout
  interno desses blocos ainda não está decodificado.

## A questão "3D"

**Conclusão: nenhuma geometria 3D real identificada.** Base:

- Nenhum arquivo com extensão de malha (3DS, MAX, LWO, OBJ, MD2, GLTF...).
- Nenhum magic de container 3D em 222 arquivos de dados inspecionados.
- Todo o conteúdo visual DOS disponível é: vídeo FMV pré-renderizado
  (`.VB`/`.SFA`), dados 2D em container `DATA` (`MAPD`/`MOBD`/`CPLC`) e
  áudio (`.WAV`/`.SON`/`.SLV`).
- A pesquisa pública descreve as versões PC/DOS como arte 3D
  pré-renderizada, o que é consistente com o material local.

**Ressalva honesta:** o interior do `MOBD` não foi decodificado; então não é
possível *provar* que não existam frames pré-renderizados de modelos 3D lá
dentro. O que não existe é malha/estrutura geométrica identificável. Se a
decodificação do `MOBD` revelar geometria, esta conclusão muda.

## Correspondência SNES↔DOS

| Família | SNES | DOS | Confiança |
| --- | --- | --- | --- |
| Níveis | 47 `LVM2` | 70 `.LVL` | baixa (sem mapa 1:1) |
| Personagens | 6 conjuntos de sprites | `MOBD` + FMV | baixa |
| HUD | `hud_border/items/portraits` | não decodificado | nenhuma |
| Cutscenes | 10 níveis de cutscene | 10 `.VB` + `.SFA` | baixa (cena a cena não verificado) |
| Menus | `menu`/`menu_alt` | `DATA.DAT`/EXEs | baixa |
| Áudio | SPC não extraído | WAV/SON/SLV | alta (só DOS) |

Nenhum par foi validado quadro a quadro.

## Candidatos ao perfil Hybrid

**Prontos para ativar: nenhum.**

Condicionais (exigem decodificação + mapeamento verificado):

- FMV/cutscenes DOS como opção de apresentação no lugar das cutscenes SNES.
- Retratos/objetos pré-renderizados do `MOBD`, se a decodificação extrair
  sprites com correspondência SNES.
- HUD DOS, se for decodificado e comparado com o HUD SNES.

Não permitido hoje:

- Alegar ou habilitar "3D em tempo real": não há malhas.
- Substituir assets SNES por DOS automaticamente sem mapeamento explícito.

## O que falta para integração segura

1. Decodificar `MOBD`, `CPLC` e `MAPD` dos `.LVL`.
2. Extrair sprites/cenários DOS e comparar com os equivalentes SNES.
3. Estabelecer mapeamento cena a cena (não só por categoria).
4. Só então expor toggles no perfil Hybrid, desligados por padrão.

## Como reproduzir

```powershell
python tools/dos_visual_catalog.py `
    --dos "<instalação DOS>" --extract build/dos_audio `
    --json build/catalog_dos.json --md build/catalog_dos.md
```

## Confiança

- Contagens, tamanhos e cabeçalhos (VB, LVL): **alta** (lidos dos arquivos).
- Ausência de malhas 3D na instalação: **alta**.
- Ausência de 3D dentro do `MOBD`: **média** (bloco não decodificado).
- Correspondência SNES↔DOS: **baixa a nenhuma** (marcada por par).

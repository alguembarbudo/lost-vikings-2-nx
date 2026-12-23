# The Lost Vikings 2 - port para Nintendo Switch

Ferramentas e documentação do port de **The Lost Vikings 2** (Interplay / Beam
Software) para o **Nintendo Switch**, com motor próprio em **SDL2 + libnx**.

A versão **SNES** é a fonte visual e a base do jogo; a versão **DOS** complementa
a mídia (música, voz, efeitos sonoros e FMVs). Este repositório guarda o
pipeline de extração/validação e a documentação dos formatos - **nenhum asset
do jogo é commitado**.

## Estrutura

```
tools/
  lv2_assets.py     acesso à ROM SNES: TOC, nomes, descompressão RLE/LZ
  snes_convert.py   extrator/conversor SNES (níveis, gráficos, sprites, textos)
  dos_audio.py      validação/extração da mídia DOS (música, voz, SFX, FMV, MVE)
  validate_engine_assets.py validação dos contratos binários do motor
  validate_entity_manifest.py cruza kinds das fases com sprites exportados
  content_smoke.py smoke test host-side do pacote de conteúdo
  check_reproducible_assets.py compara duas conversões completas da mesma ROM
engine/
  Makefile          build com devkitA64/libnx
  source/main.c     esqueleto SDL2 + libnx
docs/
  snes_formats.md   formatos da versão SNES
  dos_audio.md      formatos de áudio/vídeo da versão DOS
  related_projects.md referências de engenharia e decisões do roadmap
  status.md         o que já está feito e o que falta
```

## Requisitos

- Python 3.10+ (testado com 3.13).
- `snes_convert.py` usa **Pillow** para gerar as prévias PNG.
- `dos_audio.py` usa só a biblioteca padrão.

Instale as dependências das ferramentas com:

```powershell
python -m pip install -r requirements.txt
```

## Uso

```powershell
# SNES: extrai e converte tudo a partir da ROM (saída em build/snes_assets)
python tools/snes_convert.py --rom "Lost Vikings II, The (U) [!].smc"

# ou só alguns passos
python tools/snes_convert.py --rom "Lost Vikings II, The (U) [!].smc" --steps levels gfx

# DOS: valida e extrai a mídia (saída em build/dos_audio)
python tools/dos_audio.py --dos "C:\jogos\LV2iso"
```

O diretório da instalação DOS também pode vir da variável `LV2_DOS`; sem `--dos`
o script procura em `~/Downloads/LV2iso`.

## Saídas

- `build/snes_assets/` - níveis, gráficos, sprites, paletas e textos
  convertidos da ROM SNES (+ folhas de contato para inspeção visual).
- `build/dos_audio/` - trilhas de música em WAV, falas, efeitos nomeados por
  banco, áudio dos FMVs, `index.json` e `report.md`.

## Motor

`engine/` é o esqueleto do port em C, usando **SDL2 + libnx**: abre numa
**tela inicial** (arte dos cinco personagens do nível de menu, título e
"PRESS START"), e ao entrar no jogo carrega os níveis SNES exportados
(`LVM2`: tiles + tilemaps de frente/fundo) do SD card, compõe a imagem,
desenha os três vikings (`LSP2`) nos pontos de spawn do jogo com física de
plataforma, escreve o nome do nível com a fonte do jogo (`LFT2`) e toca em
loop as músicas DOS (`assets/music/*.wav`).

Controles: **setas/analógico/D-pad** movem o viking, **A** opera objetos e lê
as mensagens (InfoBox), **B** age (Erik pula, Baelog golpeia com a espada,
Olaf levanta o escudo), **X** usa o item selecionado, **Y** usa a habilidade
especial (Erik turbo, Baelog braço biônico, Olaf impulso de gás), **L/R** ou
**C** trocam de viking, **`-`/Back** abre o inventário, **`+`** (ou **R3**) abre
a pausa, **ZL/ZR** trocam de nível (ferramenta de dev), **TAB** alterna o zoom,
**`[`/`]`** trocam a música e **P** pausa a música. As habilidades seguem os
textos do jogo (ver `docs/abilities.md`).
Na abertura SNES, **A/Start** avança as telas e o menu principal. O FMV DOS não é iniciado automaticamente; o atalho **V** permanece apenas para teste explícito. Consulte [`docs/snes_opening_fidelity.md`](docs/snes_opening_fidelity.md) para o plano de fidelidade 1:1.

Os assets ficam no SD em `sdmc:/switch/lost-vikings-2-nx/assets/` e são
gerados por `python tools/snes_convert.py levels` (saída em
`build/engine_assets/`).

Para compilar é preciso o devkitPro com devkitA64, libnx e SDL2. No Windows:

```powershell
$env:DEVKITPRO = "C:/devkitPro"
$env:DEVKITA64 = "C:/devkitPro/devkitA64"
$env:PATH = "C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;C:\devkitPro\portlibs\switch\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
cd engine
make
```

O resultado é `engine/lost-vikings-2-nx.nro`, um homebrew para o Switch.

Para validar os formatos binários exportados sem ROM ou toolchain do Switch:

```powershell
python tools/validate_engine_assets.py --self-test
python tools/validate_engine_assets.py build/engine_assets
python tools/validate_entity_manifest.py build/engine_assets
python tools/content_smoke.py build/engine_assets
# gate de conteúdo: falha se algum kind da fase não tiver entrada no manifesto
python tools/validate_entity_manifest.py build/engine_assets --strict
# reexecuta a extração em temporários e compara os SHA-256 (requer ROM local)
python tools/check_reproducible_assets.py --rom "E:\Games\Blizzard Arcade Collection\assets\roms\SNES\LostVikings2.bin"
```

Os mesmos contratos e testes rodam automaticamente em `.github/workflows/ci.yml`.

Para copiar o NRO + assets para o SD do Eden (e poder abrir pelo menu em
`sdmc:/switch/lost-vikings-2-nx/lost-vikings-2-nx.nro`):

```powershell
powershell -ExecutionPolicy Bypass -File tools/deploy_eden.ps1
```

O script mantém o SD sincronizado com o último build (use `-SkipMedia` para
não recopiar músicas e SFX).

## Aviso legal

Este projeto não distribui ROM, CD, executáveis nem assets do jogo. Para usar
as ferramentas é preciso ter a ROM SNES e/ou a instalação DOS originais. Os
arquivos gerados são para uso pessoal em hardware próprio.

## Atribuição

Parte da tabela de nomes dos assets e a lógica de leitura da ROM foram
derivadas do projeto [AmiVikings2](https://github.com/Last-Minute-Creations/AmiVikings2)
(MPL-2.0). O arquivo `tools/lv2_assets.py` é distribuído sob a MPL-2.0 por isso;
os demais arquivos seguem o que o autor do port definir.


## Direção visual: SNES 1:1 com aprimoramentos opcionais

O padrão do projeto é **SNES Original**: arte, paletas, composição, HUD,
animações e comportamento da versão SNES. O Switch atualiza a execução
(renderização acelerada, resolução de saída, frame pacing, áudio e controles),
não a identidade do jogo.

Há três perfis planejados: **SNES Original** (padrão e referência fiel),
**SNES Enhanced** (mesma arte SNES com apresentação moderna) e **Hybrid 3D**
(base SNES com elementos 3D/DOS mapeados e opcionais). Física, colisões,
hitboxes e lógica permanecem independentes do perfil. Widescreen não pode
esticar a imagem; extras ficam desligados por padrão. Consulte
[`docs/visual_profiles.md`](docs/visual_profiles.md) para os contratos,
arquitetura, critérios de aceite e sequência de implementação.

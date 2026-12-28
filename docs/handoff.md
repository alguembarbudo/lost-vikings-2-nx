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
- Abertura DOS em VBV1 (pré-renderizada em 3D) reproduzida automaticamente
  após as telas de logo, com skip; decodificador C validado hash a hash contra
  Python. O NRO tem self-test de 31 checks, incluindo duração do áudio; falta
  validação visual no Eden do enquadramento e sincronismo da abertura.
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
  `[x i16, y i16, w, h, f5, f6, f7]`, terminada em `x = -1`.
- `kind` (antigo `f5`) identifica principalmente o asset visual; `param1`
  (antigo `f6`) seleciona a classe de comportamento; `param2` (antigo `f7`)
  é subtipo, flags ou payload.
- `x,y` são o centro do objeto, não o canto a partir do qual se deve somar
  meia largura/altura para calcular proximidade.
- Texto: `kind` 29/30 usa `param2` integral; `kind` 31 usa o byte baixo de
  `param2`; `kind` 21/24/36 não é interpretado como texto; spawns 2087/2093/
  2095 não são conversáveis.
- A rotina `80:D490..80:D530` confirma a remoção: limpa `[$150F,$1537)` em
  `$09D3` por bytes quando `$155F,Y != 0`, zera `$0DDF,Y`, marca `$1497,Y`
  como `FFFF`, compacta `$0368` e pode destruir o slot espacial via `$F329`.
- `$09D3` e `$0DDF` têm largura de acesso dependente do sítio (byte em `M=8`
  e word em `M=16`); não devem ser descritos como arrays uniformes sem essa
  qualificação.
- Tipos identificados: 2087/2093/2095 = spawns dos três vikings;
  2091 = Scorch; 2153 = Fang; 2096 = tela de senha; 2080/2081/2083 =
  continue/game over; 2089/2091/2153/2155/2157/2159 = opções YES/NO;
  2071 = cutscene; 36 = InfoBox (dica).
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


## Direção visual definida (dezembro/2026)

A decisão de produto é **SNES 1:1 como padrão**, atualizado para aproveitar
o hardware do Switch. Não é um remake que mistura versões por padrão.

- **SNES Original (default):** conteúdo, composição, paletas, sprites,
  animações, HUD e comportamento fiéis à referência SNES.
- **SNES Enhanced:** mesma identidade e mesmos assets SNES, com apresentação
  moderna opcional (saída de alta resolução, composição GPU, escala e
  widescreen real quando implementado).
- **Hybrid 3D:** SNES continua como base; elementos 3D/DOS são extras
  individuais e opcionais, habilitados somente após identificação dos
  recursos extraídos e de sua correspondência.
- Perfis não podem alterar física, colisões, hitboxes, scripts ou cadência da
  simulação. Nenhum asset DOS substitui SNES automaticamente.
- Instalação/reset de configurações deve sempre voltar a SNES Original.
- Meta de apresentação: 60 FPS estáveis, sem acelerar a lógica original;
  720p portátil e 1080p docked como metas de saída, com proporção preservada.

Contrato detalhado e plano em `docs/visual_profiles.md`. Próxima tarefa técnica:
inventariar as extrações SNES e DOS disponíveis localmente e montar um
catálogo comparativo de recursos gráficos antes de integrar qualquer 3D.


## Correção de terminologia: recursos DOS

Fontes públicas descrevem o visual PC/DOS como **3D pré-renderizado**. Isso não prova a existência de meshes distribuídas. Até a auditoria local demonstrar o contrário, tratar esses recursos como frames/sprites 2D opcionais. O perfil chamado Hybrid 3D não implica renderer 3D em runtime; geometria real só entra após identificação de arquivos de mesh, materiais e animação.


## Splashscreens SNES — revisão inicial (2026-12-28)

- O cartão de créditos usa o trio original Erik/Baelog/Olaf; Fang e Scorch
  permanecem parte da arte completa da tela de título, não são substituídos
  pelo trio nas telas de logo.
- A tela Interplay é mostrada como logo sem personagens sobrepostos. A gag
  dos três Vikings caindo sobre o logo Blizzard é reproduzida na tela
  `logo_blizzard`.
- O layout tenta ler os spawns `param1=2087/2093/2095` e os slots
  `kind=0/1/2` dos objetos do próprio nível. O fallback legado é mantido
  somente para pacotes sem esses três registros.
- A animação de entrada usa deslocamento vertical escalonado, pequeno bounce
  de pouso e um ciclo curto de oito quadros; o código deixa de percorrer os
  87–92 quadros de ações distintas como uma animação única.
- Host: runtime harness **27/27** com ASan/UBSan, incluindo mapa de slots,
  loop de quadros, queda e bounce.
- Build devkitA64/NRO: **success** [run #52259212163](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52259212163);
  artefato #18035086607. Permanecem pendentes no Eden o posicionamento real
  dos spawns e a comparação visual do ciclo de oito quadros com a sequência
  original. O efeito de estrelas após o pouso também aguarda identificação dos
  frames corretos; não é marcado como concluído.
- A arte de título já contém os cinco heróis no fundo SNES e não recebe sprites
  duplicados por cima.

- Smoke test manual no Eden (pendente): verificar se a intro do logo Blizzard
  mostra os três vikings no lugar certo, a queda não atravessa o logotipo,
  o ciclo não alterna para ataques/derrotas e a transição para o título mantém
  os cinco personagens da arte original sem sprites duplicados.

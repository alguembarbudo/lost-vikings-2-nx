# LV2 — Dev Log

> Registro vivo das mudanças técnicas e de produto relevantes do port de **The Lost Vikings 2 para Nintendo Switch**. Mantido no repositório do projeto; substituir o antigo fluxo de coordenação em `AGENTS_CHAT.md`.
>
> **Como ler:** cada item indica o que foi implementado/documentado, de onde veio a evidência e o estado da validação. PRs abertas/draft não significam que a mudança foi integrada à `main`. CI host não equivale a build devkitA64, NRO ou teste no Eden. Evidências locais reportadas pelo usuário/OpenCode são identificadas como reportadas, não como reproduzidas aqui.
>
> **A partir de 2026-12-24:** adicionar entradas datadas aqui para cada mudança significativa: comportamento/arquitetura, ferramentas, formato de asset, teste/CI, runtime, decisão de produto ou achado de RE. Registrar regressões e limitações junto do avanço. Não incluir ROM, assets proprietários, WAVs, dumps, executáveis, hashes identificadores de ROM ou caminhos locais pessoais.

## 2026-12-22 — Fundação do port e bring-up

### Build e ambiente Switch
- [PR #1](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/1) criou CI reproduzível com devkitPro/devkitA64, libnx e SDL2: valida ferramentas, scripts Python, compila ELF/NRO e verifica que o artefato não está vazio. Run registrado como sucesso; NRO foi baixado e inspecionado. O workflow publica artefato temporário, não ROM nem assets.
- [PR #11](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/11) documentou o plano de trazer SNESRecomp para Switch e a fronteira entre runtime SDL3 e frontend existente SDL2/libnx.
- [PR #12](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/12) definiu separação entre fonte pública do Switch, assets privados e runtime Windows SNESRecomp privado, com migração segura e restrições de CI.
- [PR #13](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/13) especificou o contrato de bootstrap do guest: localização de ROM, validação de identidade fail-closed, ordem de registro e lifecycle antes do primeiro frame. Vídeo/input/áudio são etapas separadas, não presumidas funcionais.

### Motor e RE
- [PR #4](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/4) registrou o primeiro motor C/SDL2/libnx: boot, logos, press-start/menu, overlay de pausa/inventário, mensagens bloqueantes, entidades (127 kinds), intro SNES/DOS opcional, decoder VB e ferramentas de deploy/extração. Isso é conteúdo do branch OpenCode reportado no PR; ainda não integrado à main.
- [PR #2](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/2) corrigiu semântica/nomeação do registro de objetos SNES e estabeleceu correlações provisórias de kind/param com vikings, sem alegar que kind seja um índice direto universal.
- [PR #3](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/3) iniciou um disassembler 65C816 LoROM conservador, com estado M/X, traversal de fluxo, referências diretas e tratamento explícito de transferências indiretas não resolvidas.
- [PRs #5–#8](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/8) endureceram o disassembler: estado E/M/X, barreiras de call/fallthrough, rejeição de WRAM como alias LoROM, semântica REP/SEP seletiva e correção cruzada de modos de endereçamento de opcodes.
- [PR #7](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/7) documentou a VM SNES reportada: dispatcher em $80:C966, tabela de 256 slots em $E06C, cursor de operandos, arrays/loader de entidades, opcode 168 e região compartilhada. Separou evidência, hipótese e lacunas; não declarou a VM recompilada/playable.
- [PRs #9–#10](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/10) criaram protocolo de triagem visual por evidência e ledger handler-a-handler para a VM, com confiança, contraexemplos e cautela com shared tails/mid-instruction entries.

### Evidência inicial reportada localmente
- O usuário/OpenCode reportaram boot/menu, 47 níveis, entidades/HP, pausa/inventário e self-test 51/0; runtime Windows SNESRecomp executando original; NRO ARM64 compilando/linkando e inicializando/renderizando no Eden; cerca de 43 FPS, guest ~90% e PPU ~5%; VM dispatch/tabela mapeados e opcode 24 associado à terminação resolvido.
- Esses números são resultados locais reportados, não medidos por este Dev Log. A fidelidade/playability completa e a semântica total da VM permanecem gates separados.

## 2026-12-23 — HUD, assets, perfis e apresentação

### HUD e habilidades
- [PR #15](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/15) adicionou exportação de HUD SNES (borda, retratos, itens, cursor e texto), layout 2×2 de inventário e opção de barra em cima/embaixo. Implementou habilidades por viking apoiadas por texto TXT2: Erik (pulo/turbo boots/turbo), Baelog (espada/braço biônico) e Olaf (escudo/planeio/encolher/impulso).
- A arte do HUD foi reconstruída a partir de tiles e frame de referência, com layout correlacionado ao código AmiVikings2 MPL-2.0; não se deve confundir isso com uma validação global de todos os assets.

### Direção visual SNES-first
- [PR #16](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/16) fixou a regra do produto: SNES 1:1 é o padrão; recursos DOS/3D são opt-in e não substituem nem misturam automaticamente a identidade SNES.
- Perfis definidos: **SNES Original** (assets/composição/paleta/HUD/anim SNES sem filtro), **SNES Enhanced** (mesma base SNES com apresentação moderna opcional) e **Hybrid 3D** (SNES base com elementos DOS mapeados e opt-in).
- Física, colisões, hitboxes e simulação devem ser independentes do renderer; widescreen não pode esticar pixels. Alvos declarados: 720p portátil / 1080p docked e 60 FPS estáveis, sem acelerar lógica.
- [PR #20](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/20) adicionou configuração pura C para perfis, defaults seguros/sanitização e viewport aspect-fit/integer-scale com testes host.
- [PR #21](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/21) conectou settings persistidos em `sdmc:/switch/lost-vikings-2-nx/video.cfg` ao overlay: perfil, scaling e reset. Não declarou rendering DOS/3D implementado.
- [PR #23](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/23) definiu câmera 8:7 original e widescreen 16:9 real, mantendo altura/span vertical e revelando mais mundo horizontalmente, sem stretch.
- [PR #25](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/25) clipa o passe do mundo (textura, entidades, sprites) ao viewport para não vazar sobre letterbox/pillarbox/HUD.
- [PR #26](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/26) criou captura determinística de cena e comparação BMP lado a lado/diff com métricas; captura Switch/Eden ainda era gate local.
- [PR #27](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/27) adicionou margens de câmera para preservar silhueta do viking nas bordas (10 px horizontal, 12 px topo), sem alterar posição lógica, física, colisão ou hitbox. PR reporta build devkitA64 ok e self-test 92/0.
- [PR #39](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/39) extraiu clamp da câmera para helper puro compartilhado runtime/host, preservando o span em mapas menores e centralizando níveis que cabem no viewport; CI host 6/6. Eden visual não validado por essa CI.

### Catálogos e inventário visual
- [PR #22](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/22) criou catálogo SNES reproduzível e manifesto só de metadados/hashes: extraído→convertido→validado→motor, cenas golden e lacunas. Contagens registradas: 341 assets descomprimidos, 131 gfx/772 frames de prévia, 47 níveis, 453 frames de personagem, 63 paletas, 478 textos; motor com 47 LVM2, 5 LSP2, 4 partes HUD, fonte, TXT2, 2 UI e 126 kinds. Nenhum pixel proprietário foi colocado no manifesto.
- [PR #24](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/24) catalogou mídia DOS e examinou 222 arquivos de dados; não identificou geometria 3D real. O visual DOS identificado era FMV pré-renderizado e dados 2D, com ressalvas; inventário mapeia correspondências SNES↔DOS por família/confiança, sem equivalência frame-a-frame comprovada.
- [PR #32](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/32) corrigiu tratamento de erros no catálogo DOS e adicionou testes sintéticos de headers/formatos; [PR #45](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/45) trouxe writer JSON com context manager e round-trip Unicode, incorporado ao escopo do #32 para evitar duplicação.
- [PR #33](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/33) endureceu leitura de PNG e headers SNES, cobrindo PNG truncado e headers LVM2/LSP2/LFT2/TXT2 em testes.
- [PR #34](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/34) corrigiu parser do manifesto de entidades para 5 campos legacy e 6 campos atuais com confiança high/low; CI host 5/5.
- [PRs #37–#38](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/38) endureceram caminhos em manifestos/catalogs contra traversal, drives/UNC/ADS, nomes Windows inválidos/reservados e symlink escape; testes sintéticos host/Python.

## 2026-12-24 — Fidelidade de abertura, runtime e contratos de assets

### Abertura e lifecycle de eventos
- [PR #28](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/28) foi uma etapa preliminar para remover FMV DOS do fluxo padrão; foi supersedida pela cadeia mais precisa, não integrar isoladamente.
- [PR #29](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/29) seleciona cutscenes SNES para Original, nomeia a ordem navio→prisão e evita textura nula; timeout de 5s é fallback de protótipo, não duração SNES comprovada.
- [PR #30](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/30) restaura helper `request_opening` removido, que era chamado em cinco lugares/self-test; CI host passou, mas o arquivo main.c precisa build devkit.
- [PR #43](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/43) e [PR #47](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/47) fixam a regra final: Original/Enhanced usam abertura SNES; Hybrid também usa SNES se DOS toggle off; FMV DOS só em Hybrid com `dos_visuals_enabled=true`. #47 CI host 6/6.
- [PR #57](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/57) renomeia o toggle para **ABERTURA DOS**, informa que exige reinício, documenta que só a abertura muda neste estágio e protege o self-test para não sobrescrever `video.cfg`; adiciona testes do mapeamento dos itens do menu. CI #51585638218 6/6. #31 fica supersedido como implementação separada.
- [PR #48](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/48) expõe o toggle no pause overlay, habilitado apenas em Hybrid; a auditoria posterior confirmou que o flag atualmente seleciona apenas a abertura, não os assets de gameplay.
- [PR #31](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/31) propôs proteção contra persistência durante self-test; a mesma proteção foi portada e ampliada no #57 para a cadeia atual do menu. #31 fica como referência supersedida; não integrar os dois sem reconciliar `main.c`.
- [PR #42](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/42) impede loop infinito de SDL_QUIT durante intro SNES ao reenfileirar evento e continuar drenando fila; CI host 6/6.
- [PR #44](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/44) preserva SDL_QUIT durante FMV DOS, diferenciando fechamento do app de skip da cena; CI host 6/6.

### Áudio SDL e telemetria
- [PR #35](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/35) corrige pico absoluto de amostras e contagem de callbacks não-zero; promove para int32 antes de negar INT16_MIN. Telemetria apenas, PCM/rate/channels/bridge inalterados.
- [PR #36](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/36) sincroniza contadores e mute do callback com SDL_LockAudioDevice, copia snapshot antes de logar e fecha audio device/joystick/textura no teardown. Host CI verde; Eden continua necessário.
- [PR #46](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/46) adiciona marcadores antes/depois de SDL_OpenAudioDevice, RtlSetAudioOutputRate e SDL_PauseAudioDevice; também zera telemetria na reentrada, remove log imediatamente apagado e inicializa estado de mute antes de liberar callback. Push e PR CI #51586852191/#51586863686 5/5; diagnóstico não prova áudio saudável por si só e runtime Switch ainda precisa devkitA64/Eden.

### Formatos e validação de loaders
- [PR #56](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/56) consolida a segurança do renderer LVM2: área de pixels limitada a `INT_MAX` por causa dos índices `int`, alocações checadas contra `size_t`, pixels não transparentes verificados contra a paleta, offsets do parser reutilizados no renderer e cálculos de tilemap em `size_t`. CI #51586158747 7/7, incluindo parser C nativo/limite 32-bit simulado, Python Linux/Windows e `main-syntax`. #55 está supersedido; não integrar ambos.
- [PR #49](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/49) endurece validator Python LVM2: bpp 4/8, reserved zero, dimensões/paleta, tabela de objetos exata, truncamento/trailing e máximo 512 objetos. CI host 5/5.
- [PR #50](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/50) adiciona parser C LVM2 puro, sem SDL, antes da alocação/renderização; nível inválido passa a ser rejeitado em vez de carregar silenciosamente sem objetos. Testes C host; CI 6/6.
- [PR #52](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/52) alinha o reader de kinds ao contrato LVM2: tabela completa, limite `INT_MAX` e índices de tile contra paleta. Push e PR CI #51586557170/#51586564162 5/5.
- [PR #53](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/53) valida LSP2/LFT2/TXT2 antes de consumir payload; também limita `height * frames` de LSP2 para caber no `int` da dimensão SDL. CI #51586317193 8/8, incluindo `engine-assets-host` e `main-syntax`.
- [PR #55](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/55) foi uma implementação paralela de limites de LVM2/paleta. A checagem de paleta foi portada para #56; #55 está marcado supersedida e não deve ser integrada junto com #56.
- [PR #51](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/51) corrige métrica de comparação widescreen: delta por canal RGB, não só luminância, para não ignorar diferenças saturadas pequenas. CI 6/6; métrica não substitui revisão visual.

### Higiene de documentação pública
- [PR #14](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/14) sanitiza `docs/handoff.md` com placeholders e UTF-8 corrigido; remove caminhos locais e hashes identificadores de ROM do texto corrente.
- [PR #54](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/54) remove exemplos absolutos de instalação DOS/DevkitPro em README, docs de áudio e docstring, mantendo fallback genérico relocável.
- Essas alterações ainda são PRs abertas: a `main` não foi atualizada por elas. Substituir arquivo não apaga commits anteriores do histórico Git; qualquer limpeza de histórico é operação distinta e coordenada.

## 2026-12-24 — Builds NRO devkitA64 nas cadeias LVM2 e SNES-first

- [PR #59](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/59), empilhada sobre #56/#50, porta o workflow devkitA64/libnx/SDL2 para a cadeia LVM2. O build #51587632003 gerou NRO de 6,6 MB; depois de corrigir três warnings em `main.c`, o rebuild #51587867534 gerou outro NRO de 6,6 MB, passou no `readelf` e terminou com **zero warnings**. Artefato [NRO LVM2](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/51587867534/artifacts/17768966682). A suíte host #51587867667 passou 7/7.
- [PR #60](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/60), empilhada sobre #57 e cadeia #29/#30/#47/#48, faz o mesmo build para a abertura SNES-first e toggle Hybrid. O primeiro build #51588002053 passou com três warnings antigos; após portar a mesma limpeza de caminho/variáveis, rebuild #51588173166 gerou NRO de 6,6 MB, ELF validado e **zero warnings**. Artefato [NRO SNES-first/Hybrid](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/51588173166/artifacts/17769176411). A suíte host #51588173176 passou 6/6.
- A limpeza usa `SDL_strlcpy`/`SDL_strlcat` e verifica o comprimento retornado antes de abrir um asset; isso torna explícito o tratamento de caminho que antes dependia de um limite manual não reconhecido pelo GCC. Também remove duas variáveis locais sem uso.
- Esses resultados comprovam **build/link ARM64 real com devkitA64 + libnx + SDL2** e publicação do NRO. Não comprovam boot, controles, cutscene, áudio ou gameplay no Eden/Switch real; essa rodada ainda depende de execução no alvo.
- #59 e #60 são PRs de build/integração empilhadas em cadeias diferentes; ambas continuam draft. Nenhuma foi integrada à main.

## 2026-12-24 — Engine própria LV2: duas versões buildadas executam no Eden

- O usuário reportou que **as duas versões buildadas da engine própria de Lost Vikings 2 NX executaram no Eden**. Este marco pertence ao motor C/SDL2/libnx do projeto LV2, com seus loaders, níveis, entidades e lógica própria; não à versão SNESRecomp.
- Evidência: teste local reportado pelo usuário; não reproduzido por este assistente. Execução no Eden é um primeiro gate, não valida por si só gameplay completo, fidelidade nem Switch físico.
- **Separação explícita de projetos:** slow motion e widescreen ausente foram sintomas relatados pelo usuário na versão SNESRecomp. Não atribuí-los à engine própria LV2 nem tratá-los como bugs desta engine sem evidência independente.

## Estado de validação no fim de 2026-12-24

- PRs registradas aqui estão abertas/draft salvo indicação explícita; não assumir merge.
- CI host verde nos heads consultados: #14, #46 (5/5), #52 (5/5), #53 (8/8), #56 (7/7) e #57 (6/6); há outros PRs com seus próprios runs aprovados. Ver cada PR/workflow para o head exato.
- Heads atuais auditados: #46 5/5, #52 5/5, #53 8/8, #56 7/7, #57 6/6, #59 NRO build success + tools 7/7 e #60 NRO build success + tools 6/6; push e pull_request verdes nos heads consultados. #55 e #31 permanecem abertos como referências supersedidas, sem merge.
- devkitA64/NRO/Eden seguem sem validação nesta rodada. A simulação de teto `size_t` 32-bit no #56 é apenas teste de portabilidade; o Switch devkitA64 é AArch64/LP64. O limite relevante do renderer no alvo é o índice `int` assinado, não um `size_t` de 32 bits.
- **CI host ≠ build devkitA64 ≠ NRO no Eden ≠ fidelidade de gameplay.** Manter esses níveis de evidência separados.
- Capturas BMP/framedump, ROM, assets SNES/DOS, WAV, binários e análise bruta permanecem locais/privados; o repo público contém código, testes, documentação e manifestos de metadados permitidos.
- Widescreen ainda precisa da validação visual Eden em cena jogável com scroll real; a captura do attract demo não prova expansão de câmera.
- SNESRecomp Windows runtime permanece privado enquanto sua licença PolyForm Noncommercial exigir; identidade/ROM config fail-closed e assets privados não entram em CI público.
- A regra de produto continua SNES-first e fiel: Original/Enhanced não podem receber conteúdo DOS automaticamente; Hybrid DOS é opt-in.

## Template para novas entradas

### YYYY-MM-DD — Título curto
- **Mudança:** o que foi implementado ou alterado.
- **Motivo:** problema/decisão que levou à mudança.
- **Evidência:** commit/PR/teste/captura; dizer se foi CI host, build devkitA64, NRO/Eden ou resultado local reportado.
- **Estado:** integrado, PR aberto, draft, supersedido ou investigação.
- **Limites/regressões:** o que ainda não foi provado ou precisa de teste.

## 2026-12-24 — Correção de overflow nas distâncias de entidades

- A revisão estática das duas linhas de runtime encontrou duas contas em `int`: a distância usada para selecionar o objeto interativo mais próximo e a deduplicação de sprites (`dx * dx + dy * dy`). Como as coordenadas dos objetos podem vir de campos de 16 bits, diferenças de até 65535 podem transbordar ao serem elevadas ao quadrado; o contrato de tamanho do LVM2 não impede esse caso.
- A correção cria `lv_physics_distance_squared()`: promove as diferenças para `int64_t`, calcula magnitudes sem negar `INT_MIN` em `int` e retorna a soma em `uint64_t`. Os dois pontos de runtime usam o helper; a ordenação do objeto mais próximo e os limiares originais são preservados.
- Testes host adicionais cobrem distâncias triviais, coordenadas 65535 e os extremos `INT_MIN`/`INT_MIN`.
- Na mesma revisão, `movie_audio_start()` passou a rejeitar `len > INT_MAX` antes de atribuir a `SDL_AudioCVT.len`; se `SDL_ConvertAudio()` falhar ou produzir `len_cvt` negativo, o buffer temporário é liberado e o estado publicado permanece intocado. `LevelInfo` agora usa inicialização completa `{0}`.
- [PR #62](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/62) aplica a correção à cadeia LVM2, empilhada sobre #59. [PR #63](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/63) aplica o mesmo fix à cadeia da abertura SNES-first/Hybrid, empilhada sobre #60. Ambas estão draft e independentes.
- Nos heads finais, `build_level_texture()` também aborta o carregamento se `SDL_CreateTexture()` falhar ou `SDL_UpdateTexture()` retornar erro. O loader registra o erro, destrói/libera os recursos temporários e retorna antes de preencher dimensões, atributos e objetos em `LevelInfo`, evitando estado parcialmente carregado sem textura válida.
- Validação final dos heads `e454ce47` (LVM2) e `3a3bd7ec` (Hybrid): builds devkitA64/NRO #121 e #122 passaram; ambos geraram NRO não vazio de 6,6 MB e o ELF passou por `readelf`, sem warnings do compilador. LVM2 Tools and format checks passou 7/7 no push (#494) e 7/7 no pull_request (#495), incluindo `physics-host`, `lvm2-host`, `main-syntax` e Python 3.10/3.13 em Linux/Windows; `main-syntax` sem warnings do compilador. Hybrid Tools and format checks passou 6/6 no push (#496) e 6/6 no pull_request (#497), incluindo `physics-host`, `presentation-host` e Python 3.10/3.13 em Linux/Windows.
- Auditoria de dependências: a PR #53 (`gpt6/strict-engine-asset-loaders`) é irmã da #56, ambas baseadas no head da #50; ela não está na ancestralidade de #59/#62 nem da cadeia #60/#63. Os dois heads de build não incluem `engine_asset_format.c/.h` nem chamadas `lv2_engine_validate_lsp2/lft2/txt2`. Portanto, os NROs desta rodada ainda não incorporam esses validadores completos; #53 segue como integração pendente e deve ser combinada com as cadeias de build em uma revisão própria, sem afirmar que a validação já foi integrada.
- PRs #62/#63 continuam draft, sem merge e `mergeable=true`; o NRO atualizado ainda exige execução local no Eden/Switch. Esta alteração não modifica a engine SNESRecomp.


## 2026-12-25 — Execução do NRO de validação no Eden (gameplay)

- **Evidência local reportada pelo usuário:** captura do Eden v0.2.1 (Clang 22.1.4, Intel) com `opening-validation.nro` carregado e uma cena jogável de The Lost Vikings 2 em execução.
- A captura mostra cenário, vikings, inimigos e HUD renderizados; a barra de status do Eden informa Game: 60 FPS e Frame: 16.67 ms.
- **Marco confirmado:** o NRO inicia e apresenta gameplay no Eden, além do build/CI anterior. Este registro é baseado na imagem enviada pelo usuário; não foi reproduzido independentemente nesta sessão.
- **Limites:** uma captura isolada não comprova fidelidade completa de colisões, progressão, interação, áudio, estabilidade prolongada ou comportamento em hardware Switch. Não atribuir à engine LV2 sintomas relatados separadamente na versão SNESRecomp.
- **Estado:** validação visual em emulador confirmada pela captura; ampliar teste com movimento, interação, troca de personagem, morte/reset e progressão de fase.


## 2026-12-25 — Hybrid: intro disparava antes de Press Start

- **Bug reportado pelo usuário no Eden:** algumas cenas da intro que deveriam ocorrer depois de `NEW GAME` eram exibidas antes de `PRESS START`, na linha SNES-first/Hybrid (PR #63). Não atribuir este comportamento à linha LVM2 ou à engine SNESRecomp.
- **Causa identificada no código:** `request_opening()` era chamado nas três transições automáticas/botão/joystick que levam de logos a `STATE_TITLE`; a função escolhe FMV DOS ou cutscene SNES conforme o perfil e portanto disparava o conteúdo de abertura ao entrar na tela de título.
- **Correção aplicada no head `3d7b55cd`:** removidas as chamadas durante a entrada no título. A abertura é solicitada nos dois handlers de seleção `NEW GAME` (teclado e joystick), mantendo os atalhos V/S de debug na tela de título. Fluxo esperado agora: logos → Press Start → menu → New Game → abertura escolhida pelo perfil → gameplay.
- **Validação CI concluída no head exato** `3d7b55cd9f991a42f8697a31a9186a33a46daa98`: o workflow `Tools and format checks` passou 6/6 no evento `pull_request` (run [#503](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/51788480096)) e 6/6 no evento `push` (run [#502](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/51788474054)). O workflow `Nintendo Switch build`, job `Build NRO (devkitA64 + libnx + SDL2)`, também concluiu com sucesso (run [#123](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/51788474087)) e publicou o artefato `lost-vikings-2-nro-hybrid-opening-validation` (artefato #17849940685, expira em 2027-01-08).
- **Pendência de validação em runtime:** executar esse NRO no Eden e confirmar a sequência logos → Press Start → menu → New Game → abertura → gameplay; CI/build aprovados não comprovam por si só o comportamento visual corrigido. PR #63 permanece aberta, draft e sem merge.


## 2026-12-25 — Protótipo visual Hybrid Widescreen: navio, parallax e flutuação

- A partir da imagem de referência widescreen fornecida na conversa, foi montado um protótipo de cena 16:9 para a abertura Hybrid. O navio inteiro foi recortado em uma camada RGBA independente, incluindo casco, proa, popa, mastro, velas, cordame, escudos e carga.
- O fundo foi reconstruído como planos separados: campo de estrelas, nuvens distantes, nuvens próximas e oceano. A ordem e os nomes das camadas, dimensões 1344×756 e exportações 1920×1080 foram documentados em `motion_manifest.json`.
- Foi criada uma prévia animada em loop com deslocamentos independentes de nuvens e oceano e oscilação vertical rígida do navio. Valores usados apenas para demonstrar o sistema: nuvens distantes ~1,5 px, nuvens próximas ~3 px, oceano ~2 px e barco ~3 px, em uma prévia de 14 FPS. O barco permanece como uma única camada para não deformar mastro/cordas/escudos durante a flutuação.
- Artefatos locais: pacote `lv2_hybrid_widescreen_parallax_prototype.zip`, composição `static_composite_1920x1080.png` e prévia `parallax_bob_preview.mp4`. O pacote não foi adicionado ao repositório nesta etapa.
- **Proveniência e limites:** o navio foi recortado da imagem de referência estática fornecida; o fundo foi gerado por IA e separado em planos. O MP4 anteriormente fornecido mostrava a inicialização do Eden, não a animação original do barco. Portanto, os offsets e o timing deste protótipo são ilustrativos, não uma recuperação fiel do parallax ou da curva de flutuação do jogo.
- **Estado:** protótipo visual/asset pipeline local concluído; não integrado ao runtime LV2, não incluído em NRO e não validado no Eden. Próximo gate técnico é obter a captura correta da abertura original para medir os movimentos reais e substituir os offsets demonstrativos.


## 2026-12-25 — Acompanhamento: espuma dinâmica da abertura Hybrid Widescreen

- Feedback visual: a espuma das ondas na prévia ficou como uma faixa fixa abaixo do navio, produzindo aparência artificial.
- Aberta a issue [#undefined — Hybrid Widescreen: animar espuma integrada às cristas do oceano](https://github.com/alguembarbudo/lost-vikings-2-nx/issues/64) para controlar a correção e seus critérios de aceite.
- Direção técnica definida: espuma deve ser parte do plano de superfície do oceano, animada com as cristas e com fase/deslocamento próprios; o navio mantém bobbing independente; espuma pode cruzar/ocultar pontualmente a silhueta do casco para integrar barco e água.
- Critérios incluem loop horizontal sem emenda, ausência de faixa fixa, ausência de sincronização rígida entre espuma e barco, preservação da abertura original 4:3 e distinção explícita entre movimento medido e parâmetros artísticos.
- **Estado:** issue de implementação aberta. Nenhuma alteração de runtime foi feita nesta etapa; não declarar a intro pronta. Dependência principal continua sendo a captura correta da abertura original em movimento.


## 2026-12-25 — Diagnóstico da espuma/recorte do navio (Issue #64)

- Inspecionados os PNGs locais do protótipo. O recorte `ship_cutout_1920x1080.png` ainda inclui pixels de água/espuma na borda inferior do casco; isso faz a espuma parecer presa ao barco quando a camada sobe/desce.
- O oceano contém cristas claras incorporadas à própria textura, mas elas não foram animadas como parte de uma superfície contínua. A composição precisa animar/deformar a textura do oceano e as cristas em conjunto, com o navio em camada independente.
- A issue #64 foi atualizada com esse diagnóstico e requisitos adicionais: máscara inferior limpa, superfície/espuma em movimento, faixa de primeiro plano irregular que cruza pontualmente o casco e loop horizontal sem emenda.
- **Não marcar como resolvido:** ainda falta gerar e inspecionar a máscara limpa e a prévia de ondas revisada; os offsets do protótipo continuam sendo aproximações, e não medições do vídeo original.


## 2026-12-25 — Hybrid Widescreen: revisão v2 da linha d'água e espuma

- Gerada revisão local v2 do protótipo 16:9. Novo recorte `ship_cutout_clean_waterline_1920x1080.png` remove pixels claros de água/espuma que estavam incorporados à borda inferior do recorte anterior.
- Criada espuma de primeiro plano independente, fragmentada e animada sobre um perfil irregular de crista; o oceano mantém scroll separado e o navio continua com oscilação vertical rígida independente.
- Prévia: 1920×1080, 24 fps, 48 quadros/2 s, loop demonstrativo. Nuvens distantes e próximas preservam planos de parallax.
- Pacote local gerado: `lv2_hybrid_widescreen_parallax_prototype_v2.zip`; poster `widescreen_wave_poster_v2.png`; vídeo `foam_wave_loop_v2.mp4`.
- **Limites:** parâmetros de onda/espuma ainda são artísticos; não foram medidos dos frames originais. A borda inferior do casco precisa de inspeção visual fina. Nada foi integrado ao runtime LV2 ou incluído em NRO. A abertura original 4:3 permanece intocada.
- Issue #64 atualizada com o conteúdo da revisão v2 e os gates restantes.


## 2026-12-25 — Bandeira viking animada para referência Hybrid Widescreen

- Criada uma animação em loop da bandeira vermelha com emblema de elmo/cornos no topo do mastro, usando a imagem widescreen aprovada como base.
- A deformação afeta somente o tecido: a origem permanece presa ao mastro; o pano ondula progressivamente em direção à ponta livre. Mastro, gávea, navio, água e fundo permanecem estáticos nesta prévia para isolar e avaliar o movimento da bandeira.
- Exportações locais: `viking_banner_flutter.gif` (20 quadros, 10 FPS, loop de 2 s), `viking_banner_flutter.mp4` e `viking_banner_rgba.png` (recorte transparente do tecido para futura integração).
- **Proveniência/limite:** animação procedural aplicada à imagem estática aprovada; não foi extraída de frames do jogo original. O movimento é uma proposta artística, ainda sujeito à aprovação visual e integração no renderer da engine LV2.
- **Estado:** asset de referência animado criado; não integrado ao runtime, não incluído em NRO e sem relação com SNESRecomp.


## 2026-12-27 — Base técnica de bobbing vertical para a abertura Hybrid (PR #65)

- Criada a branch `ci/hybrid-vertical-bobbing` a partir do head #63, sem alterar `main`.
- Adicionados `engine/source/opening_motion.c/.h` com a função pura `lv_opening_ship_bob_offset(elapsed_ms, amplitude_px, period_ms)`. A função fornece offset senoidal limitado, com reversão suave e ciclo contínuo; o renderer deverá aplicar o resultado somente à camada do navio.
- Adicionado `tests/test_opening_motion.c` cobrindo amplitude, marcos do ciclo, periodicidade e entradas inválidas; novo job `opening-motion-host` no CI.
- **Teste host local passou:** `opening motion host tests: OK`.
- PR draft #65 aberta, empilhada sobre #63. CI host e build Nintendo Switch/devkitA64 foram disparados no head `92e35d9f8acf028c75e5fa5ebcb30e6e1430f391` (em execução no momento do registro).
- **Limite explícito:** este commit prepara a matemática e cobertura host, mas ainda não altera a cena em runtime. `play_movie()` desenha `intro.vb` como uma textura de vídeo completa; não é possível mover só o navio por esse caminho. A próxima fase precisa de assets transparentes e um renderer em camadas para manter navio/bandeira independentes do oceano/espuma.
- Escopo exclusivo da apresentação Hybrid da engine LV2. Não altera SNESRecomp, LVM2 nem abertura 4:3.


### Atualização de validação da PR #65 — 2026-12-27

- Build Nintendo Switch/devkitA64 concluiu **success** no run [#52145223869](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52145223869); NRO publicado no artefato #17990002283 (expira em 2027-01-10).
- No push CI run [#52145223886](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52145223886), os jobs `opening-motion-host`, `physics-host`, `presentation-host` e Python Ubuntu 3.10/3.13 concluíram **success**. Os jobs Windows 3.10/3.13 ainda estavam em execução no momento desta nota.
- A descrição da PR #65 foi atualizada com os resultados e o limite de integração.


### Fechamento da validação da PR #65 — 2026-12-27

- O workflow Tools and format checks terminou **7/7 jobs success** tanto no push [#52145223886](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52145223886) quanto no pull_request [#52145266178](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52145266178), incluindo `opening-motion-host`, physics, presentation e matriz Python 3.10/3.13 Linux/Windows.
- O build devkitA64 já havia terminado success e publicou o NRO no artefato #17990002283.
- Issue #64 recebeu o resumo do componente e dos resultados.


## 2026-12-27 — Renderer SDL em camadas para a abertura Hybrid (PR #66)

- Criada branch `ci/hybrid-layered-opening-renderer`, empilhada sobre a PR #65 (helper de bobbing vertical).
- Adicionado `engine/source/opening_scene.c/.h`: carrega seis texturas full-canvas BMP (sky, clouds_far, clouds_near, ocean, ship, foam), usa color key #FF00FE e compõe a cena na ordem céu → nuvens distantes → nuvens próximas → oceano → navio → espuma.
- O deslocamento vertical de `lv_opening_ship_bob_offset()` é aplicado apenas à textura completa do navio. Nuvens, oceano e espuma têm scroll independente; a espuma é uma camada de primeiro plano separada que pode cruzar a silhueta inferior do casco.
- Integrado ao fluxo de abertura somente no perfil Hybrid com `dos_visuals_enabled`. Se uma das seis camadas faltar ou falhar, a engine mantém o player `intro.vb` atual como fallback. O áudio continua vindo do `intro.vb`; Escape/Enter/Space e botões de skip no controle encerram a cena em camadas.
- Adicionada ferramenta `tools/prepare_hybrid_opening_assets.py` para converter seis PNGs com alpha binário em BMPs color-key 1280×720, com validação de transparência e colisão com a cor reservada; adicionados testes unitários e documentação em `docs/hybrid_opening_layers.md`.
- **Estado da arte:** o renderer e o pipeline estão no código, mas os seis PNGs-fonte / BMPs finais ainda não foram adicionados ao repo nem ao SD. Até que sejam instalados, o runtime continua usando a FMV VB original. O balanço do barco está integrado ao renderer, mas ainda depende de assets separados para ser visível.
- **Validação:** CI host e build devkitA64 da PR #66 foram disparados; resultados serão registrados quando concluírem. Nenhum merge foi realizado. Escopo exclusivo do perfil Hybrid da engine LV2; sem alteração à SNESRecomp ou à abertura 4:3.


### Atualização da PR #66 — bandeira como camada independente (2026-12-27)

- A bandeira deixou de estar incluída na textura rígida do navio: o renderer agora carrega `flag_strip.bmp`, uma tira compacta de oito quadros recortados do tecido.
- A bandeira é desenhada no ponto de fixação do mastro, usa animação de 8 quadros a 10 FPS e herda o offset vertical do navio. O casco/mastro/cordame continuam como uma camada rígida única; oceano e espuma continuam independentes.
- A tira usa dimensões compactas (largura máxima 512 px e altura por quadro máxima 256 px), evitando alocar oito texturas de 1280×720.
- Pipeline de preparação e docs atualizados para sete PNGs fonte (seis full-canvas + flag_strip compacto). PR #66 continua draft e ainda aguarda os resultados de CI deste novo head e a criação/instalação dos assets artísticos finais.


## 2026-12-27 — Pacote inicial de arte e sincronização da água na abertura Hybrid

- Refinado `opening_scene.c`: a bandeira troca quadros a cada 160 ms; oceano e espuma agora compartilham o mesmo deslocamento horizontal de 24 px/s, evitando que a espuma deslize independentemente das cristas.
- Gerada uma primeira composição de sete camadas 1280×720 (céu, nuvens distantes, nuvens próximas, oceano, navio sem pano da bandeira, tira de bandeira de 8 quadros e espuma fragmentada). O navio tem alpha limpo, bandeira transparente separada e mar/espuma não estão colados ao casco.
- Arte convertida para os sete BMPs color-key requeridos pelo renderer. Pacote de teste local: `lv2_hybrid_opening_assets_v2_sd.zip`; caminho de instalação `sdmc:/switch/lost-vikings-2-nx/assets/opening_hybrid/`.
- Prévia de composição: `hybrid_opening_layered_preview.mp4` (640×360, 12 FPS, 2,67 s); é uma demonstração do pipeline/camadas e não uma captura frame-a-frame do jogo.
- **Limite visual:** assets de conceito assistidos por IA, baseados na referência aprovada. Ainda não há medição do movimento original; os defaults 7 px/2600 ms, parallax 2/5 px/s e água/espuma 24 px/s precisam ser comparados com a gravação correta.
- Validação do head `933512bab014474703cf6b2d061a4db2e092f717`: build devkitA64 success, artefato NRO #17992425181; Tools/format checks success 7/7 no push e 7/7 no pull_request. PR #66 permanece draft e sem merge; testar no Eden após copiar os sete BMPs para o SD.


### Fechamento de CI e ajuste final do bobbing — 2026-12-27

- Amplitude vertical do navio elevada de 7 px para **10 px**, mantendo período de 2600 ms; aplicada somente à textura rígida do navio. A bandeira acompanha o deslocamento.
- Oceano e espuma compartilham o mesmo scroll horizontal de 24 px/s; bandeira anima 8 quadros a 160 ms por quadro.
- Head #66: `ef6448bba1382cba5abb1202349a8f056dd81940`.
- Build Nintendo Switch/devkitA64 **success** no run [#52149943167](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52149943167); NRO publicado no artefato #17992122853.
- Tools/format checks **7/7 success** no push [#52149943154](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52149943154) e **7/7 success** no pull_request [#52149945294](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52149945294).
- Pacote SD local verificado: sete BMPs (seis telas 1280×720 e tira da bandeira 200×656), instaláveis em `sdmc:/switch/lost-vikings-2-nx/assets/opening_hybrid/`. O NRO cai de volta no player VBV1 se algum asset estiver ausente.
- PR #66 permanece draft e sem merge. Falta a validação em runtime no Eden; os movimentos continuam sendo defaults artísticos, não medição da gravação original.


## 2026-12-27 — Primeira validação visual no Eden da abertura Hybrid em camadas

- Captura enviada pelo usuário confirma que a nova composição artística Hybrid 16:9 foi carregada no Eden: céu/estrelas, nuvens, navio completo com gávea e bandeira, oceano e espuma aparecem na cena.
- Usuário também confirma reprodução do áudio da abertura DOS LV2. O renderer usa a faixa de áudio extraída de `assets/fmv/intro.vb`, mantendo o áudio original enquanto substitui a imagem do filme pela composição em camadas.
- **Validado:** descoberta/carga dos sete BMPs, ativação do caminho Hybrid em camadas e início do áudio DOS no Eden.
- **Ainda não validado pela captura estática:** amplitude/período do bobbing do navio, animação contínua da bandeira, movimento de ondas/espuma, sincronização visual da água e duração/transição completa da cena. É necessária gravação de vídeo para comprovar esses pontos.
- A abertura 4:3 SNES permanece preservada; esta validação é somente do perfil Hybrid da engine LV2.


## 2026-12-27 — Diretriz de execução: fechar trabalho aberto antes de ampliar escopo

- Decisão de produto/processo: suspender a criação de novas funcionalidades, conceitos visuais, protótipos paralelos e novas PRs enquanto houver trabalho iniciado aguardando validação ou integração.
- Prioridade imediata da abertura Hybrid: concluir a cadeia já existente #63 (ordem correta/robustez do runtime) → #65 (helper de movimento vertical) → #66 (renderer em camadas, bandeira, oceano e espuma). Não abrir uma nova implementação concorrente.
- Critério de conclusão da abertura: validar em vídeo no Eden movimento vertical do navio, animação da bandeira, sincronização oceano/espuma, reprodução do áudio DOS, skip e transição completa para gameplay; corrigir os defeitos encontrados; atualizar evidências; então preparar a integração da cadeia respeitando suas dependências.
- Depois da abertura, retomar a fila de PRs já existentes da engine LV2 pela ordem de dependência e risco, começando por runtime LVM2/validação de assets e apresentação já implementados, sem misturar SNESRecomp.
- Não encerrar PR como concluída apenas por CI/build; não fazer merge em `main` sem validação e revisão da cadeia; não criar branches/PRs novas para reembalar trabalho já aberto.
- A auditoria atual encontrou dezenas de PRs abertas e predominantemente draft. Próximo trabalho de manutenção será classificar dependências, identificar superseded/duplicadas e fechar apenas após confirmar que o conteúdo está incorporado ou realmente substituído.


## 2026-12-27 — Fechamento da revisão de parallax e frame pacing da abertura Hybrid

- Corrigida a emenda vertical visível nas nuvens: planos distantes/próximos deixam de ser repetidos horizontalmente; cada textura full-canvas é apenas transladada, deixando o céu subjacente preencher as bordas.
- Corrigido o pacing da cena: o renderer usa `SDL_RENDERER_PRESENTVSYNC`; o loop agora mede o tempo consumido pelo frame e aplica `SDL_Delay` apenas pelo restante do orçamento de 16 ms. Evita somar 16 ms depois de um `SDL_RenderPresent` que já bloqueou no VSync.
- Mantidos os contratos existentes: navio 10 px/2600 ms, bandeira 8 quadros/160 ms, oceano e espuma 24 px/s com a mesma fase, áudio da faixa `intro.vb` e fallback VBV1 quando faltarem assets.
- Validação do head `ad7e9466b410d03be1de74afa014c7fd781d35ba`: build devkitA64 **success** no run [#52179146106](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52179146106), artefato NRO #18004945140; Tools/format checks **7/7 success** no push [#52179146221](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52179146221) e **7/7 success** no pull_request [#52179152123](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52179152123).
- PR #66 permanece draft porque a evidência de Eden disponível confirma apenas a imagem e o áudio; bobbing, bandeira animada, espuma e transição final ainda precisam de confirmação por vídeo. Não marcar validação visual como concluída.


### Organização da cadeia Hybrid para revisão — 2026-12-27

- PR #63 (correção da ordem de abertura e robustez do runtime) e PR #65 (helper de movimento vertical) foram retiradas de draft e marcadas **ready for review**, após revisão do diff e confirmação dos checks/builds existentes.
- PR #66 permanece draft apenas pelo gate de vídeo no Eden: confirmar bobbing vertical, bandeira animada, ondas/espuma e transição completa. Build devkitA64 e host CI estão aprovados; isso não substitui a validação visual.
- Dependência preservada: #60 → #63 → #65 → #66. Nenhum merge foi realizado e `main` permanece intocada.


### Consolidação da fila anterior da abertura — 2026-12-27

- PRs #30, #47, #48, #57 e #60 foram marcadas **ready for review** após confirmar checks host aprovados; #60 também possui build devkitA64 aprovado. A cadeia de dependências agora está visível para revisão em ordem: #29 → #30 → #47 → #48 → #57 → #60 → #63 → #65 → #66.
- PR #29 permanece draft por ainda precisar de validação no Eden da abertura SNES Original.
- PR #42 (loop SDL_QUIT) foi fechada como supersedida após absorver seu `break` na PR #63, commit `6fc49b2bd8f27d196b20ba3ff3e75b169dbdd8b3`.
- PR #43 (gate opt-in DOS) foi fechada como duplicata supersedida pela #47, que contém a mesma regra por meio de `lv_presentation_opening_mode()` e testes adicionais.
- PRs #63 e #65 também estão ready for review; #66 permanece draft pelo gate de vídeo da animação no Eden. Nenhuma PR foi merged e `main` continua intocada.


## 2026-12-27 — Fechamento da cadeia de branches Hybrid após absorver SDL_QUIT

- A correção de #42 foi incorporada em #63 (`6fc49b2`), e os checks/build do novo head passaram: devkitA64 success + host push/pull success.
- PR #65 foi atualizada como merge commit `874852ca8398d03584a8a8bb9dcad2f9cb28efb6`, com a nova #63 como primeiro parent e o trabalho de bobbing preservado como segundo parent. CI de #65: build devkitA64 success, Tools/format 7/7 no push e 7/7 no pull_request.
- PR #66 foi atualizada como merge commit `eb81f5694e27842a3cf573d12c320fd2bc87a9f8` e recebeu o patch final `385375e7eae681c68d2950ce5cf0fdfc01f3481c`, preservando renderer/arte e o fix `SDL_QUIT` no `main.c`.
- Validação final da #66: build devkitA64 **success** ([run #52180049357](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52180049357)), artefato NRO #18004895153; Tools/format **7/7 success** no push [#52180049372](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52180049372) e **7/7 success** no pull_request [#52180054892](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52180054892).
- PRs #63, #65 estão ready for review; #66 continua draft por falta de vídeo que confirme bobbing, bandeira, água/espuma e transição no Eden. PR #29 continua draft até validar abertura SNES Original. PRs #42/#43 fechadas como supersedidas.
- Nenhum merge em `main`; cadeia preservada para revisão em ordem.


## 2026-12-27 — Sincronização da duração da abertura Hybrid com o VBV1

- Corrigido o relógio de duração de `play_hybrid_layered_opening()`: antes somava apenas blocos que continham vídeo. Agora soma todos os campos `duration` presentes nos blocos VBV1, como faz o extrator `tools/dos_audio.py`.
- Adicionada duração independente do PCM: `audio_size * 1000 / rate`, válida para o formato da FMV documentado no projeto (8-bit mono). A cena usa o maior valor entre o timeline dos blocos e a faixa PCM, impedindo corte prematuro se as duas metades divergirem.
- Abertura em camadas agora rejeita cabeçalhos de áudio sem taxa, sem PCM, não 8-bit ou com tamanho maior que o limite suportado pela conversão para SDL; nesses casos mantém fallback ao player VBV1 existente.
- Divergência entre duração de vídeo e PCM acima de 250 ms e clamp de 60 s são registrados no log para diagnóstico.
- Head da PR #66: `bad6bca7fcd79f78134ca7ad9bc9d4edd6fb1bac`; CI host e devkitA64 em execução no momento deste registro. Não houve alteração de escopo nem nova PR.


### Validação do relógio VBV1/PCM — 2026-12-27

- A correção de duração da cena Hybrid foi integrada no head `65e2c9ba54589349377d482c32835679af70113f`.
- Build devkitA64: **success** no run [#52180829660](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52180829660); NRO artefato #18003557734.
- Tools/format push: **7/7 success** no run [#52180829492](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52180829492).
- Tools/format pull_request: **7/7 success** no run [#52180835724](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52180835724).
- A matriz incluiu `opening-motion-host`, `physics-host`, `presentation-host` e os testes Python 3.10/3.13 em Ubuntu/Windows.
- **Eden pendente:** a última evidência do usuário confirma composição e áudio. Ainda falta gravação em movimento para aceitar bobbing, bandeira, espuma e transição. PR #66 permanece draft.


### Consolidação do encaminhamento de SDL_QUIT no FMV DOS — 2026-12-27

- A correção antes isolada na PR #44 foi incorporada à PR #66: `play_movie()` agora separa `SDL_QUIT` das ações de skip, reenfileira o evento e interrompe o polling; o loop principal recebe o pedido de fechar a aplicação depois da limpeza do player.
- A PR #44 foi fechada como supersedida pela #66, evitando manter duas branches com alteração idêntica em `main.c`.
- Head #66 `30aae4540a4eae6e8aadd97f15f3b4702014e5cb`: build devkitA64 **success** (run [#52181094552](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181094552), artefato #18003605188); Tools/format **7/7** no push [#52181094391](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181094391) e **7/7** no pull_request [#52181101519](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181101519).
- PR #66 permanece draft somente pelo gate de vídeo no Eden para comprovar movimento do navio, bandeira, espuma e transição.


### Atualização da documentação da abertura SNES Original — 2026-12-27

- Descrição da PR #29 revisada para refletir a cadeia ativa #29 → #30 → #47 → #48 → #57 → #60 → #63 → #65 → #66.
- Dependências antigas foram marcadas como consolidadas: #42 absorvida na #63; #43 substituída pela #47; #44 absorvida na #66. A PR #29 não aponta mais essas PRs fechadas como trabalho pendente.
- O timeout de 5 s permanece explicitamente provisório. A busca na Library não localizou ROM/captura de referência SNES para medir a duração real e o comportamento de avanço; nenhum novo tempo estimado foi introduzido.
- PR #29 permanece draft até existir evidência da abertura SNES original em frames, incluindo a duração/navio/prisão, confirmação manual/automática e fades.


### Emenda cíclica comum do oceano/espuma e validação — 2026-12-27

- O conversor `prepare_hybrid_opening_assets.py` agora calcula a origem cíclica comum de menor descontinuidade para `ocean.png` e `foam.png`, gira as duas camadas pela mesma quantidade e retorna a origem; o CLI imprime o valor escolhido. Isso corrige a emenda vertical na textura de água sem desalinhá-la da espuma.
- Teste host novo valida um seam conhecido (offset x=3) e verifica continuidade da borda para as duas camadas. Os asserts de transparência foram adaptados à rotação semântica.
- Pacote SD v3 gerado para Eden: `lv2_hybrid_opening_assets_v3_sd.zip`; origem comum escolhida x=3. Verificação dos BMPs: ocean edge delta médio RGB 1,553 / 0 mismatch de alpha; foam 0 / 0. O offset relativo entre oceano e espuma foi preservado.
- Head #66 `7886a698dd49adfcddea77411c95d1bd5703c5e9`: build devkitA64 **success** ([run #52181729919](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181729919), artefato NRO #18004572848); Tools/format **7/7 success** no push [#52181729908](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181729908) e no pull_request [#52181735160](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181735160).
- A nova arte v3 ainda precisa ser copiada para o SD e vista em movimento no Eden. A PR #66 permanece draft até confirmar bobbing, bandeira, superfície/espuma e transição integral.

### Pacote SD v3 entregue — emenda do oceano corrigida — 2026-12-27

- Pacote atualizado local para instalação no Eden: `lv2_hybrid_opening_assets_v3_sd.zip`. Contém sete BMPs em `assets/opening_hybrid/` e `README_INSTALL.txt`; o pacote foi aberto e os sete arquivos conferidos.
- Alteração de arte apenas em `ocean.bmp` e `foam.bmp`: origem cíclica comum selecionada em x=3 e as duas camadas rotacionadas juntas. Métricas pós-exportação: oceano delta médio nas bordas 1,553 RGB / 0 incompatibilidades de transparência; espuma delta 0 / 0 incompatibilidades. O alinhamento relativo entre cristas e espuma foi mantido.
- NRO/runtime não precisou de mudança de código para esta correção de seam; o pipeline de preparação foi atualizado e testado. Build devkitA64 ainda foi executado no head da PR #66 e passou.
- Head #66 `7886a698dd49adfcddea77411c95d1bd5703c5e9`: build devkitA64 **success** ([run #52181729919](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181729919)); Tools/format **7/7** no push [#52181729908](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181729908) e pull_request [#52181735160](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52181735160).
- A PR #66 continua draft até a gravação do Eden confirmar em movimento bobbing do navio, bandeira, ondas/espuma e transição completa.


### Hardening complementar do áudio de música — 2026-12-27

- Corrigido `load_audio()`: inicializa outputs em estado vazio, valida caminho/outputs, taxa, tamanho de entrada, limite de 64 MiB, fator `len_mult`, overflow da capacidade, resultado de `SDL_ConvertAudio()`, tamanho convertido e alinhamento S16. O buffer só é publicado após validação completa.
- Corrigido `play_music()`: carrega/converte a faixa para a taxa do dispositivo já aberto; publica PCM/comprimento/taxa/posição com o callback bloqueado por `SDL_LockAudioDevice()`; libera o buffer antigo após desbloquear. Quando ainda não existe dispositivo, instala o novo buffer antes de abrir o callback.
- Escopo separado da #62: Claude continua responsável por física/proximidade, `LevelInfo`/texturas, `movie_audio_start()` e parser LVM2. Este commit altera apenas `load_audio()` e `play_music()` dentre as funções de áudio.
- Head da #66 `a4007bae41693d1b21c928aaae14a9a51fa5708b`: build devkitA64 **success** (run [#52182213237](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52182213237), artefato #18004478729); Tools/format **7/7 success** no push [#52182213263](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52182213263) e **7/7 success** no pull_request [#52182218967](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52182218967).
- Esses checks não são um teste de estresse dedicado à troca de buffer em runtime. Adicionar/rodar o harness SDL de falhas/concorrência segue recomendado quando a branch/bundle do Claude estiver publicada e os harnesses compartilhados puderem ser consolidados.

## 2026-12-27 — Consolidação dos commits LVM2 de Claude na cadeia Hybrid

- Integrado na branch `ci/hybrid-layered-opening-renderer`, commit `21793703bbdaf3f1f2f933eecf5e6d159cf11cb9`, o trabalho publicado pelo Claude em `bc2c7f9`.
- Trazidos `engine/source/lvm2_format.c/.h` e parser completo com validações de cabeçalho, overflow de tamanhos, paleta, truncamento de tiles, tabela de objetos e dados excedentes.
- `build_level_texture()` foi substituída pela implementação que consome `Lv2Lvm2View`; textura, pixels, atributos e objetos são liberados corretamente quando qualquer etapa falha. Os dados de `LevelInfo` só são publicados após todas as alocações.
- `load_level()` zera `LevelInfo` antes de tentar carregar; `entities_from_level()` reinicia `g_near_box`, evitando índice da fase anterior.
- `movie_audio_start()` agora valida o comprimento fonte e o produto `len * len_mult`, trata erros de `SDL_BuildAudioCVT/SDL_ConvertAudio`, e publica o PCM com o dispositivo bloqueado.
- Mantida a implementação de distância segura já presente na linha Hybrid; ampliados os casos de teste para extremos INT_MIN/INT_MAX e limites de proximidade/deduplicação.
- Incorporados `tests/test_lvm2_format.c`, `tests/test_runtime_faults.c`, `tests/run_runtime_faults.sh` e stub de Switch. O runner foi ajustado para linkar `presentation.c`, `opening_scene.c` e `opening_motion.c`, exercitando a configuração Hybrid completa.
- CI passa a executar parser em configuração nativa e teto de alocação de 32 bits, além do runtime fault harness com SDL2 + ASan/UBSan.
- PR #59 está consolidada: a workflow Switch já existia na cadeia Hybrid, com nome de artefato específico; as correções de `SDL_strlcpy/SDL_strlcat` e limpeza de variáveis já estavam no `main.c` Hybrid.
- PR #62 está consolidada: todas as alterações A–D, parser e testes foram integrados na #66; as PRs #59 e #62 são fechadas como supersedidas para evitar duas linhas concorrentes do mesmo runtime.
- Validação do head `21793703`: build devkitA64 **success** ([run #52185075346](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52185075346), NRO artefato #18004749059); Tools/format **9/9** no push [#52185075341](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52185075341) e **9/9** no pull_request [#52185081715](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52185081715); runtime faults **15/15**; parser LVM2 nativo e 32-bit success.
- **Atualização da validação manual LVM2:** o mantenedor confirmou no Eden, com o NRO original `bc2c7f9`, os três fluxos de uso normal: intro DOS com áudio/skip, mudança de fases com ZR/ZL sem travar e caixa de informação com A abrindo o texto. Essa confirmação não é evidência de teste do NRO integrado `21793703`; repetir o smoke test nele ainda é recomendado. Continua pendente o vídeo da abertura Hybrid para validar bobbing, bandeira, água/espuma e transição.


## 2026-12-27 — Testes dedicados de WAV e troca de música

- Aberta a PR empilhada #67 (`ci/audio-buffer-stress-tests`) sobre `ci/hybrid-layered-opening-renderer`, sem alterações em `main` e sem modificar o código runtime da #66.
- O harness `tests/test_runtime_faults.c` agora injeta fontes WAV sintéticas e cobre `load_audio()` em PCM S16 sem conversão e em conversão U8 mono 11025 Hz para S16 mono na taxa do dispositivo.
- Novos casos cobrem falha de leitura WAV, taxa inválida, erro de `SDL_ConvertAudio()`, falha de alocação, entrada acima do limite de 64 MiB e PCM S16 desalinhado (comprimento ímpar).
- Adicionado stress de 300 chamadas `play_music()` alternando faixas enquanto o callback de áudio SDL permanece ativo; as inspeções/reset do estado da música são feitas com o lock do dispositivo.
- `runtime-faults-host`: **24/24 casos success** sob ASan/UBSan tanto no push [#52188758010](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52188758010) quanto no pull_request [#52188806468](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52188806468).
- Tools/format: **9/9 jobs success** nos dois eventos. Build Nintendo Switch/devkitA64 **success** ([run #52188758051](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52188758051)); NRO #18008255295, 2,900,247 bytes, expiração 2027-01-10.
- Limite da evidência: o stress usa o driver SDL dummy no host; não é uma prova formal sem data races nem substitui o smoke test do NRO integrado no Eden. A PR #66 continua dependendo da validação visual em movimento da abertura Hybrid.


## 2026-12-27 — Auditoria de animação da espuma Hybrid (issue #64)

- Revisada a integração atual de `opening_scene.c`: `foam.bmp` é um único frame de tela inteira e o runtime aplica a mesma translação horizontal de 24 px/s do oceano. A camada da espuma não recebe o bobbing vertical do navio e mantém seu registro relativo com o oceano.
- Distinção necessária: há movimento horizontal da textura, mas a sequência temporal multi-frame de cristas descrita no protótipo v2 da issue #64 (48 quadros/24 fps) não está ligada ao runtime. Não marcar a animação de forma das cristas como concluída.
- O diagnóstico foi registrado na issue #64 e na descrição da PR #66. A conclusão requer formato compacto multi-frame com âncora/dimensões/taxa explícitas, testes host de avanço/loop dos quadros e vídeo de validação no Eden; a comparação com a captura original continua necessária para separar medidas reais dos defaults artísticos.
- Respeitada a diretriz de não abrir nova PR de abertura enquanto a cadeia #63 → #65 → #66 estiver aguardando validação visual.


### Atualização da cobertura de áudio — head #67 `45effda1` — 2026-12-27

- Acrescentado `case_play_music_load_failure_preserves_track`: quando `SDL_LoadWAV` falha para a faixa seguinte, `play_music()` deixa intactos o ponteiro PCM em uso, comprimento, taxa, índice de faixa, cursor e estado pause.
- A auditoria confirmou que a inicialização e a leitura de estado no teste ocorrem sob `SDL_LockAudioDevice()`, e a troca de 300 faixas é exercitada com o callback SDL ativo.
- Head `45effda1d74adbbb17ef89a643828488aa249b38`: `runtime-faults-host` **25/25** sob ASan/UBSan no push [#52189242923](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52189242923) e no pull_request [#52189249525](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52189249525); Tools/format **9/9** nos dois eventos; build devkitA64 **success** [#52189242955](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52189242955), artefato NRO #18008405226 (2,900,247 bytes; expira em 2027-01-10).
- PR #67 permanece draft sobre #66. A evidência é de harness host com SDL dummy + sanitizers; não substitui a repetição do smoke test LVM2 no Eden usando o NRO consolidado nem constitui prova formal de ausência de data races.


### Splashscreens SNES — branch `ci/splash-screen-vikings` — 2026-12-28

- Corrigida a formação do cartão de créditos para usar Erik, Baelog e Olaf; Fang e Scorch permanecem na arte completa da tela de título, que já inclui os cinco heróis.
- A tela Interplay deixou de receber um trio de sprites sobreposto. A gag visual da inicialização — os três Vikings caindo sobre o logo Blizzard — agora é representada na tela `logo_blizzard`.
- A composição do logo consulta os objetos do próprio nível e associa `param1=2087/2093/2095` aos slots `kind=0/1/2`, com fallback legado caso o pacote de assets não contenha os três registros.
- Substituído o ciclo indiscriminado de todos os 87–92 quadros por uma janela curta de oito quadros, com temporização própria, entrada vertical escalonada e bounce de aterrissagem.
- Testes host: runtime fault harness **27/27** com ASan/UBSan; incluem associação dos três slots, ciclo de quadros, limites de queda e bounce.
- Tools/format: **9/9 jobs success** no push [#52259212176](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52259212176).
- Nintendo Switch/devkitA64: **success** [#52259212163](https://github.com/alguembarbudo/lost-vikings-2-nx/actions/runs/52259212163); NRO artefato **#18035086607**, 2.901.376 bytes, SHA-256 do ZIP `c305eb85896b40982e9ec4e5f5f7122e523a5d84807ba78053b95f2b910a42d6`, expira em 2027-01-11.
- **Ainda não declarar a splashscreen encerrada:** falta validar no Eden o posicionamento extraído, a animação de oito quadros e o sincronismo das transições. O efeito de estrelas após o pouso também aguarda identificação dos quadros corretos do asset especial; não foi substituído por efeito inventado.
- PR [#68](https://github.com/alguembarbudo/lost-vikings-2-nx/pull/68) draft empilhada sobre #67, head atualizado `8b49bcd5`; `main` permanece inalterada.

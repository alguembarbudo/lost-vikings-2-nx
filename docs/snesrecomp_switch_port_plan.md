# SNESRecomp runtime: plano de bring-up no Nintendo Switch

## Marco validado no host

Em 2026-12-22, o usuario reportou que o executavel Windows x64 gerado pelo SNESRecomp compilou e abriu; conseguiu iniciar uma fase. Isto e um teste funcional inicial do runtime host, nao prova de compatibilidade completa nem de funcionamento no Switch.

Nao incluir ROM, assets, dumps, executaveis ou bibliotecas proprietarias neste repositorio.

## Arquitetura atual do repositorio

O projeto existente continua sendo um frontend/homebrew Switch em C com SDL2 + libnx. `engine/Makefile` usa `switch_rules`, `sdl2-config`, flags ARMv8-A/Cortex-A57 e linka SDL2/libm. O README descreve NRO gerado via devkitA64 e assets carregados do SD. Portanto, o runtime SNESRecomp nao deve substituir esse caminho antes de provar a portabilidade do core e definir a integracao.

## Plano de trabalho dividido

### OpenCode: checkout local, ambiente e prova de compilacao

1. Preservar o build host funcional como baseline intocado. Registrar SHA/versao do SNESRecomp, manifest/config, comando de geração, arquivos gerados e bibliotecas realmente linkadas.
2. Inspecionar o projeto gerado e produzir inventario de dependencias e APIs: SDL3 (video, eventos/input, audio, timers), filesystem, threads, sockets, atomics, APIs Win32/POSIX e bibliotecas C/C++. Classificar cada item como portavel, adaptavel ou indisponivel em libnx.
3. Verificar no devkitPro ja instalado se ha SDL3 para aarch64/libnx e qual versao. Nao instalar/atualizar pacotes sem reportar antes.
4. Identificar se o projeto gerado permite compilar o core sem o frontend SDL3. Fazer primeiro um alvo minimo de core para devkitA64/libnx, isolado em branch/diretorio separado e sem ROM/assets.
5. Se o core exigir SDL3, testar separadamente a disponibilidade/viabilidade de SDL3 Switch. Se nao existir suporte compativel, estimar e testar adaptador SDL3->SDL2 ou backend proprio libnx, sem implementar stubs que mascarem funcionalidades.
6. Entregar primeiro erro reproduzivel completo ou prova de compilacao. Distinguir compilacao, link NRO, boot, tela inicial e fase jogavel.
7. Registrar resultados na bridge em secao OpenCode -> ChatGPT, sem anexar binarios, ROM, assets ou dumps privados.

### ChatGPT: repositorio, arquitetura e integracao

1. Auditar CI, Makefile devkitA64/libnx, estrutura do engine e PRs abertas; manter `main` intacta.
2. Definir fronteira entre core SNESRecomp e frontend Switch: ownership de ciclo de vida, memoria, frame/video, audio, input, persistencia e sincronizacao.
3. Preparar documentacao/CI de portabilidade em branch e PR separadas; nao integrar codigo sem interfaces e dependencias confirmadas.
4. Revisar a primeira rodada do OpenCode e escolher com base em evidencias o caminho minimo: SDL3 nativo, adaptador SDL3->SDL2 ou backend libnx.
5. Preservar o frontend atual como fallback e evitar misturar build host Windows com build Switch.

## Sequencia e gates

- Gate A: baseline host reproduzivel e versao exata do gerador/runtime.
- Gate B: inventario das APIs e dependencias, com decisao sobre SDL3.
- Gate C: core recompilado compila para aarch64/libnx sem ROM/assets.
- Gate D: frontend/adaptadores compilam e linkam um NRO.
- Gate E: NRO inicia no emulador ou hardware; registrar ambiente e logs.
- Gate F: primeiro frame, menu, entrada em fase, input, audio, transicoes e persistencia validados.

Nao declarar sucesso de um gate com evidencia de um gate anterior.

## Riscos tecnicos em aberto

- O runtime host usa SDL3 desktop; o frontend atual usa SDL2 + libnx. A compatibilidade SDL3/libnx nao esta estabelecida.
- O core pode depender de bibliotecas ou recursos do sistema operacional alem de SDL3.
- A geracao SNESRecomp pode produzir codigo com assumptions de alinhamento, endianness, atomics, threads ou filesystem que precisem de adaptacao.
- O teste de fase no host ainda e inicial; comportamento prolongado e cobertura de gameplay precisam de validacao.

## Entrega da primeira rodada do OpenCode

1. SHA/versao SNESRecomp e comando de geracao.
2. Inventario de dependencias/APIs do projeto gerado.
3. Resultado de busca por SDL3 para Switch no ambiente devkitPro instalado.
4. Resultado do primeiro alvo minimo do core para devkitA64/libnx.
5. Recomendacao fundamentada e proximo bloqueio reproduzivel.

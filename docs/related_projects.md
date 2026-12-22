# Projetos comparáveis e decisões de engenharia

Pesquisa realizada em dezembro de 2026, focada em reimplementações de jogos
clássicos, engenharia reversa de formatos e ports multiplataforma. Nenhum dos
projetos abaixo é fonte de assets para este repositório; os links servem como
referência técnica.

## Referências mais próximas

### [RyanMallon/TheLostVikingsTools](https://github.com/RyanMallon/TheLostVikingsTools)

É a referência mais útil para a versão DOS: separa uma biblioteca de formatos,
ferramentas de extração/visualização e uma VM com disassembler/compiler. O
README também documenta limitações que são relevantes para a nossa matriz:
portas compostas por vários sprites, coletáveis que compartilham um conjunto de
frames, caixas de colisão diferentes do tamanho visual e comportamento de
objetos controlado pela VM.

Aplicação no port:

- manter `tools/` como camada de análise/conversão, sem misturar código de
  runtime com a ROM;
- tratar `kind` como identidade visual, `param1` como classe e `param2` como
  payload até que a ROM prove o contrário;
- não transformar uma associação visual em comportamento confirmado sem
  registrar evidência na matriz;
- criar, para cada grupo de entidades, previews com caixa de colisão e
  composição de múltiplos frames antes de implementar a lógica.

### [akaWolf/LostVikings](https://github.com/akaWolf/LostVikings)

É um port/rewrite moderno do primeiro jogo DOS. O projeto tem três padrões que
valem ser reaproveitados aqui:

1. um `content-check` que deriva as dependências de cada fase dos spawns e dos
   scripts, falhando quando falta sprite, animação ou recurso;
2. um modo `HEADLESS` com SDL dummy, replay de input por frame e dumps de
   divergência;
3. estados finais dourados (`golden states`) e um modo que compara o caminho
   original com o rewrite frame a frame.

Aplicação no port:

- a validação atual de `LVM2/LSP2/LFT2/TXT2` é o primeiro estágio do
  `content-check`;
- o próximo estágio deve validar o manifesto por fase: cada `kind` usado no
  nível precisa ter sprite, papel e regra de fallback explícitos;
- o motor Switch deve ganhar uma captura determinística de estado por fase
  antes de um harness headless completo; isso permite testar entidades sem
  depender de inspeção manual em todas as mudanças;
- o relógio de gameplay deve ser separado do desenho, preservando um tick
  fixo mesmo quando a apresentação variar.

### [XProger/OpenLara](https://github.com/XProger/OpenLara)

É uma reimplementação multiplataforma de Tomb Raider que mantém os dados
originais fora do repositório e concentra a portabilidade em uma camada de
engine. A discussão de arquitetura do projeto destaca a dificuldade de
reproduzir fielmente a lógica de objetos/inimigos ao expandir o conjunto de
conteúdo e a necessidade de interfaces gerais de renderização.

Aplicação no port:

- separar progressivamente `game tick`, entidades, colisão, render e entrada
  em módulos, sem uma grande reescrita de uma vez;
- deixar SDL/libnx na borda, para que a simulação possa ser exercitada fora do
  Switch;
- tratar fidelidade de comportamento como uma fila de evidências, não como uma
  tentativa de completar todos os tipos por heurística.

### [diasurgical/DevilutionX](https://github.com/diasurgical/DevilutionX)

É um port moderno que exige os dados originais do usuário, mantém ferramentas
de modificação separadas e usa a mesma base para vários sistemas. O padrão
reforça a decisão deste projeto de não versionar ROM, WAV, executáveis ou dados
derivados e de manter o pipeline reproduzível a partir de fontes locais.

## Referências específicas de Nintendo Switch

### [boraeskicioglu/goldenballoon_nx](https://github.com/boraeskicioglu/goldenballoon_nx)

É um port nativo para Switch que compila o código para ARM64, usa SDL2 para
entrada/áudio e exige que o usuário forneça a ROM. O README chama atenção para
um detalhe prático importante: períodos de áudio muito pequenos, adequados ao
desktop, podem causar underrun e estalos no Switch; o port usa um buffer host
mais profundo e aguarda PCM suficiente antes de iniciar o dispositivo.

Aplicação no port:

- manter mídia fora do NRO e validar a presença antes do boot do jogo;
- medir underruns no Eden, não apenas confirmar que o mixer abriu;
- separar o período de mistura do tick de gameplay e oferecer uma margem
  configurável para áudio.

### [Thorhax/Sonic-R-NX-Modern](https://github.com/Thorhax/Sonic-R-NX-Modern)

É outro caso de código decompilado/reconstruído levado a `devkitA64`, `libnx`
e SDL2, com os dados do jogo instalados separadamente no SD. A organização
mostra o valor de manter a camada de plataforma e o código de jogo distinguíveis
mesmo quando o alvo principal é o Switch.

Aplicação no port:

- documentar o layout de SD e os erros de mídia como parte do contrato de
  execução;
- manter o Makefile dependente de `sdl2-config`, mas evitar que SDL apareça na
  API da simulação de entidades;
- tratar o NRO como um executável fino e o diretório `assets/` como um pacote
  verificável.

## Decisões para o roadmap

| Prioridade | Entrega | Critério de aceite |
| --- | --- | --- |
| P0 | CI de ferramentas e contratos binários | testes Python e self-test passam sem ROM/toolchain |
| P1 | Manifesto de conteúdo por fase | cada objeto exportado tem sprite/papel ou motivo explícito de ausência |
| P1 | Estado de entidade formal | item, porta, inimigo e gatilho têm estados e transições, sem efeitos no render |
| P2 | Replay/captura determinística | mesma entrada produz o mesmo estado final em duas execuções |
| P2 | Separação da simulação | `update` não depende de `SDL_Renderer` nem de ticks de desenho |
| P3 | Harness headless no host | smoke test de boot, carga de fase, interação e transição sem Eden |

## Limites das referências

`TheLostVikingsTools` e `akaWolf/LostVikings` são principalmente referências
da versão DOS do primeiro jogo. Eles ajudam em pipeline, VM e testes, mas não
validam automaticamente a semântica da ROM SNES de *Lost Vikings 2*. Toda
conclusão de comportamento continua precisando de evidência da ROM, dos dados
convertidos e de uma verificação visual no Eden quando a mudança atingir o
runtime.

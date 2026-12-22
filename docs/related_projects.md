# Projetos comparáveis e decisões de engenharia

Pesquisa realizada em dezembro de 2026, focada em reimplementações de jogos
clássicos, engenharia reversa de formatos e ports multiplataforma. Nenhum dos
projetos abaixo é fonte de assets para este repositório; os links servem como
referência técnica.

## Referências mais próximas

### Projetos encontrados especificamente para *Lost Vikings 2*

Os três repositórios abaixo são úteis como comparação de organização, mas não
fornecem a semântica original da ROM nem a VM de entidades:

- [`rebesian/Lost_Vikings_2_copy`](https://github.com/rebesian/Lost_Vikings_2_copy):
  remake em C++ com classes por personagem, HUD e estados de natação;
- [`procendp/TheLostVikings2`](https://github.com/procendp/TheLostVikings2):
  remake em C++ organizado em diretórios de código, imagens e conteúdo;
- [`Last-Minute-Creations/AmiVikings2`](https://github.com/Last-Minute-Creations/AmiVikings2):
  referência clean-room já usada pelo pipeline para nomes e estruturas da
  família de jogos.

Regra de uso: os dois primeiros podem inspirar decomposição de classes, mas
nenhum comportamento será promovido para “confirmado” sem evidência da ROM ou
de uma execução do original.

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

### [snesrev/zelda3](https://github.com/snesrev/zelda3)

Este é o paralelo mais próximo em plataforma e origem: uma reimplementação de
um jogo SNES em C, com extração de recursos a partir da ROM, execução até o fim
e uma opção que roda o código original ao lado da implementação nova para
comparar o estado da RAM a cada frame. O projeto também possui alvo de Switch.

Aplicação no port:

- o manifesto de entidades deve ser um contrato de conteúdo, não apenas uma
  lista auxiliar do exportador;
- os testes de host podem validar parsing e dependências, enquanto uma futura
  captura de estado compara a simulação em pontos fixos;
- a ROM deve ser necessária apenas para a etapa de extração, nunca no runtime
  do NRO.

## Referências de MVE

Quando o demo DOS MVE voltar ao escopo, há implementações públicas que podem
servir como oráculos de formato ou conversores host:

- [`DescentNetwork/libmve-lgpl2.1`](https://github.com/DescentNetwork/libmve-lgpl2.1),
  decoder C sob LGPL-2.1;
- [`btigi/iiSingleMve`](https://github.com/btigi/iiSingleMve), biblioteca C#
  com leitura/escrita de MVE;
- [`FalloutBoy2099/MveTools`](https://github.com/FalloutBoy2099/MveTools),
  ferramentas .NET para inspeção/conversão.

Esses projetos não devem ser incorporados ao NRO sem revisão de licença e de
compatibilidade. O decodificador `VBV1` próprio continua sendo o caminho
principal para o intro; as bibliotecas MVE ficam como apoio para
`TRAILER.SFA`/demo e validação cruzada.

### [OpenRCT2/OpenRCT2](https://github.com/OpenRCT2/OpenRCT2)

É uma reimplementação grande que exige os arquivos originais para jogar,
mantém testes no próprio repositório e separa dados, engine, ferramentas e
documentação em diretórios distintos. O padrão de contribuição também favorece
branches/PRs e comentários explícitos quando o comportamento foi alterado em
relação ao original.

Aplicação no port:

- usar o manifesto por fase para tornar ausências de sprites visíveis e
  revisáveis;
- manter uma trilha de “comportamento confirmado”, “hipótese” e “divergência
  intencional” nos dados de RE;
- ampliar a CI em camadas, sem bloquear mudanças de ferramentas pela ausência
  de ROM ou toolchain proprietários.

## Decisões para o roadmap

| Prioridade | Entrega | Critério de aceite |
| --- | --- | --- |
| P0 | CI de ferramentas e contratos binários | testes Python e física host-side passam sem ROM/toolchain proprietário |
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

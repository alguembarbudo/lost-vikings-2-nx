# Engenharia reversa das entidades

Notas sobre os objetos do LV2: inimigos, vikings, itens, portas, gatilhos e
caixas de dica. Os campos abaixo foram reinterpretados à luz da implementação
independente AmiVikings2, que documenta o mesmo formato de nível SNES.

## SNES: lista de objetos do nível

A lista fica no asset `level_..._defs`, depois dos quatro campos desconhecidos
do cabeçalho, e termina quando `x = -1`. Cada registro contém sete palavras
little-endian (14 bytes):

`x (i16), y (i16), center_x (i16), center_y (i16), kind (u16), param1 (u16), param2 (u16)`.

**Correção importante:** `center_x/center_y` não são largura/altura; e
`kind/param1/param2` não são `f5/f6/f7` com o significado que este documento
atribuía anteriormente. A implementação AmiVikings2 nomeia os mesmos campos
`wX, wY, wCenterX, wCenterY, uwEntityKind, uwParam1, uwParam2` em
[level_def.hpp](https://github.com/Last-Minute-Creations/AmiVikings2/blob/main/deps/lv2/inc/lv2/level/level_def.hpp).

### Evidência concreta

O dossiê [tech_info.md do AmiVikings2](https://github.com/Last-Minute-Creations/AmiVikings2/blob/main/doc/tech_info.md)
transcreve registros do nível STRT:

| Objeto | x/y | center_x/y | kind | param1 | param2 |
|---|---:|---:|---:|---:|---:|
| Erik | 80 / -128 | 16 / 16 | 0 | 0x0827 (2087) | 1 |
| Baelog | 48 / -128 | 16 / 16 | 1 | 0x082D (2093) | 1 |
| Olaf | 16 / -128 | 16 / 16 | 2 | 0x082F (2095) | 1 |
| Help / InfoBox | 128 / 104 | 8 / 8 | 0x001F (31) | 0x0024 (36) | 0x0106 (262) |

A implementação de [entity_info_box.cpp](https://github.com/Last-Minute-Creations/AmiVikings2/blob/main/src/game/entity/entity_info_box.cpp)
recebe `param1` e `param2` separadamente, cria uma caixa 16x16 posicionada a
partir de `x-center_x, y-center_y` e guarda o segundo parâmetro como
`uwDialogueId`. Isso confirma, ao menos para esse tipo de objeto, que o
identificador de diálogo está em `param2`, não no campo `kind`.

A enumeração interna `tEntityKind` do AmiVikings2 (Erik=1, Baelog=2, Olaf=3, InfoBox=8) não corresponde diretamente aos valores brutos `kind` do exemplo STRT (0/1/2/31). O próprio projeto cria essas entidades manualmente em `state_game.cpp`; portanto, não se deve tratar o `kind` bruto como esse enum. O AmiVikings2 é uma implementação independente da versão SNES e ainda marca
o carregamento genérico de entidades a partir dos níveis como pendente. Seus
arquivos de formato e o exemplo STRT, porém, fornecem evidência direta para a
interpretação dos sete campos. A leitura de todos os tipos ainda precisa ser
validada com os dados locais.

### Mapeamento atual (com níveis de confiança)

- `kind = 0/1/2` nos registros STRT acompanha a ordem Erik/Baelog/Olaf; isso ainda é uma correlação observada, não prova de que `kind` seja um enum global de classes.
- `param1 = 2087/2093/2095` acompanha os registros dos três vikings e seus assets pré-carregados; o uso exato desses parâmetros pelo jogo original ainda não foi confirmado.
- `param1 = 36` aparece no exemplo documentado de InfoBox; nesse registro,
  `param2 = 262` é o identificador do diálogo.
- `param1 = 2091` (Scorch), `2153` (Fang), `2088` (marcador associado a
  `enemy_poof`), `2096` (tela de senha), `2080/2081/2083` (continue/game
  over) e `2071` (cutscene) continuam sendo associações observadas com
  gráficos/telas pré-carregados. Não devem ser tratados como IDs globais de
  classe sem mapear primeiro o campo `kind`.
- Os 47 valores distintos anteriormente contados em `f6` são valores de
  `param1`, não prova de 47 classes de entidade.
- A hipótese anterior de que `f5` era índice de texto foi descartada como
  interpretação geral. A coincidência de valores `kind` com a faixa de
  índices de `TXT2` não é evidência de vínculo com diálogo.

- Um cruzamento separado dos 1718 objetos com os assets gráficos pré-carregados
  encontrou coocorrência consistente entre determinados valores de `kind` e
  famílias visuais/animações. Isso sugere que `kind` participa da seleção da
  aparência, não da seleção de texto. A tabela empírica abaixo ainda não prova
  que o valor seja um índice direto de sprite: pode ser uma chave de entidade
  resolvida por uma tabela intermediária.

### Correlação empírica `kind -> asset`

| `kind` | Asset/família que coocorre |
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
| 52 | `enemy_skeleton` |
| 53 | `enemy_vamp` |
| 69 | `enemy_wizard` |
| 86, 87 | `enemy_pirate` |
| 117 | `enemy_robot` |
| 120 | `enemy_xeno` |
| 3 | `frames_fang` |

O modelo de trabalho passa a separar duas dimensões:

- `kind`: provável seletor/chave da aparência ou animação, conforme as
  coocorrências acima;
- `param1`: provável classe/identificador do objeto ou comportamento. O
  valor 36 acompanha o Help/InfoBox de STRT; 2087/2093/2095 acompanham os
  marcadores de spawn dos vikings. O mapa global ainda não existe;
- `param2`: parâmetro específico da classe; a auditoria dos 47 níveis
  demonstrou codificações diferentes por `kind`. Não existe interpretação
  global como ID de texto nem como bitfield.

**Ponto ainda inconsistente no motor:** `strip_for_param1()` atualmente usa
2087/2093/2095 para escolher as tiras de Erik/Baelog/Olaf, enquanto a hipótese
nova atribui a escolha visual a `kind`. Isso não está resolvido. A seleção de
sprite desses marcadores permanece provisória e não deve ser usada como prova
da semântica global de `param1` ou `kind`. Antes de alterar esse caminho,
precisamos cruzar também os registros de spawn com a tabela visual completa e
validar o resultado no Eden.

A referência AmiVikings2 nomeia o campo bruto como `uwEntityKind` e possui
uma enumeração interna própria. Portanto, a associação visual acima deve ser
tratada como evidência do conjunto de dados deste port, não como prova de que
o campo seja literalmente um índice de sprite em todos os tipos de entidade.
Em particular, não inferir `kind -> comportamento` apenas pelo nome do campo.


### Campo `param2`: codificação dependente de `kind`

A auditoria local dos 47 níveis contou 565 candidatos `param1=36`:
400 têm byte baixo apontando para texto não vazio, 156 têm byte baixo zero
e 9 apontam para entradas vazias. O agrupamento por `kind` demonstra que
não existe uma regra universal `param2 & 0xFF`.

| `kind` | Amostra local | Interpretação atual |
|---:|---|---|
| 29 | 82 objetos; IDs 1..40, byte alto zero | IDs de texto puros |
| 30 | 32 objetos; IDs 1..40, byte alto zero | IDs de texto puros |
| 21 / 24 | IDs em potências de dois | provável bitmask; não abrir texto |
| 31 | inclui Help STRT `0x0106` | byte baixo 6 corresponde à mensagem do Help |
| 36 | 68 objetos; IDs pares 4..80 e byte alto variável | codificação desconhecida |

Os cinco exemplos de referência (6, 24, 10, 36 e 78) continuam conferindo
com os textos observados. Contudo, só `0x0106 -> cadeia 0x106 -> mensagem 6`
é diretamente confirmado pelo dispatcher AmiVikings2; os outros quatro são
correspondências de conteúdo, não prova do mecanismo de runtime.

**Regra conservadora no motor:** só interpretar como texto candidatos com
`param1=36` e `kind=29/30/31`. Para 29/30, usar o valor integral de
`param2` (byte alto observado como zero); para 31, usar o byte baixo. Os
kinds 21/24, 36 e todos os demais não são convertidos em IDs de texto.
Os 156 valores com byte baixo zero e as 9 entradas vazias também não abrem
diálogo. O significado dos outros padrões continua em investigação.

A ferramenta `tools/audit_snes_object_param2.py` foi executada localmente
pelo usuário contra os 47 níveis. O relatório e os metadados derivados da
ROM permanecem locais e não foram enviados ao repositório.

### Alteração aplicada no motor

- A estrutura interna chama os campos de `kind`, `param1` e `param2`, mantendo
  o layout binário LVM2 inalterado.
- A seleção de texto exige `param1=36` e usa a regra específica por `kind`:
  `kind=29/30` consulta o `param2` integral; `kind=31` consulta o byte baixo.
  Outros kinds não abrem diálogo. Essa é uma whitelist empírica e provisória,
  não uma tabela completa de entidades.
- A busca da caixa próxima e a abertura do diálogo compartilham a mesma
  função de decodificação, evitando que seleção e confirmação discordem.
- O log mantém os dois bytes de `param2` para auditoria; o overlay de
  depuração mostra `kind/param1/param2` e usa os deslocamentos centrais para
  desenhar a caixa aproximada.
- A identificação visual dos spawns permanece provisória; as coocorrências
  `kind -> família visual` não provam que `kind` seja índice direto de sprite.

A posição exata dos vikings no motor continua provisória. No STRT, os três registros têm `y=-128`; o motor atual ainda os ignora por coordenada negativa e usa o spawn genérico. A semântica dessa coordenada e a âncora correta precisam ser confirmadas antes de remover o filtro. O AmiVikings2 usa `uwPosX/uwPosY` diretamente ao criar o viking, mas não implementa o carregamento genérico dessa lista.

### Texto, voz e turnos de diálogo (versão DOS)

A auditoria local dos arquivos SPEECH/*.WAV encontrou a convenção
<id_texto><personagens>.WAV: o prefixo numérico se relaciona ao índice do
texto e o sufixo identifica um ou mais falantes. O inventário relatado cobre
445 dos 478 textos extraídos; 33 não têm voz correspondente identificada.

| Sufixo | Falante |
|---|---|
| B/E/F/O/S | os cinco personagens jogáveis |
| N | narrador |
| T | Tomator |
| G | Gypsy |
| TM/SO/TR/DA | outros personagens |

A sequência de IDs 261–263 foi identificada como exemplo de conversa com
alternância de falantes ("I'm rubber..." / "Does not!" / "Does too!").
Isso oferece um caminho para reconstruir turnos: cruzar índice de texto,
arquivo de voz e identidade do falante; depois agrupar sequências candidatas.
Não inferir diálogo apenas por IDs adjacentes: confirmar também coerência
textual, alternância de personagens e, quando possível, gatilho/nível de
origem. Preservar o sufixo de personagens no modelo de áudio, em vez de
reduzir cada ID a um único WAV sem verificar se há múltiplas variantes.

Esses números e exemplos são resultados da auditoria local relatada pelo
usuário/OpenCode. WAVs, tabelas derivadas e relatórios da instalação privada
não foram commitados.

### Refinamento das hipóteses de param2

A auditoria adicional relatada para os 68 objetos kind=36 observou que
todos os bytes baixos são pares. Isso reforça que esse campo não deve ser
interpretado como ID simples de texto. Uma hipótese em aberto é que os dois
bytes codifiquem subcampos (por exemplo, animação e quadro), mas não há
evidência suficiente para nomeá-los ou implementar essa leitura.

Para kind=21/24, os valores observados são potências de dois isoladas
(1, 2, 4, 8, ... 0x8000); quando um bit do byte alto está setado, o byte
baixo é zero. O padrão é compatível com flags/capacidades, e não com IDs de
texto. Ainda é necessário identificar o significado de cada bit e confirmar
se os dois kinds compartilham a mesma enumeração.

Não usar a estimativa 2^-68 como prova estatística sem definir um modelo
nulo para a distribuição dos valores. A conclusão operacional segura é
empírica: todos os 68 casos observados têm byte baixo par e, portanto, a
hipótese de ID simples de texto deve permanecer desabilitada.

### Auditoria completa: `param1` nos 47 níveis

Auditoria local relatada pelo usuário/OpenCode sobre **1718 objetos**, **47
valores distintos de `param1`** e **245 pares (`param1`, `kind`)**.
Os CSVs e o relatório detalhado permanecem privados em `build/analysis/`;
nenhum dado derivado da ROM foi publicado no GitHub.

**Correção metodológica:** a unidade para avaliar coocorrência é cada
`kind` dentro de um `param1`. Quando um `param1` contém vários kinds,
todos eles precisam concordar com o mesmo asset para que a associação visual
possa ser considerada evidência forte. Não basta escolher o asset mais
frequente isoladamente para o grupo inteiro. O limiar **n >= 3** refere-se
ao número de níveis que sustentam o asset daquele `kind`, não à quantidade
de objetos do `param1`. A coluna `asset_agreement` mede a concordância
entre kinds; por exemplo, `param1=34` tem apenas **5% (2/38 kinds)** de
concordância. Isso explica por que valores com muitos objetos e asset top
aparentemente dominante não são automaticamente fortes.

Classificação corrigida:

- **Confirmado por referência/código (4):** `36` (InfoBox) e
  `2087/2093/2095` (marcadores de spawn de Erik/Baelog/Olaf).
- **Evidência forte (2):** `42` e `104`; ambos têm apenas um `kind`.
  Os assets observados são `enemy_pirate` e `enemy_robot`, respectivamente.
- **Hipótese (33):** associação ainda não confirmada por referência/código.
  Inclui correlações de asset que não passam pelo requisito de concordância
  de todos os kinds, bem como associações textuais.
- **Desconhecido (8):** `162, 2083, 2071, 2081, 2096, 2145, 2080, 2147`.
  Não atribuir classe nem implementar handler com base nesses dados.

#### Confirmados

| `param1` | Objetos | Níveis | `kind` distintos | Evidência |
|---:|---:|---:|---:|---|
| 36 | 565 | 34 | 34 | InfoBox; `entity_info_box.cpp` |
| 2095 | 34 | 27 | 6 | Spawn de Olaf; `tech_info.md` |
| 2087 | 23 | 23 | 3 | Spawn de Erik; `tech_info.md` |
| 2093 | 22 | 22 | 2 | Spawn de Baelog; `tech_info.md` |

A confirmação de `param1=36` é específica ao InfoBox documentado; não
significa que todo registro com esse valor tenha comportamento inteiramente
decodificado.

#### Evidência forte: concordância entre kinds

| `param1` | Objetos | Níveis | `kind` distintos | Asset observado |
|---:|---:|---:|---:|---|
| 42 | 3 | 2 | 2 | `enemy_pirate` |
| 104 | 3 | 3 | 1 | `enemy_robot` |

A auditoria revisada verificou concordância de asset entre todos os kinds
para ambos os valores. O limiar de níveis é avaliado por kind, não pela
contagem total de objetos do param1.

#### Hipóteses (33)

`34, 98, 0, 41, 43, 32, 2088, 100, 33, 37, 35, 40, 45, 2048, 2159,
46, 39, 107, 2091, 164, 47, 99, 2151, 2157, 2089, 2153, 2082, 101,
97, 105, 2155, 103, 109`.

Categorias e assets top do relatório são pistas para investigação, não
provas de identidade, classe ou comportamento. A presença de um asset top
em 100% dos objetos agregados não basta: os kinds do mesmo `param1` podem
apontar para assets diferentes.

#### Textos e dependência de `kind`

Nos grupos `kind=29/30`, três valores de `param1` aparecem associados a
múltiplos textos. Vinte e oito textos aparecem associados a mais de um
`param1`; por exemplo, “PRESS 'B' TO JUMP” aparece em `param1=32` e
`param1=36`. Logo, `param1` sozinho não identifica univocamente o texto:
preservar o par `(param1, kind)` e, quando aplicável, `param2`.

#### Limites que permanecem

- Coocorrência de asset não prova identidade de entidade nem comportamento.
  Assets genéricos/compartilhados podem aparecer em vários kinds.
- Os 8 valores desconhecidos permanecem desconhecidos; CSVs completos,
  evidências por ocorrência e relatórios continuam apenas em
  `build/analysis/` no ambiente local.
- `kind=36` e `kind=21/24` continuam sem interpretação de `param2`.
- Sequências longas de texto (por exemplo 204–383) não demonstram uma
  conversa única; o gatilho de cada fala permanece desconhecido.
- A auditoria é análise de metadados dos níveis, não validação de runtime.
  Nenhum handler foi implementado ou validado no Eden com base nesses dados.

#### Próxima investigação

1. Cruzar os 245 pares `(param1, kind)`, preservando concordância por kind
   e procurando contraexemplos.
2. Inspecionar as tabelas candidatas de 43 entradas em `LOSTV95.EXE` e
   seguir referências para handlers.
3. Separar seleção visual/animação de despacho de comportamento.
4. Manter os quatro casos confirmados no escopo exato da evidência disponível.
5. Só depois propor handlers mínimos e validar spawn/posicionamento no Eden.

A auditoria não alterou o engine. Os CSVs, script e relatório derivados de
ROM/instalação privada não foram commitados nem enviados ao repositório.

## Colisão (tilemap SNES)

`attr = v >> 10` no tilemap de frente:

- `0x01`: chão plano;
- `0x30`.. `0x35`: rampas (tabela de altura por x);
- `0x10`, `0x03`, `0x20`, `0x0C`: aparecem nos mapas, mas ainda sem semântica
  confirmada.

## Buscas já feitas

- Uma tabela indexada pelos valores altos de `param1` (antes chamados
  `f6`) não foi confirmada por varreduras com strides 2..32.
- Uma tabela de ponteiros para código com cerca de 2160 entradas não produziu
  uma dispatch table convincente.
- Nomes de criaturas nos executáveis DOS aparecem apenas em strings de diálogo.
- O AmiVikings2 implementa algumas entidades manualmente, mas ainda não carrega
  a lista completa de entidades do arquivo de nível.
- O projeto do LV1 encontrado na máquina usa outra engine e não é transplantável.

## Revisão do uso de `center_x/center_y` no port

A implementação de referência confirma um caso concreto de geometria:
`entityInfoBoxCreate()` inicializa o InfoBox com dimensões fixas **16×16**
e posição superior esquerda `(x - center_x, y - center_y)`. Isso é
consistente com os campos como offsets de ancoragem, não como meia largura
e meia altura.

**Inconsistência encontrada no código atual do port (somente auditoria; não
corrigido nesta rodada):** em `engine/source/main.c`, os retângulos de
destaque de `g_near_box` e de depuração são construídos com origem
`(x-center_x, y-center_y)`, mas dimensões `(2*center_x, 2*center_y)`.
A origem coincide com a referência para o InfoBox; as dimensões não:
no Help STRT, `center_x=center_y=8` faz o erro ficar visualmente oculto
porque resulta em 16×16, mas não autoriza generalizar a fórmula para outros
offsets. Para o InfoBox, a geometria comprovada é 16×16. Para os demais
kinds, não desenhar caixas com dimensões inferidas desses offsets sem
evidência específica.

A rotina `players_spawn()` também calcula a posição do jogador com uma
fórmula própria baseada nos offsets. Porém, a referência
`entityVikingCreate()` atribui `uwPosX/uwPosY` diretamente à posição do
Viking e não usa `uwCenterX/uwCenterY`. Portanto, a fórmula atual do port
(`x + center_x/2 - PLAYER_W/2`, `y + center_y - PLAYER_H`) não é sustentada
pela referência e deve ser removida quando o fluxo de spawn for corrigido.
Os três marcadores STRT têm `y=-128` e são explicitamente ignorados pelo
port; a transformação/semântica dessa coordenada continua sem validação.
Não extrapolar a geometria do InfoBox para os vikings. Nenhuma alteração no
engine foi feita nesta revisão.

## DOS

- `.LVL` = container `DATA` com diretório nomeado no fim: `MAPD` (mapa),
  `MOBD` (objetos móveis), `CPLC` (paleta), `BOXD`, `RECD`.
- `MOBD` aponta para estruturas encadeadas com
  `[8 B][u32 1][u32 próximo]` em blocos de 0x30C bytes.
- `LOSTV.EXE` tem as strings `dosMAPD`, `lvLoadLevel(%s) failed`,
  `CRETIN says, 'This object has me stumped boss'.` e
  `XXXGET_OBJECT_MAP` - nomes internos do sistema de objetos.
- `LOSTV95.EXE`: quatro sequências de 43 entradas inicialmente confundidas
  com tabelas de ponteiros para `.text` não têm referências no PE, nem
  absolutas nem relativas à base; a regularidade sugere sequências de código,
  não uma tabela indexada de handlers. A hipótese dessas quatro tabelas como
  dispatchers estática foi descartada.
- `LOSTV.EXE`: as strings `MOBD`, `CPLC` e `dosMAPD` estão em uma área
  alinhada de nomes de recursos/opções do loader. O cruzamento das 78
  relocações MZ, examinando os dois candidatos de palavra adjacente por
  entrada, não encontrou alvos a menos de 0x100 bytes de nenhum dos três
  marcadores; nenhum alvo de relocação era inválido. Não há evidência de
  ponteiro far convencional ligando as relocações àquela região. Isso
  enfraquece/descarta a hipótese específica de que esses marcadores ou a
  região próxima sejam uma tabela de handlers; não prova ausência de todo
  dispatcher estático em qualquer outra região do executável.

## Próximos passos

1. Investigar as codificações ainda desconhecidas de `kind=21/24` e
   `kind=36`, sem presumir que sejam diálogos ou bitmasks universais.
2. Confirmar se `param1=36` é discriminador geral de InfoBox ou apenas uma
   correlação observada em parte dos níveis.
3. Não investir mais na hipótese das quatro sequências como dispatchers;
   priorizar rastreamento dinâmico ou desassemblagem do leitor 65816.
4. Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
5. Implementar inimigos, itens, portas, objetivos e habilidades por viking.
6. Codificar áudio para formato compacto adequado ao port.


## Auditoria da referência AmiVikings2: limite do dispatcher

Revisão direta do código-fonte público `Last-Minute-Creations/AmiVikings2` (branch `main`) em 2026-12-22:

- `src/game/entity/entity.cpp` contém uma tabela estática `s_pEntityDefs` indexada pelo enum interno `tEntityKind`. Ela registra callbacks para Erik, Baelog, Olaf e InfoBox. Fang, Scorch, Platform e Block aparecem sem callbacks implementados.
- `src/game/entity/entity.hpp` define `tEntityKind` como enum próprio: Invalid=0, Erik=1, Baelog=2, Olaf=3, Fang=4, Scorch=5, Platform=6, Block=7, InfoBox=8. Esse enum não é uma tabela demonstrada de conversão dos valores brutos `kind` dos registros SNES.
- `src/game/state_game.cpp` instancia explicitamente os três vikings e um InfoBox por chamadas a `entityManagerSpawnEntity()`. O exemplo STRT é construído manualmente; não é carregado dos registros de objetos do arquivo.
- O `TODO` do AmiVikings2 ainda marca “Load entities from file in game” como pendente. Portanto, a referência não implementa o caminho necessário para mapear os sete campos brutos do nível a `s_pEntityDefs`.

### Consequência para o port

AmiVikings2 confirma detalhes de implementação de entidades específicas já instanciadas manualmente (notavelmente InfoBox e vikings), mas **não fornece o dispatcher SNES nem uma regra `raw kind/param1/param2 -> tEntityKind`. A tabela `s_pEntityDefs` só descreve o enum interno do projeto de referência. Não usar seus índices como tradução dos valores brutos do port.

A evidência útil permanece delimitada:
- InfoBox: callback e uso de `param2` como `uwDialogueId` confirmados pelo código de `entity_info_box.cpp`.
- Vikings: a referência tem callbacks separados para Erik/Baelog/Olaf e `entityVikingCreate()` usa `uwPosX/uwPosY` diretamente; isso não explica por que os marcadores STRT usam `y=-128`.
- Demais kinds/objetos: sem mapeamento de arquivo para entidade na referência. Coocorrências com assets continuam evidência empírica, não dispatcher.

Próximo passo de engenharia reversa: obter o caminho de carregamento/dispatch do executável original (LOSTV.EXE, LOSTV95.EXE ou leitor de listas de objetos SNES), ou uma observação dinâmica equivalente. Não implementar handlers com base no enum interno do AmiVikings2.

## Nova evidência do dispatcher SNES (2026-12-22; análise local em andamento)

O usuário/OpenCode reportou uma nova sequência na região ROM 0x492A–0x4966:

- Em 0x492A, STX $003E, seguido por STZ $0378 e LDA $0DDF,X.
- Em 0x4966, JSR ($E06C,X) — chamada indireta indexada por X, candidata a despacho por tabela.
- O índice/valor usado no caminho parece ser obtido por meio de ponteiros por entidade em $0DB7/$0E07; a extração da tabela em $E06C e o cross-reference completo ainda estão em andamento.

**Classificação atual:** evidência forte de que existe um caminho de despacho indireto nessa região, desde que os limites de instrução e o fluxo local sejam confirmados. Ainda não está demonstrado que $E06C contenha exatamente 256 handlers, nem que o índice corresponda diretamente a kind, param1 ou a um ID de entidade. A descoberta não contradiz a busca anterior de zero opcodes indiretos no subgrafo alcançável 80:915F..F779: 0x492A–0x4966 fica fora daquela região analisada.

### Hipótese de trabalho e verificações pendentes

A sequência sugere que $003E preserva o valor de X usado no processamento de uma entidade, enquanto $0DDF,X consulta metadados/flags associados ao mesmo seletor. O despacho em $E06C pode então selecionar uma rotina por uma chave carregada via $0DB7/$0E07. Isso ainda é hipótese: precisamos confirmar a largura e o domínio de X, a origem exata do índice, o stride dos ponteiros, o número real de entradas válidas, os destinos e se cada destino é código executável.

Próxima evidência necessária: tabela de $E06C com limites comprovados, xref de $003E, contexto completo de 0x492A–0x4966, destinos efetivos e ligação (ou ausência dela) com os registros SNES de sete words. Nenhum handler deve ser implementado com base apenas nesta sequência.
## Dispatcher de bytecode confirmado em 0x4966 (2026-12-22; evidência local OpenCode)

Atualização do relato inicial: a sequência completa reportada em `0x495B` é `LDY #$0000; LDA [$64],Y; INY; AND #$00FF; ASL A; TAX; JSR ($E06C,X)`. O imediato de 16 bits em `LDY` demonstra X=16 no ponto; o imediato de 16 bits em `AND` demonstra M=16. O byte lido do script é reduzido a 0..255, dobrado para offset 0..510 e usado para selecionar uma palavra na tabela.

A tabela reportada ocupa `$80:E06C..$80:E26B` (256 palavras u16, 512 bytes). OpenCode relata 232 entradas válidas e 232 destinos distintos entre `$80:8D1A..$80:FA52`; os 24 slots restantes ainda precisam de classificação. Handlers amostrados (0 e 31) leem operandos do script por `[$64],Y` e modificam dados indexados por `$3E`, o que sustenta a interpretação como dispatcher de bytecode.

**Correção técnica importante:** a primeira revisão do ChatGPT classificou incorretamente a tabela de `JSR (abs,X)` como Bank 0. A caveat 7.9 do datasheet oficial WDC W65C816S, p. 51, afirma que `JMP (a,x)` e `JSR (a,x)` usam o Program Bank para a tabela indireta; Bank 0 é para `JMP (a)`/`JML (a)`. Logo, a tabela deste caso está no PBR atual (LoROM `$80:E06C`), e o destino de 16 bits permanece no mesmo PBR. Fonte: https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf

A sequência confirma dispatch por opcode do script; ainda não demonstra que o opcode seja `kind` ou `param1`. A ligação do script aos registros de nível e a inicialização de `$0DB7/$0E07` permanecem abertas. `STX $3E` em `0x492A` é Direct Page; sua largura depende do X flag naquele bloco e o endereço efetivo depende de D (é `$003E` somente se D=0). Não inferir estado de 0x495B para 0x492A sem fluxo/estado contínuo demonstrado.

Próximos passos: classificar os 24 slots não válidos; validar limites e convenções dos handlers; seguir a inicialização dos ponteiros de script; rastrear a origem do byte de opcode e provar a ligação com os objetos do nível.

## Refinamento do dispatcher de bytecode SNES (2026-12-22)

A análise local mais recente de OpenCode classifica a tabela `$80:E06C..$80:E26B` como 256 palavras u16: 232 valores levam a 232 destinos distintos no banco $80; 24 valores não foram validados como destinos de handler nesse banco. Um dos 24 é `$0000`; os outros 23 incluem valores em faixas semelhantes a RAM e ROM, mas não há evidência suficiente para lhes atribuir semântica.

**Terminologia conservadora:** os 24 são *slots sem handler válido identificado*, não “opcodes não implementados” confirmados. Podem ser sentinelas, slots reservados, entradas inválidas ou dados. A classificação exige rastrear usos e condições de seleção.

Dos 232 destinos, 162 são precedidos por uma instrução terminadora (RTS/RTL/RTI/BRA/JMP/JML), enquanto 70 não são. Esse critério é apenas evidência de fronteira: não prova sozinho que um destino seja início de handler. A validação deve considerar o CFG, referências de entrada, compartilhamento de código e fluxo que pode saltar para dentro de blocos.

A amostra de famílias de primeiro opcode reportada por OpenCode é: `B7` (61 destinos), `20` (61), `A6` (32), `F4` (26), `98` (8) e `A5` (6). Isso sugere handlers com convenções diferentes; não se deve agrupar apenas pelo primeiro byte. O agrupamento útil precisa considerar consumo de operandos, avanço de Y, alterações em `$64..$66`, `$3E`, `$7A`, stack e chamadas/saltos.

### Modelo de execução mais provável

O despacho em 0x4966 é por **opcode de script**, não por `kind` diretamente: o byte em `[$64],Y` é limitado a 0..255, multiplicado por dois e usado como offset na tabela de ponteiros. Os handlers amostrados leem operandos do mesmo script e modificam estado indexado por `$3E`. A hipótese mais forte é um interpretador com cursor de script por entidade, mas a associação entre `$0DB7/$0E07`, `$64..$66` e registros STRT ainda precisa ser localizada.

### Próximos passos discriminantes

1. Identificar handlers que mudam `$64..$66` ou Y de modo não linear; podem implementar saltos, chamadas ou troca de script.
2. Reconstruir as convenções de entrada/saída e agrupar handlers por efeitos e operandos, não só pelo primeiro opcode.
3. Seguir escritores de `$0DB7/$0E07` e a preparação de `$64..$66` até a rotina que associa script e entidade.
4. Completar o xref de DP para `$3E` com estado E/M/X/D rastreado no fluxo; `STX $3E` pode gravar dois bytes e o endereço efetivo é D+$3E.
5. Manter separados o dispatcher de bytecode e o carregamento dos registros de sete words até que o elo entre eles seja demonstrado.

A suíte automatizada do disassembler passou no GitHub Actions run #21 (workflow “65C816 disassembler tests”) para o commit `b6d1ef1ec2a0b1cad03f61929c7cde08c5320d2f`. Isso valida os testes da ferramenta, não a análise local da ROM.


## Cadeia parcial de ponteiro de script no banco $82 (2026-12-22; evidência local OpenCode)

A atualização mais recente da investigação local acrescenta uma ligação concreta
entre a rotina de preparação e o interpretador:

- Em `0x7541` (`$80:D541`), a sequência reportada é
  `JSR $915F; CLC; ADC #$8000; STA $26; LDA #$0082; STA $28; RTS`.
  O ponteiro longo `$26/$27/$28` é montado com banco `$82` e offset derivado
  do retorno de `$915F`, acrescido de `$8000`.
- Em `0x4949..0x494E`, `LDY #$0003; LDA [$26],Y; STA $0DB7,X` copia
  o word no deslocamento +3 do registro apontado por `$26` para
  `$0DB7/$0DB8`.
- Em `0x492F..0x4934`, `LDA $0DDF,X; STA $66` coloca o byte de
  `$0DDF,X` no byte de banco do ponteiro de script `$64..$66`.
  O teste `BEQ` no caminho espacial é compatível com banco zero significando
  ausência de script, mas essa interpretação ainda precisa ser confirmada
  contra todos os escritores/consumidores.
- Em `0x4934..0x4944`, a condição baseada em `$100F,X & $0200` decide
  se consulta `$1177,X`; o bit de sinal de `$1177,X` encerra o script
  daquela entidade.

Modelo parcial atualizado:

```
seleção de registro -> $26/$28 (banco $82, origem via $915F)
                  -> [$26]+3 -> $0DB7/$0DB8 (offset)
                  -> $0DDF,X -> $66 (banco)
                  -> $64..$66 -> leitura de opcode -> JSR ($E06C,X)
```

O elo inicial (quem seleciona o registro e prepara `$26/$28`) e a origem
dos valores gravados em `$0DDF` ainda não foram demonstrados. Portanto,
não afirmar ainda que o offset +3 ou o banco sejam campos diretos do registro
STRT de sete words.

### Correção sobre os destinos da tabela

A tabela de dispatch aceita endereços que não são necessariamente limites
independentes de função. A análise corrigida encontrou compartilhamento de
cauda em `$C97B/$C97C` e entrada sobreposta em `$E990/$E992` (neste
último caso, o segundo destino começa em byte que também é operando da
instrução iniciada em `$E990`). Logo, a contagem de 232 destinos distintos
não equivale a 232 handlers independentes. A validação deve classificar
cada destino como início, cauda compartilhada, entrada sobreposta ou ainda
não resolvido.



## Atualização de xref: estado de script por entidade (2026-12-22; OpenCode)

Uma varredura de escritores acrescentou três usos distintos de $0DB7:

- 0x494E / $80:C94E: LDY #3; LDA [$26],Y; STA $0DB7,X — gravação no caminho de preparação do interpretador.
- 0x4973 / $80:C973: TYA; CLC; ADC $64; LDX $3E; STA $0DB7,X — grava a posição/cursor atualizado do script associado à entidade. Isso demonstra que o campo é mutável durante a execução e impede tratá-lo apenas como ponteiro inicial imutável.
- 0x76A3 / $80:D6A3: LDA [$26],Y; CLC; ADC #$0003; STA $0DB7,X; INY; INY; LDA [$26],Y; STA $0DDF,X — caminho de inicialização em bloco. Sem o contexto anterior, o valor inicial de Y e a semântica exata do campo lido em seguida ainda não estão provados.

Para $0DB8, não foi encontrado escritor direto; as gravações de 16 bits em $0DB7,X também escrevem o byte alto. Um aparente STZ $0DB8 em 0x3EC3B foi classificado pelo OpenCode como dado, não instrução.

Escritores de $0DDF reportados:
- STZ,X em 0x7030, 0x708C, 0x7093;
- STA,Y em 0x74DE;
- STA,X em 0x76AA, adjacente à inicialização de $0DB7 em 0x76A3.

A origem de $26/$28 também tem mais de um contexto: $80:D541 monta $82:(A+$8000) após JSR $915F; $80:8F17 restaura um ponteiro longo de argumentos na pilha e $80:8F3B percorre registros em passos de $2E. Portanto $26/$28 deve ser tratado como ponteiro/cursor temporário reutilizado, não como uma tabela fixa.

### Ressalvas da revisão Gemini incorporadas

- $0DDF,X -> $66 confirma o byte de banco no caminho observado, mas não prova que $64/$65 sejam preparados a partir do mesmo registro.
- [$26]+3 -> $0DB7 não prova que todo despacho de entidade use essa inicialização; podem existir caminhos alternativos.
- A cadeia ponta a ponta permanece hipótese de trabalho. Ainda faltam corpo/retorno de $915F, contexto de Y em $80:D6A3, escritores de $64/$65/$66 e associação do registro de origem à entidade.

Modelo de trabalho separado:
1. $26/$28: ponteiro/cursor temporário para registros.
2. $0DB7/$0DB8: estado de posição/cursor de script por entidade, inicializado e atualizado.
3. $0DDF: campo de banco consumido como $66 no caminho observado; escritores e semântica global ainda em investigação.



## Atualização crítica: multiplicador $915F e dois tipos de registro (2026-12-22; evidência local OpenCode)

A nova análise do OpenCode identifica que $80:915F usa o multiplicador de hardware do SNES:
- grava $98 em $4202 e $9C em $4203;
- lê o produto em $4216 e retorna em A.

No callsite $80:D541, $9C recebe $15 (21 decimal). A rotina soma $8000 ao resultado e monta $26/$28 com banco $82. Assim, nesse caminho específico, o ponteiro corresponde a **$82:(índice * 21 + $8000)**, compatível com uma tabela de registros de 21 bytes. Ainda falta localizar quem fornece o índice e demonstrar que estrutura esses registros representam.

Separadamente, o alocador espacial em $80:CC30 usa $98=$114F,Y e $9C=14; o resultado é somado ao X de campo e usado para gravar em $1AD0. A fórmula reportada é **$1AD0 + $114F[entidade] * 14 + X**, compatível com registros espaciais de 14 bytes. Isso não demonstra que o índice multiplicado por 21 em $D541 seja o mesmo índice de slot em $114F.

### Preparação do interpretador e estado auxiliar

- Em $80:C951..C954, o word em $0DB7,X é carregado para $64/$65 (M=16 segundo a decodificação reportada).
- O byte $66 é carregado separadamente de $0DDF,X. Portanto offset e banco são obtidos de arrays distintos no caminho observado; a origem e a consistência desses arrays em todos os caminhos ainda precisam ser verificadas.
- $0E07,X é copiado para $6A e restaurado mais adiante sem alteração no ciclo observado. O escritor efetivo adicional identificado é a entrada de dispatch em $C97C. Isso sustenta que seja estado persistente por entidade, mas o significado semântico não está estabelecido.

**Não colapsar os dois formatos:** há evidência para registros espaciais de 14 bytes indexados por $114F e, em outro caminho, registros de 21 bytes no banco $82. A igualdade entre os índices ou uma relação direta entre os formatos ainda não foi demonstrada.

### Próximas verificações discriminantes

1. Rastrear a origem do índice multiplicado por 21 em $D541.
2. Extrair registros reais de 21 bytes no banco $82 e comparar seus campos, especialmente +3, com $0DB7.
3. Provar ou refutar se esse índice corresponde a $114F[entidade], usando exemplos concretos.
4. Reconstruir Y e M no bloco $D6A3 e determinar a semântica do campo +3 e do word seguinte gravado em $0DDF.
5. Enumerar os handlers que leem/escrevem $0E07 e seus efeitos.
6. Identificar o significado de X nos campos do registro espacial e os escritores/consumidores dos 14 bytes.

Esses resultados são evidência local reportada pelo OpenCode; a ROM não foi reanalisada independentemente nesta atualização. Não implementar a ligação entre os dois formatos antes de demonstrá-la.


## Registros de 21 bytes no banco $82: revisão de offsets e possível ponteiro para $83 (2026-12-22)

O OpenCode publicou três registros de 21 bytes em $82:8000 (ROM 0x10000). A leitura little-endian do registro 0 é: +0..+2 = FE FF 01 (sem semântica confirmada); +3..+4 = 73 97 -> 0x9773; +5..+6 = 83 00 -> 0x0083; +7..+8 = 06 00; +9..+10 = 14 1C. Nos registros 1 e 2, o word em +3 é 0x807E e 0xBEA8, enquanto +5 continua 0x0083.

**Correção de interpretação:** os valores em +3 são offsets de 16 bits, não endereços completos no banco $82. Se o byte baixo do word em +5 for efetivamente o banco consumido por $66, os ponteiros candidatos seriam $83:9773, $83:807E e $83:BEA8. Isso é hipótese a testar: depende da largura M em $D6A3, do armazenamento em $0DDF e da forma como o valor é consumido. A tabela de registros pode estar no banco $82 enquanto os scripts apontam para $83.

O padrão FE FF 01 permanece sem semântica. Também não está demonstrado que $D538 seja chamado por simples queda/ramo: a ausência de JSR abs direto não exclui chamada indireta, JMP, alias de entrada ou outro arranjo de fluxo. Como termina em RTS, é necessário identificar o caminho que estabelece o endereço de retorno.

Próximas verificações: largura M em $D6A3; todos os leitores/escritores e stride de $0DDF; inspeção dos bytes nos alvos calculados; xrefs de entrada/retorno de $D538; e origem do índice multiplicado por 21. Não ligar os registros de 21 bytes a $114F sem evidência direta.

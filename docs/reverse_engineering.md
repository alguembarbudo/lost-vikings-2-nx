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
- `param2`: parâmetro da classe. Para candidatos InfoBox, a hipótese atual
  é byte baixo = ID de mensagem e byte alto = flags/qualificadores ainda
  desconhecidos; essa separação tem cinco amostras positivas.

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


### Campo `param2`: hipótese de byte baixo = mensagem

A auditoria local contou 565 objetos candidatos a InfoBox. A comparação
anterior do `param2` de 16 bits inteiro com os índices `TXT2` deixou 136
valores sem correspondência. A nova hipótese é:

```
param2 = (byte_superior << 8) | id_da_mensagem
flags  = (param2 >> 8) & 0xFF
id     = param2 & 0xFF
id == 0  -> sem diálogo
```

Cinco amostras cruzadas com a tabela `s_pMessages` do AmiVikings2 deram
correspondências exatas:

**Ressalva da implementação de referência:** `dialogue.cpp` declara `s_Dialogues`
com tamanho `0x120` e registra explicitamente a cadeia `0x106` como `Box1`,
cuja entrada usa `s_pMessages[6]`. Portanto, essa fonte confirma diretamente
apenas o caso `0x0106 -> cadeia 0x106 -> mensagem 6`. Os valores `0x4A18`,
`0x5A0A`, `0x0C24` e `0x384E` excedem o tamanho dessa tabela e não são cadeias
válidas nessa implementação AmiVikings2; a coincidência de seus bytes baixos
com textos 24, 10, 36 e 78 é evidência independente a favor da hipótese de
empacotamento, mas não é uma confirmação fornecida pelo dispatcher de diálogos
do AmiVikings2. A interpretação byte alto = flags / byte baixo = ID de texto
continua provisória até a auditoria dos 565 registros e, idealmente, a
reconstrução da tabela/rotina SNES original.

| `param2` | byte baixo | Mensagem |
|---:|---:|---|
| `0x0106` | 6 | PRESS 'A' TO TALK TO PEOPLE OR READ HINTS LIKE THIS ONE. |
| `0x4A18` | 24 | BALEOG'S BIONIC ARM LETS HIM GRAB OBJECTS... |
| `0x5A0A` | 10 | WHAT COULD YOU POSSIBLY HOPE TO ACCOMPLISH... |
| `0x0C24` | 36 | PRESS 'Y' AND WATCH AS SCORCH UNLEASHES HOT FURY. |
| `0x384E` | 78 | ERIK? WHERE'S ERIK? HEY, BALEOG... |

A referência também registra a cadeia `0x106` como `Box1`, cuja primeira
entrada usa a mensagem 6. Isso é compatível com o byte baixo, mas não decifra
por si só a semântica do byte superior. Valores com byte baixo zero e byte
superior em potências de dois (por exemplo `0x0200`, `0x0400`, ...,
`0x8000`) parecem representar objetos sem diálogo.

**Status:** a extração de amostras sustenta fortemente que o byte baixo seja
o ID da mensagem e que o byte superior carregue flags/qualificadores. A
função exata de cada bit do byte superior ainda não foi identificada, e a
validação de todas as 565 entradas continua pendente. Não apagar nem
normalizar o byte superior ao analisar outros comportamentos. A ferramenta
`tools/audit_snes_object_param2.py` foi adicionada para cruzar os metadados
dos 47 níveis com `text/texts.json`, gerando CSV, resumo JSON e relatório
agrupado por `param1/kind` e byte baixo.

O motor agora tenta resolver o byte baixo para objetos filtrados pela
heurística provisória `param1=36`, registra o valor bruto, byte superior,
ID de mensagem e texto encontrado. `kind=31` não deve ser usado como
substituto do ID de mensagem: a coincidência anterior com `TXT2[31]` era
enganosa.

### Alteração aplicada no motor

- A estrutura interna agora chama os campos de `kind`, `param1` e
  `param2`, mantendo o layout binário LVM2 inalterado.
- Os spawns ainda identificam a família de sprite por `param1` e escolhem o
  slot por `kind` no código atual; essa regra é provisória e está em conflito
  com a nova hipótese visual `kind -> asset`.
- A interação ainda usa `param1=36` como filtro provisório observado no
  STRT. Para candidatos InfoBox, tenta abrir `TXT2[param2 & 0xFF]` quando o
  byte baixo é diferente de zero; o byte alto é mantido no log como campo
  ainda não decifrado.
- O overlay de depuração mostra `kind/param1/param2` e usa os deslocamentos
  centrais para desenhar a caixa aproximada.

A posição exata dos vikings no motor continua provisória. No STRT, os três registros têm `y=-128`; o motor atual ainda os ignora por coordenada negativa e usa o spawn genérico. A semântica dessa coordenada e a âncora correta precisam ser confirmadas antes de remover o filtro. O AmiVikings2 usa `uwPosX/uwPosY` diretamente ao criar o viking, mas não implementa o carregamento genérico dessa lista.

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

## DOS

- `.LVL` = container `DATA` com diretório nomeado no fim: `MAPD` (mapa),
  `MOBD` (objetos móveis), `CPLC` (paleta), `BOXD`, `RECD`.
- `MOBD` aponta para estruturas encadeadas com
  `[8 B][u32 1][u32 próximo]` em blocos de 0x30C bytes.
- `LOSTV.EXE` tem as strings `dosMAPD`, `lvLoadLevel(%s) failed`,
  `CRETIN says, 'This object has me stumped boss'.` e
  `XXXGET_OBJECT_MAP` - nomes internos do sistema de objetos.
- `LOSTV95.EXE` é PE 32-bit; foram identificadas quatro tabelas de 43
  ponteiros para `.text` (0x0063c0, 0x006754, 0x00e518, 0x0103bc), ainda
  candidatas a switches/dispatchers.
- A string `CRETIN...` não tem referência absoluta óbvia no PE; pode ser
  acessada via ponteiro relocado.

## Próximos passos

1. Cruzar todas as 565 entradas InfoBox com `param2 & 0xFF` e verificar o
   conteúdo textual, por `kind`/`param1`, incluindo os casos com byte baixo 0.
2. Decifrar os bits do byte alto e confirmar se `param1=36` é o discriminador
   geral de InfoBox ou só uma regra observada em STRT.
3. Desassemblar as tabelas de 43 entradas do `LOSTV95.EXE` e os handlers
   apontados.
4. Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
5. Implementar inimigos, itens, portas, objetivos e habilidades por viking.
6. Codificar áudio para formato compacto adequado ao port.

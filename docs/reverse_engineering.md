# Engenharia reversa das entidades

Notas do que já foi descoberto (e do que já falhou) sobre as entidades do
LV2: inimigos, itens, portas, gatilhos e afins.

## SNES: lista de objetos do nível

- Fica no asset `level_..._defs`, depois de `unk1..unk4`; termina quando
  `x = -1`.
- Registro: 7 u16 - `x` (i16), `y` (i16), `cx`, `cy`, `kind`, `param1`,
  `param2`. `x,y` são o centro do objeto.
- 1718 objetos nos 47 níveis, 47 valores distintos em `f6`.

### O que já foi identificado

| `f6` | significado | evidência |
|---|---|---|
| 2087/2093/2095 | spawn dos três vikings | posições nas fases, `f5` = slot 0..2 |
| 2091 | Scorch | 100% dos níveis com ele pré-carregam `frames_scorch` |
| 2153 | Fang | 100% com `frames_fang` |
| 2088 | marcador ligado a `enemy_poof` | 97% de co-ocorrência |
| 2096 | tela de senha | `logo_lv2`, `cursor_password` |
| 2080/2081/2083 | continue / game over | telas correspondentes |
| 2071 | cutscene | `cutscene_fist`, `cutscene_screens` |
| 2159/2095 (continue) | slots de personagem | `f7` = 0..3 |

- `kind` identifica principalmente o asset visual; `param1` seleciona a classe
  de comportamento; `param2` carrega subtipo, flags ou payload.
- Os tipos altos têm o bit `0x800` setado; `f6 & 0x7FF` cai numa faixa baixa.

### Texto associado a objetos

A regra auditada pelo motor é deliberadamente restrita:

- `kind` 29/30: usa `param2` integral como índice de texto;
- `kind` 31: usa o byte baixo de `param2`;
- `kind` 21/24 e 36: não interpreta o campo como texto;
- spawns (`param1` 2087/2093/2095): não são conversáveis.

Assim, não se deve usar `kind` diretamente como índice de texto.

### Rotina de remoção de entidade (`80:D490..80:D530`)

A rotina de remoção já foi rastreada no código 65816 e confirma parte do ciclo
de vida das entidades:

- Se `$155F,Y != 0`, limpa o intervalo de tiles `[$150F, $1537)` em `$09D3`
  usando escritas de **byte** (`SEP #$20`) e chama `$E2C3`.
- Percorre as listas `$128F/$12B7`, zera `$0DDF,Y`, marca `$1497,Y = $FFFF`
  e compacta a lista atualizando `$0368`.
- Se `$114F,Y != $FFFF` e `$100F,Y & 0x100 != 0`, destrói o registro
  espacial (`slot * 14`) por meio de `$F329`.

Isso qualifica a documentação anterior: `$09D3` e `$0DDF` não devem ser
modelados como arrays uniformes de `u16`. Há acessos por byte com `M=8` e por
word com `M=16`, dependendo do sítio. A largura correta é uma propriedade da
rotina e do acesso, não uma propriedade global já comprovada do endereço.

## VM: opcodes já numerados

O despacho observado em `80:C966` usa a tabela em `$E06C`, mas uma entrada que
aponta para a faixa `$8000-$FFFF` ainda não é prova de que exista um handler
executável naquele endereço. A entrada 242, por exemplo, cai em dados de texto.
Portanto, a contagem de handlers válidos deve combinar o byte do opcode com o
fluxo de execução e os limites reais do corpo, não apenas contar ponteiros na
faixa de endereços.

| opcode | handler | função observada | confiança atual |
|---:|---:|---|---|
| 23 | `$EF40` | altera `$09D3` e `$036A` | observada |
| 47 | `$CBBF` | marca intervalo de tiles (`\|= 0x40`) | observada |
| 48 | `$E88D` | altera `$09D3` | observada |
| 164 | `$CBD9` | limpa intervalo de tiles (`&= ~0x60`) | observada |
| 165 | `$E8CA` | altera `$09D3` | observada |
| 168 | `$D519` | consome 3 bytes, monta `$60/$62`, grava `$036A`, ajusta `$100F,X` e chama `$F041` para registrar colisão | bytes confirmados; leitura funcional forte |
| 242 | — | inválido: cai em dados de texto | confirmado inválido |
| 244 | `$8D20` | cauda de rotina: `ORA $21228D,X`, `STZ $2122`, `REP`, `RTS` | cauda confirmada; não é escritora de cor |

Implicações para o runtime:

- comandos 47 e 164 parecem ser operações de máscara em atributos de tiles,
  mas ainda não devem ser convertidos diretamente em “liga/desliga perigo”
  sem decodificar os operandos e o intervalo;
- o opcode 168 é a ponte confirmada entre o bytecode e o registro espacial:
  consome 3 bytes do script, passa cada byte por `$DFBB/$DFBE` para extrair um
  campo de tamanho e buscar o operando correspondente, grava o id em `$036A`,
  ajusta os bits `0x0801` de `$100F,X` e chama `$F041`. A leitura funcional
  indica criação de entidade interativa (conversável/inimigo com id de
  mensagem); os casos de largura de operando ainda estão parcialmente
  decodificados.
- o opcode 244 não deve ser classificado como comando de paleta: `$8D20` é uma
  cauda de rotina. Os bytes observados são `1F 8D 22 21`, `9C 22 21`, `REP` e
  `RTS`; o `STZ $2122` nessa cauda não prova uma escrita de cor;
- as rotinas efetivas de CGRAM estão no bloco `$80:8C58..$80:8D24`: `STA
  $2121` em `0xC58/0xD09/0xD1C`, `STA $2122` em
  `0xC5E/0xC64/0xD0F/0xD15/0xD21` e `STZ $2122` em `0xD24`. Fora desse bloco,
  há `STA $2122` em `0x84C2` e `STZ $2122` em `0x83CA/0x83CD`;
- o opcode 242 deve permanecer fora da lista de handlers para evitar que o
  disassembler invente uma rotina em cima de texto;
- a matriz de entidades e o dispatcher do motor não devem usar a simples
  presença de um ponteiro como evidência de comportamento.

### Despacho de operando variável (`$DFBB/$DFBE`)

Essas rotinas não convertem coordenadas. Elas selecionam um formato de
operando a partir de um byte de controle:

- `$DFBB`: `LSR A` três vezes; seleciona bits 3..5;
- `$DFBE`: `AND #$0007`; seleciona bits 0..2, multiplica o índice por 2 e faz
  `JMP ($DFC6,X)`;
- `$DFC6` tem oito destinos, indexados de 0 a 7:

| seletor | destino | operação observada | certeza |
|---:|---:|---|---|
| 0 | `$DFD5` | lê 1 byte, indexa `$F7BA` e soma `$3E` | instruções confirmadas |
| 1 | `$DFE7` | lê 2 bytes e usa o valor como índice em `$00,X` (direct page) | instruções confirmadas |
| 2 | `$DFEF` | semelhante ao caso 0, usando `$141F,X` | instruções confirmadas |
| 3 | `$DFD0` | lê um word cru do script | instruções confirmadas |
| 4 | `$920F` | altera `$0342` (rotação/máscara) | início confirmado; papel provável |
| 5 | `$64B7` | salta para `$64BD` | destino confirmado; corpo ainda parcial |
| 6 | `$C8C8` | chama `$C8F6` | chamada confirmada; semântica pendente |
| 7 | `$B760` | alterna `$0482`, sem consumir operando | instruções confirmadas |

Leitura funcional ainda tratada como hipótese: o código de 3 bits escolhe uma
estratégia de busca/transformação de operando. As estratégias observadas
incluem byte transformado por tabelas/estado de entidade, word cru,
word usado como índice e efeitos colaterais sem operando. O avanço do cursor
depende do seletor; não se deve tratar cada campo como coordenada nem assumir
largura uniforme.

### Consumo de script e terminação

O pior caminho observado para o avanço do cursor (`INY`) por handler é:

| consumo máximo | opcodes |
|---:|---|
| 21 bytes | 32 |
| 20 bytes | 168, 169 |
| 8 bytes | 14, 20, 21, 216 |
| 6 bytes | 222 |
| 0–2 bytes | maioria dos handlers |

Os maiores consumidores são coerentes com leitura de parâmetros de registro
de entidade, mas isso ainda deve ser confirmado campo a campo. O dispatcher
tem 232 entradas na tabela, sem que isso implique 232 handlers executáveis.

Nenhum handler analisado salta para o `RTS` que encerra o laço em `0x496B`.
Como o laço `0x495E..0x4969` é incondicional, a hipótese atual é que um script
termine por manipulação de pilha dentro de um handler (`PLA/PLY` seguido de
`RTS`) ou pela destruição da entidade. O rastreador atual não modela a pilha,
então nenhum dos dois mecanismos está confirmado.

O trabalho estrutural do dispatcher está suficiente para iniciar o agrupamento
comportamental dos handlers por efeitos nos campos de estado. Para cada grupo,
registrar separadamente leitura de operandos, escritas de memória, chamadas,
efeito no ciclo de vida e nível de confiança.

### Famílias iniciais por efeitos alcançáveis

Trace estático independente por entrada da tabela `$E06C` encontrou os
seguintes alvos em handlers:

| família observada | quantidade | índices de exemplo |
|---|---:|---|
| altera `$09D3` (tiles) | 5 | 47, 48, 157, 164, 165 |
| altera campos em `$1AD0` | 5 | 147, 149, 150, 151, 218 |
| alcança registro de entidade `$F041` e efeitos auxiliares | 2 | 168, 169 |
| alcança todos os alvos anteriores | 1 | 32 |
| não alcança os alvos monitorados | 219 | inclui 0–9 |

Essas contagens são evidência forte do trace, não uma classificação completa
dos comandos: handlers podem compartilhar caudas e helpers, e “sem alvo
monitorado” não significa “sem efeito”. Entre os 219, o trace vê 173 lendo o
script, 96 usando `$7A`, 93 usando `$0F6F` e 145 chamando helpers. Os maiores
limites superiores de `INY` por caminho são 21 bytes no opcode 32, 20 nos
opcodes 168/169, 8 nos opcodes 14/20/21/216 e 6 no opcode 222; a maioria fica
em 0–2 bytes.

O próximo agrupamento deve olhar efeitos em campos de estado e chamadas a
helpers, guardando separadamente o que o trace prova e o nome funcional que
for proposto. A terminação do script permanece desconhecida: não foi visto
handler saltar para o `RTS` do laço `0x496B`, e as possibilidades de retorno
via pilha ou remoção da entidade ainda não foram provadas.

Uma tabela local de efeitos por opcode (não versionada) agrupou as 232 entradas
em 146 assinaturas estáticas. Agregados que podem ser compartilhados sem os
dados privados:

- 10 opcodes escrevem `$0F6F`, leem script e usam `$7A`; outros 6 têm a mesma
  assinatura e começam no meio de uma rotina;
- 4 grupos de 4 opcodes escrevem `$2E/$64` e chamam, respectivamente,
  `$DFD5`, `$DFE7`, `$DFEF` ou `$DFD0` para buscar operandos;
- 4 opcodes escrevem `$7A`, leem script e usam `$7A`, sem chamada identificada;
- 5 entradas sem escrita/chamada são marcadas como início no meio de rotina,
  incluindo o opcode 242, que já foi confirmado como inválido;
- uma assinatura de cálculo/escala escreve `$4202/$4203` e chama helpers de
  multiplicação/divisão.

São assinaturas de fluxo estático (evidência forte), não nomes semânticos.
“Entrada no meio” descreve uma cauda/limite de instrução compartilhado conforme
a análise do trace; não prova por si só uma função pretendida pelo jogo.

Comparação específica das três entradas que alcançam `$F041`:

| opcode | relação de efeitos | leitura do script | chamadas/efeitos distintivos | `INY` máx. |
|---:|---|---|---|---:|
| 168 | assinatura-base de registro | sim, `[$64],Y` | escreve campos do bloco por entidade, `$036A` e chama `$F041` | 20 |
| 169 | idêntico a 168 no trace | sim, `[$64],Y` | mesma assinatura observada | 20 |
| 32 | superconjunto de 168/169, assinatura distinta | não no trace | escritas extras `$0CD/$0DC/$485/$487/$489/$48B/$5C0/$7C0/$7C1/$7BD4/$AEE4`; chamadas extras `$607A/$F274/$F489` | 21 |

O opcode 32 tem entrada limpa e inclui `$F041`; 168/169 leem operandos pelo
ponteiro de script e não têm as escritas/chamadas extras. Hipótese atual:
32 pode inicializar/atualizar estado que dispara o registro, enquanto 168/169
são comandos de registro parametrizados. A distinção é forte no trace; esses
nomes funcionais continuam hipóteses até a cadeia de chamadas e os valores
escritos serem rastreados.

## Colisão (tilemap SNES)

`attr = v >> 10` no tilemap de frente:

- `0x01` chão plano, `0x30`..`0x35` rampas (tabela de altura por x);
- `0x10`, `0x03`, `0x20`, `0x0C` aparecem bastante, semântica desconhecida.

## Buscas já feitas (sem resultado)

- Tabela indexada por `f6` (ou `f6 & 0x7FF`) contendo índices de gfx:
  varredura na ROM com strides 2..32 - nenhum candidato.
- Tabela de ponteiros para código com ~2160 entradas: as maiores sequências
  de ponteiros válidos têm 196 entradas (ROM) - não é uma dispatch table.
- Nomes de criaturas nos EXEs: só aparecem em strings de diálogo.
- Projeto AmiVikings2: só implementa poucas entidades (não tem a tabela).
- Projeto do LV1 na máquina: decompilação do EXE do primeiro jogo, engine
  diferente - não transplantável.

## DOS

- `.LVL` = container `DATA` com diretório nomeado no fim: `MAPD` (mapa),
  `MOBD` (objetos móveis), `CPLC` (paleta), `BOXD`, `RECD`.
- `MOBD` aponta para estruturas encadeadas com
  `[8 B][u32 1][u32 próximo]` em blocos de 0x30C bytes.
- `LOSTV.EXE` tem as strings `dosMAPD`, `lvLoadLevel(%s) failed`,
  `CRETIN says, 'This object has me stumped boss'.` e
  `XXXGET_OBJECT_MAP` - nomes internos do sistema de objetos.
- `LOSTV95.EXE` é PE 32-bit; tem quatro tabelas de 43 ponteiros para
  `.text` (0x0063c0, 0x006754, 0x00e518, 0x0103bc) - candidatas a switches
  de tipos.
- A string "CRETIN..." não tem nenhuma referência absoluta no PE (pode ser
  acessada via ponteiro relocado).

## Próximos passos

1. Agrupar handlers por efeitos observados nos campos de estado e nas chamadas,
   preservando uma coluna de confiança e distinguindo efeitos diretos de
   interpretação funcional.
2. Completar os corpos dos casos 5/6 de `$DFC6` e validar a interpretação
   funcional dos oito formatos por seus chamadores, consumo de bytes e
   transformação do valor.
3. Decodificar os corpos dos opcodes 47/164 (mapa de tiles), mantendo
   operandos, largura de acesso e limites de intervalo separados da hipótese
   de alto nível.
4. Classificar o opcode 244 como
   cauda/retorno, não como escritora de paleta.
5. Desassemblar as tabelas de 43 entradas do `LOSTV95.EXE` e os handlers
   apontados (objdump i386 já disponível no devkitPro).
6. Achar como a string "CRETIN..." é referenciada (relocations `.reloc`).
7. Se o estático não bastar: rodar o jogo com breakpoint (DOSBox-X com
   debug, ou emulador com debugger) para ver qual handler é chamado por
   tipo de objeto.

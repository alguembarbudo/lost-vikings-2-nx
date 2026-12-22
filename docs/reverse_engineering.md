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

1. Desassemblar as tabelas de 43 entradas do `LOSTV95.EXE` e os handlers
   apontados (objdump i386 já disponível no devkitPro).
2. Achar como a string "CRETIN..." é referenciada (relocations `.reloc`).
3. Se o estático não bastar: rodar o jogo com breakpoint (DOSBox-X com
   debug, ou emulador com debugger) para ver qual handler é chamado por
   tipo de objeto.

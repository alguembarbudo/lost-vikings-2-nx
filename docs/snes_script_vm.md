# SNES Script VM — investigação estrutural

> Estado da investigação em 2026-12-22. Documento de reverse engineering, não especificação completa nem implementação executável.
>
> **Proveniência:** os endereços, contagens e observações abaixo são resultados de análise estática local reportados pelo OpenCode/usuário. ROM, dumps, relatórios privados e assets proprietários não são incluídos neste repositório. Os resultados não foram reproduzidos independentemente neste documento.

## Resumo

Há evidência forte de um dispatcher de bytecode 65816 no banco `$80`, em `$80:C966`, que lê um byte do script apontado por `[$64],Y`, transforma o opcode em índice de uma tabela de palavras e chama o handler por `JSR (abs,X)`.

O formato estrutural de leitura e despacho está razoavelmente estabelecido. Ainda não há semântica completa dos handlers, ciclo de controle/terminação demonstrado, nem mapeamento confirmado entre registros de entidade do nível e scripts. Portanto, **não se deve tratar a tabela de opcodes como uma VM já decodificada por completo**.

## Fatos reportados / evidência forte

### Dispatcher

Sequência reportada:

```asm
LDY #$0000
LDA [$64],Y
INY
AND #$00FF
ASL A
TAX
JSR ($E06C,X)
```

Interpretação:

- O byte do script é limitado a `0..255`.
- Multiplicado por dois, torna-se offset de uma tabela de 256 entradas de 16 bits (`0..510`).
- A tabela começa em `$80:E06C` e ocupa `$80:E06C..$80:E26B`.
- `JSR (abs,X)` faz o despacho indireto; o Program Bank é relevante para a leitura da tabela.
- Foram reportados 232 destinos distintos classificados como válidos e 24 slots ainda não classificados. Isso não significa que todos os slots restantes sejam inválidos.

Os limites de instrução e a sequência de registradores acima são resultados reportados da análise local; não constituem aqui uma transcrição verificada independentemente.

### Leitura de operandos

Handlers amostrados leem bytes de `[$64],Y`, o que sustenta a interpretação de que `$64` aponta para o script e `Y` funciona como cursor de operandos.

Foram reportados 46 opcodes com tamanho de operando exato, teto de incremento de Y por opcode e agrupamento por famílias de efeitos. **Tamanho do operando não equivale a semântica do comando**: ainda é necessário distinguir bytes consumidos, efeitos no estado e mudanças de fluxo.

### Ponteiros por entidade e loader

A cadeia reportada envolve:

- `$0DB7`: array de offsets de script;
- `$0DDF`: array de bancos;
- `$0E07`: estrutura/array adicional relacionado;
- 40 entradas reportadas;
- registros de 21 bytes no banco `$82`, associados ao loader em `$E660`;
- scripts apontados no banco `$83`.

Ainda não está provado como o objeto do nível (`kind/param1/param2`) seleciona um desses registros, nem quem chama `$E660` e fornece o índice.

### Opcode 168

O handler associado ao opcode 168 foi reportado como:

- busca de operandos por `$DFBB/$DFBE`;
- leitura de 3 bytes;
- gravação em `$036A`;
- chamada a `$F041`.

`$DFBB/$DFBE` parecem usar uma tabela de oito casos em `$DFC6`. A função de gameplay/texto dessa operação ainda não está confirmada.

## Hipóteses (não usar como fatos)

- `$64` é o ponteiro/cursor global de script e o par banco/offset é atualizado ao iniciar ou trocar script.
- A tabela `$E06C` cobre todos os opcodes possíveis de byte; os 24 slots não classificados podem ser handlers, dados ou destinos não resolvidos.
- O dispatcher e os arrays por entidade formam uma VM comum para scripts de entidades.
- `$036A` pode ser estado de diálogo/interação e `$155F` pode participar da exibição de texto. O elo entre esses endereços ainda é candidato, não confirmado.
- A terminação do script pode ocorrer por convenção de retorno/pilha, em vez de handler que salta diretamente para o RTS do loop. Essa hipótese precisa de trace ou prova de fluxo.

## Lacunas / bloqueios

1. **Semântica dos handlers:** cerca de 180 handlers ainda precisam de análise individual; nomes/efeitos não devem ser inferidos apenas pelo tamanho do operando.
2. **Controle do script:** identificar opcodes que mudam Y, `$64`, banco/offset, fazem branch/loop, chamam outros scripts ou encerram execução.
3. **Ciclo de execução:** provar entrada, despacho, retorno do handler, avanço do cursor e condição de término.
4. **Entrada do loader:** encontrar callers de `$E660` e a origem do índice que seleciona os registros de 21 bytes.
5. **Ligação nível → script:** descobrir como `kind/param1/param2` e/ou outros campos do objeto viram índice ou ponteiro de script.
6. **Opcode 168 / texto:** seguir `$036A` e `$F041` até o efeito visível; `$155F` é apenas um candidato reportado.
7. **Slots sem classificação:** classificar os 24 slots restantes de `$E06C` com evidência de destino e contexto.

## Próxima estratégia sugerida

Priorizar a prova do ciclo estrutural, em vez de tentar nomear todos os handlers de uma vez:

1. seguir xrefs/callers indiretos de `$E660` e descobrir a origem do seletor;
2. traçar o dispatcher `$C966` e confirmar quem inicializa `$64`, banco e Y;
3. identificar pelo menos um caminho de script completo, incluindo retorno e terminação;
4. seguir opcode 168 → `$036A` → `$F041` e confirmar o efeito;
5. só então implementar um subconjunto pequeno e comprovado, mantendo handlers desconhecidos como stubs explícitos e rastreáveis.

A análise estática pode fechar parte desse caminho, mas um debugger do jogo original ou um runtime SNESRecomp funcional com trace seria muito mais eficiente para confirmar estado dinâmico. Até lá, a descrição deve permanecer parcial e conservadora.

## Referência de despacho 65816

Para `JSR (abs,X)`, a tabela indireta é lida no Program Bank. A caveat 7.9, p. 51, do datasheet WDC W65C816S é referência para esse comportamento: https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf

## Segurança de dados

Este documento contém apenas resumo técnico e endereços reportados. Não adicionar ROM, ISO, WAV, executáveis, dumps integrais ou relatórios privados de análise.


## Região de código compartilhado `$E2F8-$EEDF` e tabela `$8960`

> Atualização reportada em 2026-12-22; proveniência e limitações iguais às da seção inicial. Esta é uma análise estática local fornecida pelo usuário/OpenCode, não reproduzida independentemente.

Foi identificada em `$80:8960` uma sequência de 53 ponteiros para endereços entre `$E2F8` e `$EEDF`. Os valores são estritamente crescentes e distintos. Isso é compatível com uma jump table de rotinas contíguas, mas o índice, o consumidor e a semântica não foram demonstrados; também permanece possível que os valores sejam offsets ou outra estrutura de dados. A classificação fica como **hipótese forte, não fato confirmado**.

Cruzamento dos 232 destinos reportados da tabela `$E06C` com os 53 endereços de `$8960`:

- Nenhum destino de handler coincide exatamente com uma das 53 entradas.
- 27 handlers saltam para dentro do intervalo `$E2F8-$EEDF`.
- O mapeamento desses 27 saltos indica que **todos chegam ao meio de trechos associados às entradas**, não ao início de uma das 53 entradas.
- Tipos: 23 branches (`BEQ` 15, `BNE` 6, `BCC` 2) e 4 chamadas `JSR`.
- O endereço `$E4C7` (entrada 7 na sequência de 53, segundo a indexação reportada) é alcançado por seis handlers: opcodes 23, 41, 46, 159, 168 e 169. `$EE3F` (entrada 49) é alcançado por dois; a entrada 31 também por dois; os demais destinos reportados aparecem uma vez cada.

### Interpretação conservadora

A evidência favorece que `$E2F8-$EEDF` seja uma região ampla de código auxiliar compartilhado, com handlers da VM entrando em pontos internos para reutilizar lógica ou caminhos específicos. Isso não estabelece que a tabela `$8960` seja um subdispatcher de `$E06C`: a interseção de destinos exatos é zero e os saltos observados não chegam ao início das 53 entradas.

O fato de todos os saltos caírem em posições internas também não prova, por si só, que os 53 valores sejam inícios de rotina. Portanto, não nomear nem atribuir função à tabela sem localizar seu consumidor e observar como o índice é calculado.

### Próxima análise candidata

Examinar os quatro `JSR` que chamam `$E4C7` e comparar com os handlers que chegam a essa região por branch:

1. registrar o contexto de A, X, Y e flags antes da chamada/branch;
2. identificar leituras de RAM ou argumentos indiretos no trecho compartilhado;
3. observar efeitos em memória e registradores, e o que os callers usam após o retorno;
4. comparar os seis handlers para separar contrato comum de diferenças de entrada.

Esse trabalho pode caracterizar `$E4C7` como helper compartilhado e talvez revelar a origem de parâmetros/índice. Não resolve automaticamente o consumidor da tabela `$8960`.


## SNESRecomp static experiment — checkpoint and stopping point

> Results and environment status reported by the user/OpenCode on 2026-12-22; not independently rerun here.

The ROM probe reported a valid-checksum LoROM with no coprocessor, reset vector `$8010`, CRC32 `fd18b3d1`. The SNESRecomp static analysis was configured with a bank-`$80` dispatcher hint at `$C966` and a 256-entry indirect dispatch through X.

Reported output:
- 269 discovered nodes;
- 232/232 dispatch-table destinations validated;
- 232 `aot_exact` and 23 `lle_exact`;
- 33 `aot_eligible` and 236 `lle_only`.

These counts describe analysis classification, not a successful native build, runtime execution, or playable port.

### Why the experiment was paused

The local environment reportedly lacked the host build prerequisites for the SNESRecomp runtime (Visual Studio 2022, CMake, SDL3) and a host compiler. The Switch project targets devkitPro SDL2, so runtime integration was not established by the static experiment.

Further static configuration tuning, including experiments around `end_at` at `$C985/$C98A` and alternate manifests, reportedly did not materially improve coverage: node/AOT/LLE counts shifted slightly while BRK/poison findings increased, without a verified runtime benefit.

### Decision

Freeze the documented baseline (manifest 6) and stop speculative static tuning until one of these becomes available:
- a working SNESRecomp host runtime/build environment;
- a debugger or execution trace of the original SNES game;
- a concrete new static lead that can be validated independently.

The SNESRecomp effort is **paused, not declared failed or abandoned**. No dynamic conclusion about script execution, handler semantics, or playability can be drawn from the reported static counts. The handler ledger remains the active evidence-gathering path; runtime validation is a separate future milestone.

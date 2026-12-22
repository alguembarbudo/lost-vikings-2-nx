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

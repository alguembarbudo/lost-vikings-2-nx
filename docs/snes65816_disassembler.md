# Disassembler 65C816 para análise LoROM

Ferramenta estática inicial para investigar o leitor de objetos SNES e as tabelas auxiliares.

## Uso (PowerShell)

\`\`\`powershell
python "C:\caminho\do\repo\tools\snes65816_disasm.py" "E:\Games\Blizzard Arcade Collection\assets\roms\SNES\LostVikings2.bin" \`
  --entry 80:CC00 --entry 80:F041 --entry 80:F2C0 \`
  --xref 0DDF --xref 114F --xref 0368 --xref 036A \`
  --max-instructions 30000 --out "$env:TEMP\lv2-snes-entities-disasm.txt"
\`\`\`

Para dump com cabeçalho copier de 512 bytes, acrescente \`--header-bytes 512\`. Padrão: sem cabeçalho.

## O que faz

- Mapeia endereços LoROM CPU \`$BB:AAAA\` para offsets.
- Decodifica os 256 opcodes 65C816.
- Ajusta imediatos M/X e acompanha \`REP\`/\`SEP\`; em modo nativo, cada instrução só altera os bits M/X selecionados no operando, preservando os demais. Em modo emulação, M=X=8 permanece obrigatório.
- Segue branches condicionais/incondicionais e chamadas diretas; chamadas exploram o destino, mas interrompem o fallthrough do chamador porque a preservação de M/X pelo callee não é provada.
- Registra saltos e chamadas indiretas sem inventar destinos.
- \`--xref\` lista referências absolutas alcançáveis aos endereços solicitados.
- Registra conflitos quando um endereço é alcançado com estados M/X diferentes.

## Limitações

Não é emulador e não prova que todo byte alcançado seja código. O estado inicial M/X/E precisa estar correto. Use `--e 0` para modo nativo ou `--e 1` para emulação; em emulação, M=X=8 é forçado e `REP` não pode limpá-los. O padrão é `--e 0` (modo nativo). \`XCE\`, tabelas de salto, bancos dinâmicos, ponteiros indiretos e acessos via registrador não são resolvidos. Bancos WRAM `$7E/$7F` são rejeitados para evitar alias acidental como ROM. O mapeamento é LoROM padrão. Portanto, o relatório orienta a análise manual; não classifica automaticamente código versus dados.

## Testes

\`\`\`powershell
python tools\test_snes65816_disasm.py
python -m py_compile tools\snes65816_disasm.py
\`\`\`

Os testes usam ROMs sintéticas e não exigem nem publicam a ROM comercial.


## Referência do conjunto de instruções

A matriz de opcodes e modos foi conferida contra o datasheet WDC W65C816S, tabelas 5-4 e 5-5: https://laughtonelectronics.com/Arcana/Visualizing%2065xx%20Timing/w65c816s%202010Sep.pdf

## Revisão cruzada da tabela de opcodes

Uma conferência independente da matriz identificou e corrigiu quatro modos de endereçamento: `$14` = `TRB dp`, `$1C` = `TRB abs`, `$9D` = `STA abs,X` e `$9E` = `STZ abs,X`. Há regressões sintéticas para cada entrada. A notação de `$D4` permanece `PEI dp`: o operando é um endereço de direct page, não um ponteiro indireto.


### Segunda revisão cruzada da matriz

A leitura célula-a-célula da matriz WDC Table 5-4 encontrou mais três modos incorretos na linha `$50-$5F`, além das quatro correções já listadas acima:

- `$5C` = `JML long` (4 bytes), não `abs`;
- `$5D` = `EOR abs,X`, não `abs`;
- `$5E` = `LSR abs,X`, não `abs`;
- `$5F` = `EOR long,X`, não `long`.

Regressões sintéticas agora verificam essa linha e a família de saltos `$4C/$5C/$6C/$7C`: JMP absolute, JML long, JMP absolute indirect e JMP absolute indexed indirect. Fonte primária: WDC W65C816S datasheet, Table 5-4, p. 33: https://laughtonelectronics.com/Arcana/Visualizing%2065xx%20Timing/w65c816s%202010Sep.pdf

Essa correção afeta tamanho do decode, impressão do operando e classificação do fluxo para `$5C`; por isso não é só um ajuste cosmético de assembly.

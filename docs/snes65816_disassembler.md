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
- Ajusta imediatos M/X e acompanha \`REP\`/\`SEP\`.
- Segue branches condicionais/incondicionais e chamadas diretas; chamadas também mantêm o caminho de retorno.
- Registra saltos e chamadas indiretas sem inventar destinos.
- \`--xref\` lista referências absolutas alcançáveis aos endereços solicitados.
- Registra conflitos quando um endereço é alcançado com estados M/X diferentes.

## Limitações

Não é emulador e não prova que todo byte alcançado seja código. O estado inicial M/X precisa estar correto. \`XCE\`, tabelas de salto, bancos dinâmicos, ponteiros indiretos e acessos via registrador não são resolvidos. O mapeamento é LoROM padrão. Portanto, o relatório orienta a análise manual; não classifica automaticamente código versus dados.

## Testes

\`\`\`powershell
python tools\test_snes65816_disasm.py
python -m py_compile tools\snes65816_disasm.py
\`\`\`

Os testes usam ROMs sintéticas e não exigem nem publicam a ROM comercial.


## Referência do conjunto de instruções

A matriz de opcodes e modos foi conferida contra o datasheet WDC W65C816S, tabelas 5-4 e 5-5: https://laughtonelectronics.com/Arcana/Visualizing%2065xx%20Timing/w65c816s%202010Sep.pdf

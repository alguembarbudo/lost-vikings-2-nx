# Handoff - The Lost Vikings 2 para Nintendo Switch

Resumo do estado do port para outra pessoa/IA continuar.

## Objetivo

Port 1:1 de **The Lost Vikings 2** (Interplay/Beam Software) para o
**Nintendo Switch**, com motor próprio em **SDL2 + libnx**.

- Repositório: https://github.com/alguembarbudo/lost-vikings-2-nx
- Cópia de trabalho: `C:\Users\dias\AppData\Local\Temp\lvnx-lv2-port\repo`

## Fontes de dados (do usuário, nunca commitadas)

- ROM SNES: `E:\Games\Blizzard Arcade Collection\assets\roms\SNES\LostVikings2.bin`
  (MD5 `12853ccf...`; difere da USA validada `6808b453...` só no tileset do
  logo da Interplay - todo o resto é idêntico).
- Instalação DOS: `C:\Users\dias\Downloads\LV2iso`.

## Ferramentas do repo

- `tools/lv2_assets.py` - leitura da ROM: TOC PAK em `0x58000`, base LoROM
  `0x8B8000`, 341 assets, tabela de nomes, descompressão RLE/LZ (janela 4 KiB).
- `tools/snes_convert.py` - extrai/converte: 47 níveis, 131 gfx, 453 frames
  de personagem, 478 textos, 63 paletas; exporta assets do motor (`LVM2`,
  `LSP2`, `LFT2`, `TXT2`).
- `tools/dos_audio.py` - valida/extrai a mídia DOS: 15 músicas (SIFF/`SOUN`),
  725 falas WAV, 35 bancos `SLV` (1852 amostras nomeadas), 10 FMVs `VB`
  (vídeo VBV1 decodificado, 5084 quadros), `TRAILER.SFA` (MVE), `DATA.DAT`
  e o diretório dos 35 `LVL`.
- `tools/deploy_eden.ps1` - copia o NRO + assets para o SD do Eden.
- `engine/` - motor em C (SDL2 + libnx), Makefile do devkitA64.

## Motor (estado atual)

- Tela inicial (arte do menu, título na fonte do jogo, PRESS START).
- Intro em FMV (decodificador VBV1 em C, validado hash a hash contra o Python).
- 47 níveis SNES desenhados a partir de tiles + tilemaps (`LVM2`).
- Três vikings controláveis (`LSP2`) com gravidade, pulo e colisão (chão e
  rampas pelos atributos do tilemap), troca de viking ativo, câmera e zoom.
- Progressão pela ordem do jogo (`next_level`), mensagens dos objetos com
  texto (`TXT2`), música DOS em loop e mixer de 8 vozes de SFX.
- Log de execução em `sdmc:/switch/lost-vikings-2-nx/engine.log`.

Assets no SD do Eden (`sdmc:/switch/lost-vikings-2-nx/assets/`): `levels/`,
`sprites/`, `music/`, `sfx/`, `fmv/`, `font.lft2`, `levels.txt`, `texts.txt2`.

## Formatos documentados em `docs/`

- `snes_formats.md`: PAK, RLE/LZ, paletas, níveis, `LVM2`, `LSP2`, `LFT2`,
  `TXT2`, objetos e colisão.
- `dos_audio.md`: `SON`, `WAV`, `SLV`, `VB`, MVE, `DATA.DAT`, `LVL`.
- `reverse_engineering.md`: dossiê das entidades.

## Descobertas-chave sobre entidades

- Lista de objetos no def do nível:
  `[x i16, y i16, center_x i16, center_y i16, kind u16, param1 u16,
  param2 u16]`, terminada em `x = -1`.
- Esquema documentado pelo AmiVikings2: `center_x/y` são offsets assinados.
  No Help STRT, `param1=36`, `kind=31` e `param2=0x0106` identifica a
  cadeia `0x106`, que leva à mensagem 6. Isso não estabelece uma regra
  global para outros kinds. O `kind` bruto não é o enum interno da referência.
- No STRT: Erik/Baelog/Olaf aparecem na ordem `kind=0/1/2` e
  `param1=2087/2093/2095`; Help usa `kind=31`, `param1=36`,
  `param2=262`. Os três marcadores de spawn têm `y=-128`; o motor ainda
  ignora essas coordenadas negativas e usa spawn genérico provisório.
- Auditoria local corrigida de `param1`: 1718 objetos, 47 valores e
  245 pares `(param1, kind)`. Resultado: **4 confirmados** por referência/código
  (`36`, `2087`, `2093`, `2095`); **2 evidências fortes** (`42` e `104`);
  **33 hipóteses**; **8 desconhecidos** (`162, 2083, 2071, 2081, 2096,
  2145, 2080, 2147`).
- Método corrigido: para um `param1` com múltiplos kinds, todos os kinds
  precisam concordar com o mesmo asset. O limiar `n >= 3` significa número
  de níveis que sustentam o asset daquele kind, não quantidade de objetos
  do param1. `asset_agreement` mede a concordância entre kinds (ex.:
  `param1=34`, 5% ou 2/38 kinds). O asset top agregado, mesmo em 100%,
  não basta para classificar o grupo como forte.
- Conclusão metodológica: `param1` isolado prediz pouco a aparência; a
  identidade visual está mais diretamente associada a `kind`, enquanto
  classe/comportamento pode depender de `(param1, kind)` ou de outro campo.
  Coocorrência não prova dispatcher, identidade ou comportamento.
- A auditoria não alterou o engine. Nenhum handler foi implementado nem
  validado em runtime. Os arquivos `param1_classes.csv`,
  `param1_evidence.csv` e `param1_report.md` são privados e não estão no Git.

## Diálogo e áudio: nova evidência da auditoria local

- Os nomes de SPEECH/*.WAV seguem <id_texto><personagens>.WAV. O sufixo
  observado usa B/E/F/O/S para os cinco jogáveis, N para narrador,
  T para Tomator, G para Gypsy e TM/SO/TR/DA para outros personagens.
- 445 dos 478 textos têm voz associada; 33 ainda não têm correspondência
  identificada. IDs 261–263 são exemplo de sequência textual com vozes
  alternadas ("I'm rubber..." / "Does not!" / "Does too!").
- Próximo trabalho: gerar tabela texto ↔ WAV ↔ falante e agrupar conversas
  candidatas. IDs consecutivos são apenas heurística; validar coerência textual,
  alternância de falantes e contexto do nível/gatilho antes de marcar uma
  cadeia como confirmada.
- kind=36: nos 68 casos auditados, o byte baixo é sempre par. Não tratar
  param2 como ID simples de texto. Dois subcampos (por exemplo, animação e
  quadro) são apenas hipótese.
- kind=21/24: valores observados são potências de dois isoladas, com byte
  baixo zero quando o bit está no byte alto. Compatível com flags/capacidades;
  significado dos bits ainda desconhecido.
- Esses resultados vieram da auditoria local relatada pelo usuário/OpenCode.
  WAVs e relatórios derivados da instalação privada permanecem fora do GitHub.

- **Geometria/âncoras (revisão de código):** a referência AmiVikings2
  confirma InfoBox fixo de 16×16 em `(x-center_x, y-center_y)`.
  O port atualmente usa `2*center_x/2*center_y` como dimensões dos
  retângulos de destaque/debug em `engine/source/main.c`; isso confunde
  offsets com meia dimensão. É uma inconsistência identificada, ainda não
  corrigida. Para outros kinds, dimensões permanecem desconhecidas.
- **Spawn dos vikings:** `entityVikingCreate()` na referência usa
  `uwPosX/uwPosY` diretamente e ignora `uwCenterX/uwCenterY`. A fórmula
  atual do port que soma offsets ao spawn não é sustentada e precisa ser
  removida quando o fluxo for corrigido. Os marcadores STRT têm `y=-128`
  e são ignorados; a transformação dessa coordenada ainda precisa ser
  descoberta. Não alterar spawn sem validar esse caso no Eden.

## Bloqueios

- **Comportamento das entidades** (inimigos, itens, portas): precisa do
  código original - desassemblar a ROM (65816) ou o `LOSTV.EXE` (x86).
  Já falharam: correlação com gráficos pré-carregados, atributos de colisão,
  tabelas indexadas na ROM, strings dos EXEs.
- **HUD**: o arranjo dos retratos não sai dos assets (está no código).
- **Senha**: algoritmo desconhecido.

## Próximos passos sugeridos

1. A hipótese das quatro sequências de 43 entradas de `LOSTV95.EXE` como
   dispatchers foi descartada: não têm referências no PE e parecem sequências
   de código. No `LOSTV.EXE`, o cruzamento das 78 relocações MZ não ligou
   ponteiros far convencionais à região dos nomes `MOBD/CPLC/dosMAPD`.
   Próxima linha: rastreamento dinâmico do executável original ou desassemblar
   o leitor 65816 da lista de objetos SNES.
2. Auditar os 245 pares `(param1, kind)` em busca de contraexemplos e
   tabelas intermediárias. Os resultados atuais são evidência estatística,
   não dispatcher decodificado.
3. Manter os 8 valores classificados como desconhecidos e os 33 casos de
   hipótese até haver evidência independente. Não implementar handlers por
   coocorrência de asset.
4. Antes de alterar geometria, corrigir os retângulos de destaque/debug para
   não tratar offsets como dimensões; manter o InfoBox em 16×16 conforme a
   referência. Em separado, investigar a transformação dos marcadores STRT
   `y=-128` e validar spawn no Eden.
5. Mapear os 35 níveis DOS (`DOS/*.LVL`) com as fases SNES.
6. Codificar áudio em ADPCM para o port.

Os relatórios `param1_classes.csv`, `param1_evidence.csv` e
`param1_report.md` são artefatos locais privados; não adicioná-los ao Git.

## Como compilar/rodar

DevkitPro com devkitA64, libnx e SDL2 (já instalados nesta máquina):

```powershell
$env:DEVKITPRO = "C:/devkitPro"
$env:DEVKITA64 = "C:/devkitPro/devkitA64"
$env:PATH = "C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;C:\devkitPro\portlibs\switch\bin;C:\devkitPro\msys2\usr\bin;" + $env:PATH
cd engine; make
```

O `.nro` gerado roda no emulador Eden (`C:\Emuladores\Switch\eden.exe`).


## Limite recém-confirmado da referência AmiVikings2 (2026-12-22)

Foi auditado o código público do AmiVikings2, não apenas seu dossiê técnico. `src/game/entity/entity.cpp` tem uma tabela estática de callbacks indexada por `tEntityKind` (enum interno: Erik=1, Baelog=2, Olaf=3, InfoBox=8, entre outros). Porém `state_game.cpp` instancia esses objetos manualmente; o `TODO` ainda marca o carregamento de entidades a partir do arquivo como pendente. Assim, AmiVikings2 **não implementa nem documenta a tradução dos registros SNES brutos para seu enum interno**. Não usar `s_pEntityDefs` como dispatcher do jogo original.

O que a referência confirma continua restrito a callbacks e detalhes das entidades que ela instancia (vikings e InfoBox). Para mapear `kind/param1/param2` de todo o jogo, precisamos investigar o executável original ou obter evidência dinâmica. Nenhum handler foi adicionado ao port.


## Atualização: auditoria das relocações de LOSTV.EXE (2026-12-22)

O crosscheck local relatado pelo usuário analisou as 78 entradas da tabela de relocações MZ e dois candidatos de ponteiro por entrada. Resultado: zero proximidades (limiar 0x100 bytes) dos marcadores `MOBD` (0xAC9E0), `CPLC` (0xAC9E8) e `dosMAPD` (0xAC0F1); zero alvos de relocação fora do arquivo. A região contém nomes alinhados de recursos/opções do loader (`MOBD`, `CPLC`, `MAPD`, `SOUN`, `Sound\\sound.slv`, `fmv\\`, `.vb`) e strings de input, não uma tabela de handlers demonstrada.

Combinado com a auditoria anterior — as quatro sequências de 43 entradas em `LOSTV95.EXE` não possuem referências PE absolutas nem relativas à base — isso encerra essas duas linhas específicas de hipótese de dispatcher estático. Não é prova de que inexista qualquer dispatcher em outras regiões ou em outra representação. Não houve alteração no engine; o relatório completo de relocação permanece local em `%TEMP%\\lv2-relocation-crosscheck.txt` e não foi publicado.

## Atualização de engenharia reversa: possível dispatcher indireto SNES (2026-12-22)

**Relato local do usuário/OpenCode, ainda sem crosscheck independente neste repositório:**

- 0x492A: STX $003E; em seguida aparecem STZ $0378 e LDA $0DDF,X.
- 0x4966: JSR ($E06C,X), candidata a chamada indireta indexada por tabela.
- O caminho parece obter o seletor por ponteiros associados à entidade em $0DB7/$0E07. A extração dos destinos/tabela está em andamento.

A hipótese prioritária passa a ser: $003E guarda o seletor/índice da entidade corrente; $0DDF,X consulta flags associadas; e JSR ($E06C,X) transfere o controle para um handler escolhido por uma chave derivada dos dados da entidade. Isso ainda não prova que $003E seja índice do registro de nível, que $E06C tenha 256 entradas válidas, nem que a chave seja kind ou param1.

A busca anterior que encontrou zero opcodes 7C/FC/6C/DC cobria somente o subgrafo alcançável 80:915F..F779; não cobria a região 0x492A–0x4966, portanto não refuta este novo achado.

### Próximos testes discriminantes

1. Confirmar os limites de instrução e o fluxo contínuo entre 0x492A e 0x4966.
2. Completar o xref de $003E e provar se o valor é índice, offset ou seletor.
3. Rastrear os escritores de $0DB7/$0E07 e determinar se apontam para um byte de tipo, um ponteiro de registro ou outra estrutura.
4. Extrair $E06C até o limite real da tabela; validar cada destino como código, identificar duplicatas/sentinelas e calcular o número efetivo de handlers. Não presumir 256 entradas só pelo domínio potencial de um byte.
5. Cruzar cada índice com os campos brutos kind/param1/param2 em runtime ou por uma cadeia de leitura demonstrada.

**Próxima hipótese a testar:** dispatcher de handlers por entidade com chave indireta, separado da tabela espacial $1AD0. Se os destinos forem rotinas de classe e o seletor vier do registro carregado, isso pode fechar o elo entre objeto e comportamento. Alternativa concorrente: $E06C despacha uma etapa genérica do ciclo de vida/estado e não uma classe de entidade. O conteúdo dos destinos e a origem do índice distinguem as duas hipóteses.

Nenhuma alteração no engine foi feita; não implementar handlers até confirmar o domínio do índice e ao menos alguns destinos com fluxo válido.
## Atualização prioritária: dispatcher de bytecode em 0x4966 (2026-12-22)

OpenCode reportou a sequência `LDY #$0000; LDA [$64],Y; INY; AND #$00FF; ASL A; TAX; JSR ($E06C,X)`. O opcode do script (byte 0..255) é mascarado, multiplicado por dois e usado como offset de uma tabela u16. Isso resolve o ponto do índice: X é 16-bit no despacho, pois `LDY #$0000` tem imediato de 16 bits; M também é 16-bit em `AND #$00FF`.

Tabela reportada: `$80:E06C..$80:E26B`, 256 palavras; 232 destinos distintos válidos e 24 slots ainda não classificados. Handlers 0 e 31 compartilham o padrão de ler operandos de `[$64],Y` e operar em estruturas indexadas por `$3E`. A melhor hipótese agora é interpretador de bytecode por entidade, não dispatch direto por `kind`.

**Correção de bank:** `JSR (abs,X)` lê a tabela no Program Bank, não Bank 0. WDC W65C816S datasheet, caveat 7.9, p. 51: https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf. A tabela é `$80:E06C` e os alvos permanecem no PBR `$80`.

Pendências: classificar os 24 slots, validar os limites dos handlers, rastrear `$64..$66` e `$0DB7/$0E07`, identificar quem fornece o byte de opcode e fechar o elo entre scripts e registros de objetos. `STX $3E` em 0x492A ainda requer estado X e D locais; não presumir que grava só um byte nem que DP=0.

## Estado atual do reverse engineering SNES — 2026-12-22

O dispatcher em `$80: E06C` é um dispatcher de **opcode de bytecode**: o interpretador lê um byte do script por `[$64],Y`, mascara para 8 bits, escala por 2 e chama `JSR ($E06C,X)`. A tabela ocupa 512 bytes (256 palavras). OpenCode reporta 232 destinos distintos no banco $80 e 24 slots sem destino de handler válido identificado. Não classificar os 24 como “opcodes não implementados” sem evidência adicional; podem ser sentinelas/reservados/inválidos/dados.

Amostras de handlers leem operandos do script e alteram estado associado a `$3E`, sustentando a hipótese de script por entidade. Ainda não foi provado como `$0DB7/$0E07` são inicializados, como recebem o endereço/banco de script em `$64..$66`, nem como o script é ligado ao registro STRT de sete words. Portanto, **não implementar handlers nem mapear opcode para kind/param1** nesta etapa.

### Próxima prioridade

1. Encontrar os escritores de `$0DB7/$0E07` e rastrear o ponteiro longo `$64..$66` até sua origem.
2. Analisar primeiro os handlers que alteram o cursor Y ou o ponteiro `$64..$66` de forma não linear; classificar possíveis saltos/chamadas/trocas de script.
3. Validar limites dos 232 handlers pelo CFG e referências de entrada. “Precedido por terminador” é evidência, não prova de início.
4. Manter os 24 slots como não resolvidos, sem inferir opcodes ausentes.
5. Continuar o xref de DP para `$3E`, reconstruindo D/E/M/X localmente antes de interpretar largura/endereço efetivo.

A suíte do disassembler passou no Actions run #21 para o commit `b6d1ef1...`; a validação do xref contra a ROM local e o boot/gameplay continuam fora do CI.


## Atualização: ponteiro de script e banco $82 (2026-12-22)

A nova evidência local muda a hipótese anterior de “dispatcher de entidade com
chave derivada do registro”. O despacho em `$80:E06C` é por opcode lido do
script; não há base para dizer que a tabela seja uma tabela de classes.

Cadeia parcial reportada:
- `$80:D541`: `JSR $915F`, soma `$8000`, grava offset em `$26` e
  banco `$82` em `$28`.
- `0x4949..0x494E`: lê `[$26]+3` e grava em `$0DB7,X`.
- `0x492F..0x4934`: copia `$0DDF,X` para `$66`, o byte de banco de
  `$64..$66`.
- O interpretador usa esse ponteiro para ler opcode e chamar a tabela.

Ainda falta provar quem seleciona o registro apontado por `$26`, quem escreve
`$0DDF`, e se esses dados vêm diretamente do STRT ou de uma estrutura
intermediária no banco $82. Não implementar handlers nem mapear opcode para
`kind/param1`.

Também corrigir a contagem conceitual: 232 destinos distintos não significam
232 handlers independentes. OpenCode confirmou compartilhamento de cauda em
`$C97B/$C97C` e entrada sobreposta em `$E990/$E992`; classificar destinos
pelo fluxo real antes de contar rotinas.



## Validação online mais recente (2026-12-22)

O HEAD atual da PR #2, `6811a74d1ce265ca8523703bd38a4fc3c915bb13`, passou no workflow **Nintendo Switch build** (Actions run `50989929005`). O commit anterior de documentação `fbd1b9c...` também passou (run `50989922938`). A PR #3 teve a suíte **65C816 disassembler tests** aprovada no run `50988754256` para `b6d1ef1...`.

Esses resultados validam compilação/geração do NRO e os testes automatizados existentes; não validam boot no Eden, gameplay, nem a análise da ROM local. A PR #2 permanece aberta e a PR #3 permanece draft.

Na revisão da ferramenta da PR #3, foi apontado um limite do CFG: o fallthrough após JSR/JSL mantém M/X do chamador sem provar que a subrotina os preserva. Também falta modelar E (emulation mode), e o mapeamento LoROM deve rejeitar bancos WRAM $7E/$7F. Ver comentário 7939764797 na PR #3. Não usar o estado após chamadas como prova até essa limitação ser resolvida.


## Atualização: escritores de estado de script (2026-12-22)

A varredura do OpenCode encontrou três escritores relevantes para $0DB7:
- $80:C94E: carrega [$26],Y com Y=3 e grava em $0DB7,X durante a preparação do interpretador.
- $80:C973: grava Y + $64 em $0DB7,X, evidência de que o campo é atualizado como cursor/posição do script durante a execução.
- $80:D6A3: inicializa $0DB7,X com um valor lido de [$26],Y acrescido de 3; em seguida avança Y e lê outro word para $0DDF,X. O contexto anterior ainda é necessário para interpretar o índice e os campos.

Não foi encontrado escritor direto de $0DB8; as gravações em $0DB7,X com M=16 escrevem ambos os bytes. $0DDF tem escritores de reset/limpeza e inicialização em $80:7030, $80:708C, $80:7093, $80:74DE e $80:D6AA.

O ponteiro $26/$28 é reutilizado: $80:D541 monta um endereço no banco $82 a partir do retorno de $915F, enquanto $80:8F17 carrega um ponteiro longo dos argumentos na pilha e $80:8F3B percorre registros em passos de $2E.

Ressalvas essenciais: $0DDF,X -> $66 não prova que $64/$65 vêm do mesmo registro; $0DB7 é mutável e não deve ser descrito apenas como endereço inicial; e a inicialização [$26]+3 não prova que todos os caminhos de entidade passam por ela. Ainda faltam corpo/retorno de $915F, contexto de Y em $80:D6A3 e xref de escrita de $64/$65/$66.



## Atualização: multiplicador $915F e formatos de registro (2026-12-22)

O OpenCode reportou que $80:915F programa o multiplicador de hardware ($4202/$4203), lê $4216 e retorna o produto. Em $80:D541, o multiplicador é 21; após somar $8000, o ponteiro $26/$28 aponta para um registro de 21 bytes no banco $82.

Separadamente, o alocador espacial em $80:CC30 usa $114F,Y como índice e multiplica por 14 para endereçar registros na tabela $1AD0. A fórmula reportada é $1AD0 + $114F[entidade] * 14 + X. **Não está provado que o índice da tabela de 21 bytes seja o mesmo slot de $114F.**

No interpretador, $0DB7,X é carregado como word para $64/$65, enquanto $0DDF,X fornece separadamente $66. Isso responde à dúvida sobre a origem conjunta do ponteiro no caminho observado, mas não fecha a inicialização de ambos em todos os caminhos.

$0E07,X é salvo em $6A e restaurado sem alteração no ciclo analisado; há também escrita por uma entrada de dispatch em $C97C. O papel como estado persistente é plausível, mas o significado do campo permanece desconhecido.

Próxima prioridade: descobrir a origem do índice *21, extrair registros reais de 21 bytes no banco $82, reconstruir o contexto de Y no bloco $D6A3 e provar/refutar a relação com $114F. Manter separados os formatos de 21 e 14 bytes até haver evidência direta.


## Revisão dos registros de 21 bytes (2026-12-22)

Os registros publicados pelo OpenCode contêm, nos primeiros exemplos, um word em +3 (0x9773, 0x807E, 0xBEA8) e o word seguinte em +5 (0x0083). Os valores em +3 são offsets, não endereços completos do banco $82. Se o byte baixo de +5 for o banco consumido em $66, os destinos candidatos são $83:9773, $83:807E e $83:BEA8; isso depende de confirmar M e a largura de $0DDF em $D6A3.

O padrão FE FF 01 ainda não tem semântica demonstrada. A ausência de JSR abs direto para $D538 também não prova entrada por queda/ramo; verificar JMPs, chamadas indiretas e a origem do retorno usado pelo RTS.

Não há prova de relação entre o índice *21 e $114F (índice *14). Manter os dois formatos separados até obter correspondência concreta.

# Avaliação: ferramentas DOS do LV2

## Objetivo

Avaliar como reaproveitar ferramentas públicas do primeiro *The Lost Vikings* para entender os arquivos da versão DOS de *The Lost Vikings 2*, sem trocar o port nativo SNES por emulação e sem adicionar mídia do jogo ao Git.

## Evidência local confirmada

A instalação indicada pelo usuário está presente em `C:\Users\dias\Downloads\LV2iso` e contém:

- `DOS/`: 35 níveis `.LVL`;
- `WIN95/`: 35 `.LVL` com os mesmos nomes; os arquivos não são idênticos;
- `FMV/`: 10 filmes `.VB`;
- `MUSIC/`: 15 pares `.SON`/`.WAV`;
- `SOUND/`: 35 bancos `.SLV`;
- `SPEECH/`: 725 arquivos WAV;
- executáveis `LOSTV.EXE` e `LOSTV95.EXE`.

`tools/dos_audio.py` já lê o diretório nomeado no fim dos `.LVL` e identifica `MAPD`, `MOBD`, `CPLC`, `BOXD` e `RECD`. A leitura atual é de inventário: os blocos internos de mapa e objetos ainda não viraram uma representação visual ou semântica. O parser agora segue os registros contíguos de 8 bytes antes de `RRLC` e preserva posição e offset. Conferi com os 35 níveis DOS e os 35 Windows; as entradas e sua ordem coincidiram com o inventário anterior.

Uma busca exploratória por bytes `LRCS` encontrou quatro ocorrências em 33 níveis e uma em `DEATH.LVL` e `WAIT.LVL`. Em `D1.LVL`, alvos de ponteiros de `MAPD` e `MOBD` levam a estruturas que começam com oito bytes seguidos de `LRCS`, campos little-endian e uma tabela de offsets. `LRCS` pode representar um FourCC `SCRL` guardado little-endian, mas sua função ainda é hipótese. Esse marcador não prova que a compressão LV1 se aplica aos dados LV2.

`tools/dos_lvl_probe.py` é um primeiro instrumento para essa análise. Ele mostra as entradas do diretório, offsets de `LRCS` e palavras little-endian seguintes sem gravar nem exportar conteúdo dos níveis. Para `D1.LVL`, os quatro campos observados após os marcadores são `10 10 44 30` (duas vezes), `10 10 15 08` e `10 10 28 1e`; ainda não atribuí significado a eles.

## O que pode ser reaproveitado

O projeto público [RyanMallon/TheLostVikingsTools](https://github.com/RyanMallon/TheLostVikingsTools) é CC0 e contém parsers, rotinas de compressão, visualizadores de sprites/níveis e ferramentas de VM do primeiro jogo DOS. É uma boa referência e seus componentes podem ser incorporados quando a compatibilidade de formato for demonstrada.

A estrutura externa não é diretamente compatível: a biblioteca LV1 espera `DATA.DAT` organizado por tabela de offsets no começo; os `.LVL` LV2 começam com `DATA` e têm diretório de nomes perto do fim, antes de `RRLC`. Portanto, seria necessário um leitor de contêiner LV2. Ainda não foi demonstrado que os dados comprimidos, sprites, mapas ou bytecode LV2 usam os mesmos formatos da biblioteca LV1.

## Caminho técnico recomendado

1. Seguir as referências apontadas por `MAPD` em `D1.LVL` e determinar se os quatro campos de `LRCS` são dimensões, contagens ou outro tipo de metadado.
2. Identificar o bloco que contém células/tiles e produzir um preview inicial de mapa. Reutilizar a descompressão LV1 somente se um bloco real passar validações estruturais.
3. Fazer um viewer mínimo para comparar `MAPD`, paleta `CPLC` e caixas `BOXD` entre níveis. Deixar renderização de sprites e VM para depois de provar os formatos.
4. Decodificar `MOBD` em seguida e gerar uma tabela de instâncias e tipos de objetos; comparar essas pistas com a matriz de entidades SNES.
5. Manter isso inicialmente em `tools/` neste repo. Abrir um repositório separado só se surgir uma ferramenta DOS independente que tenha usuários e ciclo próprio.

## Limites e próximos dados necessários

- `LOSTV.EXE` está presente, mas o `objdump` disponível não reconhece seu contêiner DOS; o `LOSTV95.EXE` é PE i386 e pode ser usado como fonte auxiliar de chamadas e estruturas.
- A análise anterior registra blocos encadeados de `MOBD` com stride `0x30C`, mas isso ainda não constitui um parser de entidades validado.
- Esta avaliação não modifica `engine/`, não altera a branch do OpenCode e não inclui ROM, áudio, executáveis ou dumps dos níveis.

## Fontes

- [TheLostVikingsTools (LV1 DOS, CC0)](https://github.com/RyanMallon/TheLostVikingsTools)
- `docs/dos_audio.md` e `tools/dos_audio.py` deste repositório (formatos e inventário já auditados)
- `docs/reverse_engineering.md` deste repositório (observações anteriores de `MOBD` e executáveis)

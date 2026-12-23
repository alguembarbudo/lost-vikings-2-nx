# Fidelidade da abertura SNES

## Objetivo

A abertura padrão deve reproduzir a versão SNES, sem inserir automaticamente
conteúdo de DOS/Windows. A referência visual é o SNES Original: composição,
tiles, paletas, sprites, textos, ordem e temporização devem ser confirmados
contra a ROM/capturas da versão SNES. Assets proprietários permanecem fora do
repositório; este documento registra contratos e resultados, não os pixels.

## O que foi confirmado no código e no catálogo

- O catálogo identifica os níveis SNES 245 (`menu`) e 246 (`menu_alt`),
  ambos 256x240 e 8bpp.
- As telas de logotipo Interplay e Blizzard são níveis SNES próprios:
  252 (`logo_interplay_initial`), 305 (`logo_interplay_alt`) e 257
  (`logo_blizzard`).
- O motor carrega `menu`, `logo_interplay_initial` e `logo_blizzard`.
- O caminho anterior iniciava automaticamente `assets/fmv/intro.vb` ao
  sair do logo Blizzard. Esse FMV é conteúdo DOS e não pode fazer parte da
  abertura padrão SNES.

## Alteração nesta etapa

A transição automática para a tela de título não dispara mais o FMV DOS.
O atalho de desenvolvimento `V` continua disponível na tela de título para
testar o filme explicitamente. O atalho `S` continua reservado à introdução
SNES. Assim, o conteúdo DOS não substitui nem contamina a sequência SNES por
padrão.

## Itens que ainda precisam de comparação com a referência SNES

1. Confirmar a ordem exata das telas iniciais (incluindo copyright e logos),
   seus tempos e quais transições aceitam Start.
2. Comparar o nível 245/246 com a composição real da tela de título; verificar
   se o título, o prompt e a animação dos personagens são partes do mapa,
   sprites separados ou camadas do PPU.
3. Confirmar qual dos níveis de menu (245 ou 246) é usado em cada estado e
   quais paletas/tiles mudam.
4. Reproduzir o menu principal, seleção, cursor, textos, opções e transições
   usando os assets e textos SNES, sem rótulos inventados.
5. Validar música e efeitos da abertura. As trilhas DOS são complementares,
   não substitutos automáticos da trilha SNES.
6. Comparar capturas determinísticas em 256x240 antes de qualquer escala para
   a tela Switch. A imagem SNES de referência deve permanecer pixel a pixel
   idêntica no modo Original.

## Critérios de aceite

- Sem FMV DOS automático no perfil SNES Original.
- Ordem, duração, input, arte, paleta, texto, música e transições iguais à ROM
  SNES.
- A composição lógica 256x240 é preservada; o Switch apenas apresenta essa
  imagem com integer scaling/letterbox.
- Nenhum asset proprietário é adicionado ao Git.
- Qualquer conteúdo DOS/Hybrid fica opt-in e claramente separado.

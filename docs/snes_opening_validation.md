# Validacao da abertura SNES

## Estado atual

- **SNES Original** e **SNES Enhanced** selecionam as cutscenes SNES.
- **Hybrid** também seleciona a abertura SNES por padrão; a FMV DOS só é usada
  quando o jogador liga explicitamente o opt-in DOS/3D.
- O controle é persistido em `video.cfg`, mas a sequência é escolhida na
  inicialização; depois de alterá-lo no menu de pausa, é necessário sair e
  reabrir o aplicativo para aplicar a escolha na próxima abertura.
- Neste estágio, o opt-in só altera a abertura. A arte DOS de gameplay ainda
  não está conectada ao renderer.
- A sequencia do port esta declarada explicitamente como
  `cutscene_intro_viking_ship` seguida de `cutscene_intro_prison`. Ela nao
  depende mais da ordem acidental das linhas em `assets/levels.txt`.
- O avanco manual aceita Space/Enter/A no teclado e A/Start no controle.
- O timeout de 5 segundos continua sendo somente um fallback de prototipo.
  **Nao e uma medicao da duracao original do SNES.**

## O que esta validado no port

- A selecao da abertura pelo perfil visual.
- A resolucao das duas cenas pelo nome estavel do manifesto, mesmo se as linhas
  estiverem em outra ordem.
- O tratamento de cena ausente ou falha de carregamento sem tentar desenhar uma
  textura nula.
- Os eventos de sair da aplicacao nao sao descartados durante a cutscene.

## O que ainda nao esta validado contra o SNES

1. Duracao de cada tela e eventual tempo de espera entre elas.
2. Se a versao SNES avanca automaticamente, exige confirmacao, ou combina os
   dois comportamentos.
3. Se ha fade, transicao, texto, musica ou efeitos sincronizados que o port
   ainda nao reproduz.
4. Se a ordem semantica navio -> prisao coincide com a ordem exata da ROM em
   todas as regioes/revisoes relevantes.

Nao substituir o timeout de 5 s por outro valor estimado e nao marcar a
abertura como 1:1 sem uma captura de referencia da ROM SNES.

## Procedimento de validacao de referencia

1. Capturar uma execucao limpa da abertura SNES original, desde o primeiro
   estado de copyright/logo ate a entrada no menu.
2. Registrar, em frames e nao apenas segundos, o inicio/fim de cada cena,
   fades e transicoes; registrar tambem o audio associado.
3. Repetir sem pressionar botoes para medir o comportamento automatico.
4. Repetir pressionando confirmacao em cada cena para determinar se e possivel
   avancar e se a entrada e consumida uma unica vez.
5. Comparar a sequencia capturada com o port em resolucao logica 256x240,
   separando diferencas de apresentacao das diferencas de temporizacao.

Ate essa referencia existir, manter o timeout explicitamente identificado
como provisório e manter este PR em draft.

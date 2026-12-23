# Habilidades dos vikings

Regras implementadas em `engine/source/abilities.c` e usadas por
`engine/source/main.c`. A evidência vem dos textos do próprio jogo (`TXT2`,
extraídos para `build/snes_assets/text/texts.txt`); o índice entre colchetes é
o do texto. Onde o texto descreve o efeito mas não os números, os valores do
motor são **PROTOTIPO** (comentados no código).

| Viking | Entrada | Efeito implementado | Evidência | Observação |
| --- | --- | --- | --- | --- |
| Erik | B | pula | [011] | único viking que pula |
| Erik | B no ar (1x) | turbo boots: impulso extra e turbo | [016], [022] | quebrar tetos ainda não |
| Erik | Y | turbo: velocidade horizontal dobrada por 24 quadros | [018] | quebrar paredes ainda não |
| Baelog | B | espada (alcance curto) | [316] | ataque corpo a corpo |
| Baelog | Y | braço biônico (alcance longo) | [012], [024], [032] | agarrar/balançar ainda não |
| Olaf | B (segurado) | escudo bloqueia dano | [009] | |
| Olaf | B caindo | planeio com o escudo | [013] | |
| Olaf | baixo + B | encolhe o hitbox (20 -> 10) | [014] | |
| Olaf | Y caindo (1x) | impulso de gás para cima | [034] | quebrar pisos [035] ainda não |
| Todos | A | opera objeto / lê InfoBox | textos de controle | |
| Todos | X | usa o item selecionado | textos de controle | efeitos dos itens são PROTOTIPO |
| Todos | L/R | troca o viking ativo | textos de controle | |

## O que ainda falta

- Destruição de tiles (paredes do turbo do Erik, tetos do turbo-pulo, pisos do
  gás do Olaf) depende da semântica dos atributos do tilemap ainda não
  mapeados.
- Efeitos dos itens: o material extraído não mapeia qual item faz o quê; por
  ora `inventory_use()` consome o item e compacta o inventário.
- Braço biônico como gancho (agarrar joia e balançar), natação do Erik e
  encaixe do escudo do Olaf em aberturas pequenas.

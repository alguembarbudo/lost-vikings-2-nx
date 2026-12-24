# Direção visual e perfis de apresentação

## Princípio do projeto

O padrão do Lost Vikings 2 NX é uma reconstrução **SNES 1:1**: a referência de
conteúdo, composição, gameplay e identidade visual é a versão SNES. O Nintendo
Switch é a plataforma de execução, não uma limitação a ser imitada.

A meta é preservar a experiência original e atualizar a implementação para o
hardware do Switch: renderização acelerada, saída em alta resolução, frame
pacing estável, áudio contínuo, controles nativos e opções de apresentação.
Aprimoramentos nunca podem alterar silenciosamente as regras do jogo.

## Perfis

| Perfil | Padrão | Contrato |
|---|---:|---|
| **SNES Original** | Sim | Reproduz composição, paletas, tiles, sprites, animações, HUD e proporções da referência SNES. Sem filtros ou conteúdo DOS/3D. |
| **SNES Enhanced** | Não | Mantém exatamente os mesmos assets e a mesma composição SNES, mas pode usar saída em maior resolução, composição GPU, widescreen opcional e melhorias de apresentação que não redesenhem a arte. |
| **Hybrid 3D** | Não | Usa SNES como base e permite substituir/adicionar somente elementos 3D cuja correspondência e origem tenham sido verificadas nos materiais DOS extraídos. |

Os perfis são presets, não três motores separados. Opções individuais podem
ser ajustadas pelo jogador e persistidas, mas o reset das configurações sempre
retorna a **SNES Original**.

## Regras invioláveis

1. **Gameplay independente da apresentação.** Física, colisões, hitboxes,
   temporização lógica, scripts, inventário e comportamento das entidades não
   dependem do perfil visual.
2. **SNES é a fonte de verdade.** Assets DOS não substituem automaticamente
   recursos SNES. Cada substituição exige identificação, comparação e opção
   explícita.
3. **Sem 3D inventado.** Só habilitar modelos/elementos 3D quando os arquivos
   extraídos e sua semântica estiverem identificados. Não converter sprites em
   modelos falsos nem afirmar que o DOS contém um recurso sem evidência.
4. **Sem deformação.** Aspect ratio preservado por padrão. Widescreen deve
   revelar área adicional real ou usar composição apropriada; nunca esticar
   pixels ou HUD.
5. **Pixels previsíveis.** O perfil Original usa amostragem nearest-neighbor,
   sem blur, shaders, pós-processamento ou filtragem implícita.
6. **Cadência independente da taxa de render.** A simulação mantém o passo
   temporal definido pela referência; a renderização pode apresentar em
   60 Hz ou mais sem acelerar o jogo.
7. **Switch como alvo moderno.** Usar GPU/SDL2 de forma eficiente, limitar
   alocações no frame, separar áudio do loop visual e medir frame pacing.
   720p portátil e 1080p docked são metas de saída, não escalas internas
   obrigatórias para a lógica.

## Controles de apresentação

A tela de vídeo deve expor, no mínimo:

- Perfil: SNES Original / SNES Enhanced / Hybrid 3D.
- Proporção: Original / Widescreen (quando a expansão real estiver pronta).
- Escala: inteira / ajustar à tela.
- Filtro: Nenhum (padrão) / opções futuras.
- Abertura DOS (Hybrid): desligada por padrão; a FMV DOS só é selecionada com
  opt-in explícito no perfil Hybrid. No estado atual, este controle afeta a
  abertura; a camada de arte DOS durante o gameplay ainda não está integrada.
- HUD: SNES Original (padrão); alternativas futuras explicitamente opcionais.
- Restaurar padrão: retorna ao perfil SNES Original e desativa extras.

Opções ainda não implementadas devem aparecer como indisponíveis ou permanecer
fora do menu; não devem ser exibidas como se já funcionassem.


## Estado atual do controle DOS no runtime

O item do menu de pausa é chamado **Abertura DOS** para refletir exatamente o
comportamento já conectado. A opção é persistida em `video.cfg`, mas a escolha
da sequência é feita durante a inicialização, antes de entrar no jogo. Portanto,
depois de alterar o controle no menu, é necessário sair e abrir o aplicativo
novamente para aplicar a mudança à próxima abertura.

Atualmente o opt-in seleciona apenas a FMV DOS de abertura no perfil Hybrid. Ele
ainda não substitui tiles, sprites, animações ou cenários durante as fases. Esses
elementos devem continuar SNES até que cada recurso DOS seja identificado,
integrado e validado individualmente. Original e Enhanced sempre mantêm a
abertura SNES, independentemente de um valor antigo salvo no arquivo.

## Arquitetura-alvo

Separar as responsabilidades sem duplicar a simulação:

- **Game/core:** estado do jogo, scripts, física, colisão, input lógico.
- **Asset catalog:** IDs estáveis, origem (SNES/DOS), formato, dimensões,
  paleta, animações, proveniência e grau de validação.
- **Presentation profile:** preset e overrides do jogador.
- **Renderer/compositor:** desenha camadas SNES e, quando suportado, camadas
  DOS/3D; recebe estado já calculado e não escreve no gameplay.
- **UI/overlay:** pausa e configurações; altera apenas preferências de
  apresentação, exceto controles explicitamente relacionados ao jogo.

A configuração deve ser versionada para permitir migrações. Valores ausentes,
inválidos ou de versão desconhecida devem cair em SNES Original.

## Plano de implementação

1. Inventariar os diretórios de extração SNES e DOS já existentes no ambiente
   de desenvolvimento, sem copiar ROMs, executáveis ou assets protegidos para
   o repositório.
2. Criar catálogo comparativo dos recursos gráficos: origem, dimensões,
   paleta/formato, função, correspondência entre versões e evidência visual.
3. Consolidar o renderer SNES como caminho de referência e criar testes de
   imagem/determinismo para cenas conhecidas.
4. Implementar resolução de saída, aspect ratio, integer scaling e frame
   pacing no Switch sem tocar na simulação.
5. Adicionar persistência e UI dos perfis, com SNES Original como fallback.
6. Só então integrar elementos 3D/DOS individualmente, com toggle e testes
   comparativos por cena.

## Critérios de aceite

- Instalação limpa inicia em SNES Original.
- Restaurar padrões desativa todos os extras.
- Alternar perfil não altera estado lógico, colisões, hitboxes ou avanço da
  simulação.
- Original preserva a arte/paleta/composição SNES sem filtragem.
- Enhanced não troca a identidade dos assets.
- Hybrid só ativa recursos 3D com mapeamento documentado.
- Saída portátil/dock mantém proporção e HUD sem distorção.
- Medições no hardware/emulador registram FPS, tempo de frame e áudio; meta
  de apresentação é 60 FPS estáveis sem acelerar a lógica do jogo.

## Nota técnica: o "3D" da versão DOS

Fontes públicas descrevem as versões PC/DOS/PlayStation/Saturn como usando
**gráficos 3D pré-renderizados**, em contraste com a pixel art SNES. Isso não
significa que a mídia distribuída contenha modelos/meshes que possam ser
renderizados em tempo real. Portanto, neste projeto, "Hybrid 3D" é inicialmente
um nome de perfil para arte DOS derivada de renderização 3D, provavelmente
consumida como sprites/frames 2D. Só haverá geometria 3D em runtime se a
auditoria dos arquivos locais encontrar e identificar meshes, materiais,
esqueleto/animação e seus dados de forma reproduzível.

A integração inicial deve tratar cada sequência DOS como mídia 2D (frames,
sprites ou vídeo) e mantê-la opcional. Não construir renderer 3D nem prometer
modelos interativos com base apenas na aparência pré-renderizada.

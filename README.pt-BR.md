# Férias Frustradas do Pica-Pau — versão nativa para PC

[English](README.md) · **Português**

Esta é uma versão nativa para Windows do jogo brasileiro de Mega Drive *Férias Frustradas do Pica-Pau*. Ela foi feita por recompilação estática: o código 68000 do cartucho é traduzido para C e compilado para o PC. Roda a 60 fps constantes, em janela de qualquer tamanho ou em tela cheia. Inclui widescreen, um conjunto opcional de visuais "remaster" e melhorias opcionais de jogabilidade.

**Você precisa da sua própria cópia do cartucho original (ROM).** O jogo não está incluído aqui e nunca estará.

![O remaster em 16:9](docs/screenshots/remaster.png)

## Instalar e jogar (sem precisar programar)

1. Baixe `PicaPauRecomp-v…-windows-x64.zip` na página de [Releases](../../releases).
2. Extraia o zip inteiro em qualquer pasta (por exemplo `Documentos\PicaPau`).
3. Abra `PicaPauRecomp.exe`.
4. Na primeira vez, clique em **Select ROM…** e escolha o dump do seu cartucho.
5. Espere cerca de um minuto enquanto a ROM é verificada e o jogo é montado no seu computador. Depois o jogo abre sozinho.

A partir daí, abrir `PicaPauRecomp.exe` já inicia o jogo. Você não precisa de Python, CMake, Visual Studio nem terminal: tudo o que é necessário está dentro do zip. O instalador é em inglês, porque o lançamento é mundial.

<p>
  <img src="docs/screenshots/setup.png" width="49%" alt="Janela da primeira execução">
  <img src="docs/screenshots/setup-progress.png" width="49%" alt="Montagem com barra de progresso">
</p>

### Qual ROM?

| | |
|---|---|
| Jogo | Férias Frustradas do Pica-Pau (Mega Drive, Brasil) |
| Serial / revisão | `GM T-274016-00` |
| Tamanho | 1.048.576 bytes (1 MB), sem cabeçalho |
| CRC32 | `7B2E416D` |
| SHA-256 | `c35eb339d94691221220cd3bd6bff577fb981a1a3bffb47782f3b456433bc4ad` |

São aceitos arquivos `.md`, `.bin` ou `.gen`. O tamanho, a revisão e os checksums são verificados. Um arquivo errado ou modificado é recusado, com o motivo.

### Atualizando

Baixe o zip novo e extraia, por cima da pasta antiga ou numa pasta nova. Na próxima vez que abrir, o jogo é montado de novo uma única vez a partir da sua ROM. Suas configurações, saves, save states, mods e graphics packs são mantidos.

### Onde ficam meus arquivos?

O jogo montado, o `settings.ini`, o `picapau.ini`, os saves e a pasta `graphics_packs` ficam em `%LOCALAPPDATA%\PicaPauRecomp\game`. O link **Open data folder** na janela da primeira execução abre essa pasta.

Para guardar tudo junto do programa (num pendrive, por exemplo), renomeie `portable.txt.example` para `portable.txt`. Os dados passam a ficar numa pasta `data` ao lado do `PicaPauRecomp.exe`.

### RecompLauncher

A versão inclui um `recomplauncher.json`. Com ele, o [RecompLauncher](https://recomplauncher.com) consegue instalar o jogo, pedir a ROM, mostrar o progresso da montagem e iniciar o jogo.

## O remaster

![Original 4:3 (em cima) e o remaster em 16:9 (embaixo)](docs/screenshots/original-vs-remaster.png)

Todas as opções do remaster mudam só a aparência: são uma camada de apresentação desenhada por cima da imagem original. A lógica, o tempo, a física e a dificuldade do jogo não mudam. Isso foi conferido rodando a mesma gravação de controles com as opções ligadas e desligadas: as duas execuções rodam exatamente o mesmo número de instruções do jogo.

Você liga ou desliga cada opção:
- no lançador (**Mods → Pica-Pau: remaster**), antes de jogar
- ou durante o jogo: aperte **Esc** e abra **Pica-Pau: remaster**

As escolhas ficam salvas em `picapau.ini`. As imagens acima usam o conjunto recomendado: tudo ligado, menos *Bloom* e *Ground contact shadows*.

### Widescreen

A imagem do Mega Drive tem 320 pixels de largura (4:3). Com o widescreen ligado, o jogo desenha a fase mais para a esquerda e para a direita, até 16:9, e você vê mais da fase em volta do Pica-Pau. Ele é ligado no lançador em **Mods → Widescreen**. As outras opções do remaster funcionam com ou sem ele, também no 4:3 original.

### Prévia de objetos nas margens

No Mega Drive, inimigos e itens só aparecem quando entram na tela original 4:3. No widescreen, as margens poderiam mostrar chão vazio onde um inimigo está para surgir. Com esta opção, esses objetos já aparecem desenhados nas margens, inativos, exatamente onde vão estar. Quando entram no alcance, o objeto de verdade surge no mesmo lugar. Nada aparece do nada, e a lógica de surgimento do jogo não muda.

### Posição do HUD

Muda o lugar da pontuação, do saco de dinheiro, das vidas e da barra de energia. São três opções:
- **Screen edges** (padrão no widescreen): nos cantos da tela larga, longe da ação.
- **16:9 safe area**: dentro de um quadro 16:9 centralizado, útil em monitores ultrawide.
- **Original**: onde o Mega Drive deixava.

### Sombra dos sprites

Personagens e objetos projetam uma sombra dura: 2 pixels para baixo e para a direita, 35% mais escura e sem desfoque, combinando com a pixel art. O HUD fica sem sombra.

![Sombra dos sprites desligada e ligada](docs/screenshots/feature-shadows.png)

### Sombra do cenário

Árvores, arbustos e a borda do chão projetam o mesmo tipo de sombra nas camadas de trás. A fase ganha profundidade, como se a luz viesse do mesmo lugar para tudo.

![Sombra do cenário desligada e ligada](docs/screenshots/feature-scenery-shadows.png)

### Céu em degradê

A cor chapada do céu vira um degradê vertical: azul mais forte no alto, que clareia até perto do horizonte.

![Céu em degradê desligado e ligado](docs/screenshots/feature-sky.png)

### Cores vivas

Aumenta a saturação em 20% e mantém o brilho igual. Os verdes, vermelhos e azuis do desenho ficam mais vivos, mais perto do desenho da TV.

![Cores vivas desligadas e ligadas](docs/screenshots/feature-vivid.png)

### Profundidade do fundo

Põe uma névoa azulada leve na camada distante (montanhas e árvores ao longe), como a atmosfera faz nas paisagens reais. O fundo se afasta e a área de jogo se destaca.

![Profundidade desligada e ligada](docs/screenshots/feature-depth.png)

### Luz e vinheta

Uma luz suave vem do canto superior esquerdo. O alto da tela fica um pouco mais claro e os cantos levemente escurecidos. O efeito é sutil e deixa a imagem com cara de acabamento.

![Luz desligada e ligada](docs/screenshots/feature-lighting.png)

### Partículas

Folhas caindo e pequenos brilhos flutuam pela fase. São só decoração e nunca interferem na jogabilidade.

![Partículas desligadas e ligadas](docs/screenshots/feature-particles.png)

### Bloom (opcional, desligado no conjunto recomendado)

Um brilho suave em volta dos pixels mais claros dos sprites, como itens e moedas.

![Bloom desligado e ligado](docs/screenshots/feature-item-glow.png)

### Sombra de contato no chão (opcional, desligada no conjunto recomendado)

Uma sombra oval no chão embaixo de cada personagem. Ela diminui quando ele pula, o que ajuda a calcular a aterrissagem.

![Sombra de contato desligada e ligada](docs/screenshots/feature-contact-shadows.png)

### Contador de FPS

Mostra a taxa de quadros real (média de meio segundo) no canto superior direito, em todas as telas. Vem desligado.

![Contador de FPS](docs/screenshots/remaster-fps.png)

## Melhorias de jogabilidade

As reclamações mais comuns sobre o jogo, corrigidas como opções. Diferente do remaster, elas mudam o jeito de jogar, então todas vêm **desligadas** (menos a vibração) e o jogo original fica a um clique de distância. Para ligar:
- no lançador (**Mods → Pica-Pau: jogabilidade**) antes de jogar
- ou durante o jogo: aperte **Esc** e abra **Pica-Pau: jogabilidade**

### Ataque moderno

Corrige os erros de colisão da jogabilidade antiga. No original, a bicada só acerta um ponto de 5×5 pixels na ponta do bico, enquanto os inimigos ocupam o sprite inteiro, então é preciso praticamente entrar no inimigo para acertá-lo. Com esta opção a bicada acerta uma área de 15×15 pixels no bico. Só a bicada cresce: a área em que o Pica-Pau é atingido e a dos inimigos continuam iguais.

### Pulo moderno

Adapta o pulo do Pica-Pau para uma jogabilidade moderna, no estilo do Super Mario Bros. 3:
- segurar o botão por mais tempo pula mais alto; um toque rápido dá um pulinho
- ele sobe devagar e cai rápido
- no ar dá para corrigir a direção e frear, e ele mantém a velocidade quando você solta
- ainda dá para pular logo depois de sair de uma plataforma, e apertar pouco antes de pousar pula assim que ele toca o chão
- cada pulo precisa de um novo aperto

No chão ele continua andando como no original.

### Segurar para atacar

Segurando o botão de ataque, o Pica-Pau bica sem parar, uma bicada atrás da outra. No original ele fica parado cerca de um terço de segundo entre uma bicada e outra.

### Pular só ao apertar

No original, segurar o botão de pulo faz o Pica-Pau pular de novo toda vez que pousa. Com esta opção, um novo pulo precisa de um novo aperto: solte o botão e aperte de novo.

### Botão de ataque especial

No jogo original, o ataque especial exige apertar dois botões juntos (A+B). Esta opção deixa você definir um botão só para ele: o Y do controle, por padrão (triângulo no PlayStation, a tecla A no teclado); dá para escolher X, Y, Z ou Mode do controle do Mega Drive. O jogo só tem o especial na segunda e na terceira fase; nas outras, A+B, e portanto este botão, não faz nada, como no original.

### Botão para correr

No original, o Pica-Pau corre quando você toca duas vezes para a frente. Esta opção dá um botão exclusivo para correr: segure B no controle (bola no PlayStation, Z no teclado) enquanto anda. O toque duplo continua funcionando.

### Vibrar ao levar dano

O controle vibra quando o Pica-Pau leva dano. Vem ligado.

### Controle

- A (xis no PlayStation) pula e X (quadrado) bica; LB e RB também bicam e pulam.
- LT salva o estado e RT carrega (segure para carregar). Esses atalhos podem ser trocados no lançador.
- Todos os botões podem ser trocados em Controls.

## Menu no jogo e lançador

- Aperte **Esc** a qualquer momento para abrir o menu (no controle, toque em **Back/View**, o Select), com estas seções:
  - Display, Graphics, Audio e System
  - Controls (remapeamento de teclado e controle)
  - Save states
  - Pica-Pau: remaster
  - Pica-Pau: jogabilidade
- No controle: direcional ou analógico esquerdo para navegar, A para confirmar, B para voltar, Back/View para fechar.
- As mudanças valem na hora.
- O lançador que abre antes do jogo tem as mesmas opções, além de tamanho da janela, tela cheia, escala inteira ou suave, e o Widescreen.
- Idioma: escolha na caixa **Idioma / Language**, embaixo no lançador (Automático, Português ou English). Automático segue o Windows: português quando o Windows está em português, inglês nos outros idiomas. A escolha fica salva no `picapau.ini`.

![Menu no jogo](docs/screenshots/ingame-menu.png)

## Como funciona

- A versão traz:
  - o motor já compilado a partir do código-fonte
  - o recompilador (`GenesisRecomp.exe`)
  - um pequeno compilador MinGW-w64 GCC embutido
  - um lançador
- Na primeira execução o lançador:
  1. verifica a ROM (tamanho, revisão no cabeçalho, CRC32 e SHA-256)
  2. traduz o código do cartucho para C com o recompilador
  3. compila em paralelo com o GCC embutido
  4. faz o link com o motor
- O resultado fica salvo na pasta de dados, por isso a montagem só acontece uma vez por versão.
- Nenhum código gerado a partir da ROM é distribuído.

## Compilando o código-fonte (desenvolvedores)

Você precisa do [MSYS2](https://www.msys2.org/) com o ambiente MINGW64. Os comandos estão no [README em inglês](README.md#building-from-source-developers).

O GitHub Actions (`.github/workflows/release.yml`) monta o zip a cada push, sem nenhuma ROM. Enviar uma tag `v*` publica uma release com o zip, os fontes do toolchain e os checksums.

## Créditos

- **segagenesisrecomp**: framework de recompilação estática e runtime de Mega Drive, de Matthew Stan e colaboradores (PolyForm Noncommercial 1.0.0).
- **recomp-ui**: interface do lançador e do menu no jogo, de Matthew Stanley (MIT).
- **Tiny Toon Adventures: Acme All-Stars — Native**: o modelo de primeira execução dele serviu de referência para esta distribuição.
- Bibliotecas de terceiros: ymfm, superzazu/z80, clowncommon, minicoro, SDL, zlib, Dear ImGui, stb, tinyfiledialogs, as fontes Lato, Noto e OpenMoji, e o toolchain MinGW-w64 / GCC / binutils. Veja [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
- Port do Pica-Pau, remaster e empacotamento: Wellington Ramos.

## Aviso legal

- Este é um projeto de fã, sem fins comerciais. Ele não tem ligação com a Tectoy, a Sega, a Universal Studios ou o espólio de Walter Lantz, nem é endossado ou patrocinado por eles.
- *Pica-Pau / Woody Woodpecker* e todos os personagens relacionados são marcas e direitos autorais dos seus respectivos donos.
- *Férias Frustradas do Pica-Pau* é © dos seus respectivos detentores de direitos.
- Este repositório e as suas versões não contêm ROM, nem código ou dados do cartucho, nem código gerado a partir dele. Você precisa ter o cartucho original e fazer o seu próprio dump. Por favor, não peça nem compartilhe ROMs.
- As capturas de tela mostram o jogo rodando a partir de uma cópia obtida legalmente e estão incluídas para identificação e comentário.
- O código próprio do projeto está sob a [PolyForm Noncommercial License 1.0.0](LICENSE). Os componentes incluídos mantêm as suas próprias licenças; veja [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) e a pasta `licenses` da versão.

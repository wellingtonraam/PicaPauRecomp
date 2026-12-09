# Férias Frustradas do Pica-Pau — versão nativa para PC

[English](README.md) · **Português**

Versão nativa para Windows do jogo brasileiro de Mega Drive *Férias Frustradas do Pica-Pau*, feita por recompilação estática: o código 68000 do cartucho é traduzido para C e compilado para o PC. Roda a 60 fps em janela redimensionável ou tela cheia, com widescreen opcional e extras visuais modernos.

**Você precisa da sua própria cópia do cartucho original (ROM).** O jogo não está incluído aqui e nunca estará.

![Jogando em widescreen com o contador de FPS ligado](docs/screenshots/gameplay.png)

## Instalar e jogar (sem precisar programar)

1. Baixe `PicaPauRecomp-v…-windows-x64.zip` na página de [Releases](../../releases).
2. Extraia o zip inteiro em qualquer pasta (por exemplo `Documentos\PicaPau`).
3. Abra `PicaPauRecomp.exe`.
4. Na primeira vez, clique em **Selecionar ROM…** e escolha o dump do seu cartucho.
5. Espere cerca de um minuto enquanto ela é verificada e o jogo é montado no seu computador. Depois ele abre sozinho.

Nas próximas vezes, abrir `PicaPauRecomp.exe` já inicia o jogo. Você não precisa de Python, CMake, Visual Studio nem terminal: tudo o que é necessário está dentro do zip.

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

São aceitos arquivos `.md`, `.bin` ou `.gen`. O tamanho, a revisão e os checksums são verificados, e um arquivo errado ou modificado é recusado com uma explicação.

### Atualizando

Baixe o zip novo e extraia (por cima da pasta antiga ou numa nova). Na próxima vez que abrir, o jogo é recompilado uma vez a partir da sua ROM. Suas configurações, saves, save states, mods e graphics packs são mantidos.

### Onde ficam meus arquivos?

O jogo montado, o `settings.ini`, o `picapau.ini`, os saves e a pasta `graphics_packs` ficam em `%LOCALAPPDATA%\PicaPauRecomp\game`. O link **Abrir pasta de dados** na janela da primeira execução abre essa pasta.

Para guardar tudo junto do programa (num pendrive, por exemplo), renomeie `portable.txt.example` para `portable.txt`. Os dados passam a ficar numa pasta `data` ao lado do `PicaPauRecomp.exe`.

### RecompLauncher

A versão inclui um `recomplauncher.json`. Assim o [RecompLauncher](https://recomplauncher.com) consegue instalar o jogo, pedir a ROM, mostrar o progresso da montagem e iniciar o jogo.

## Funcionalidades

- 60 fps nativos, sem emulador: a lógica do jogo roda como código C compilado.
- Janela ou tela cheia, qualquer tamanho de janela, escala inteira ou suave.
- **Widescreen** opcional, com o HUD nas bordas da tela ou dentro de uma área segura 16:9.
- Opções visuais **Pica-Pau: remaster**, todas desligadas por padrão, que mudam só a aparência do jogo:
  - sombra projetada nos personagens e também nas árvores e no chão
  - sombra de contato sob os personagens
  - céu em degradê, cores vivas e névoa de distância
  - luz suave com vinheta, folhas caindo e brilhos, e brilho nos itens
- Contador de FPS opcional.
- Menu no jogo (Esc) com tela, gráficos, áudio, controles, save states e as opções de remaster.
- Teclado e controle com remapeamento, e save states.

![Original (em cima) e com as opções de remaster (embaixo)](docs/screenshots/remaster-before-after.png)

<p>
  <img src="docs/screenshots/shadows.png" width="49%" alt="Sombras do cenário">
  <img src="docs/screenshots/ingame-menu.png" width="49%" alt="Menu no jogo">
</p>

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
- O resultado fica salvo na pasta de dados, por isso isso só acontece uma vez por versão.
- Nenhum código gerado a partir da ROM é distribuído.

## Compilando o código-fonte (desenvolvedores)

Você precisa do [MSYS2](https://www.msys2.org/) com o ambiente MINGW64. Os comandos estão no [README em inglês](README.md#building-from-source-developers).

O GitHub Actions (`.github/workflows/release.yml`) faz o mesmo a cada push, sem nenhuma ROM. Para uma tag `v*` ele cria uma release em rascunho, que um mantenedor revisa e publica.

## Créditos

- **segagenesisrecomp**: framework de recompilação estática e runtime de Mega Drive, de Matthew Stan e colaboradores (PolyForm Noncommercial 1.0.0).
- **recomp-ui**: interface do lançador e do menu no jogo, de Matthew Stanley (MIT).
- **Tiny Toon Adventures: Acme All-Stars — Native**: o modelo de primeira execução dele serviu de referência para esta distribuição.
- Bibliotecas de terceiros: ymfm, superzazu/z80, clowncommon, minicoro, SDL, zlib, Dear ImGui, stb, tinyfiledialogs, as fontes Lato, Noto e OpenMoji, e o toolchain MinGW-w64 / GCC / binutils. Veja [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
- Port do Pica-Pau, opções de remaster e empacotamento: Wellington Ramos.

## Aviso legal

- Este é um projeto de fã, sem fins comerciais. Não tem ligação com a Tectoy, a Sega, a Universal Studios ou o espólio de Walter Lantz, nem é endossado ou patrocinado por eles.
- *Pica-Pau / Woody Woodpecker* e todos os personagens relacionados são marcas e direitos autorais dos seus respectivos donos.
- *Férias Frustradas do Pica-Pau* é © dos seus respectivos detentores de direitos.
- Este repositório e as suas versões não contêm ROM, nem código ou dados do cartucho, nem código gerado a partir dele. Você precisa ter o cartucho original e fazer o seu próprio dump. Não peça nem compartilhe ROMs.
- As capturas de tela mostram o jogo rodando com uma cópia obtida legalmente e estão incluídas para identificação e comentário.
- O código próprio do projeto está sob a [PolyForm Noncommercial License 1.0.0](LICENSE). Os componentes incluídos mantêm as suas próprias licenças; veja [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) e a pasta `licenses` da versão.

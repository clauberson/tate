# TATE — Estação à deriva

[English](README.md) · **Português (Brasil)**

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![CI](https://github.com/clauberson/tate/actions/workflows/ci.yml/badge.svg)](https://github.com/clauberson/tate/actions/workflows/ci.yml)

**English overview:** A native C17 Linux platformer prototype with three stages, X11 rendering and automated headless gameplay verification. Build with `make`, play with `./tate` and verify with `make check`.

Protótipo de plataforma nativo para Linux. Uma estação em órbita perdeu o sinal.
Recolha as células de cada setor e use a antena para liberar o próximo.

| Fase | Desafio |
| --- | --- |
| 1. Oficina | Suba pelos passadiços, encontre duas células e cruze o primeiro vão |
| 2. Reservatório | Recolha três células entre vãos e descargas que sinalizam antes de ligar |
| 3. Anel Externo | Treine o impulso com chão firme embaixo e use-o para cruzar o maior vão da estação |

Segure o salto para subir mais alto. No ar, use o impulso na direção em que o
astronauta olha. A carga recarrega quando você pousa. Se cair ou tocar uma
descarga ativa, volte ao último farol da fase com as células já coletadas.

## Compilar e jogar

Use um compilador C17, Make, pkg-config e os cabeçalhos da libX11 e da libXext.
No Debian e Ubuntu, os pacotes correspondentes são `build-essential`, `pkg-config`,
`libx11-dev` e `libxext-dev`. O jogo usa uma sessão X11 ou Wayland com XWayland.

```bash
make
./tate
```

| Teclas | Ação |
| --- | --- |
| Enter | Inicia, avança para a próxima fase, retoma após uma pausa ou joga de novo |
| ← / → ou A / D | Move para os lados |
| Espaço, ↑ ou W | Pula. Segure para saltar mais alto |
| Shift ou X | Dá um impulso no ar |
| E | Ativa a antena quando estiver ao alcance e com as células da fase |
| P | Pausa ou continua |
| R | Segure por meio segundo para reiniciar a fase atual. Na pausa, reinicia na hora |
| F11 | Alterna tela cheia em gerenciadores de janelas compatíveis |
| Esc | Pausa durante a partida. Nos menus, fecha o jogo |

O tempo conta enquanto você joga e continua acumulado ao reiniciar uma fase.
O recorde da campanha completa fica em `~/.local/share/tate/recorde-campanha`
ou em `$XDG_DATA_HOME/tate/recorde-campanha`. A imagem cresce em múltiplos
inteiros do tamanho original, mantendo a proporção dos pixels.

## Verificar

`make check` percorre as três fases. Verifica a coleta, o avanço pelas
antenas, o impulso, as descargas, o reinício da fase atual e o recorde final.
O teste funciona sem um servidor gráfico.

Os mapas originais do TATE estão em `levels.c`, a lógica em `game.c`, o desenho
em `render.c` e a janela e os controles em `main.c`.

## Arquitetura / Architecture

| Arquivo | Responsabilidade |
| --- | --- |
| `levels.c` | Mapas e configuração das fases |
| `game.c` | Simulação, regras e progressão |
| `render.c` | Desenho da cena e interface |
| `main.c` | Janela e controles |

```mermaid
flowchart LR
    A[Input / X11] --> B[Game logic]
    C[Level data] --> B
    B --> D[Renderer]
    B --> E[Campaign record]
```

## Colaboração / Contributing

Inclua passos de reprodução e ambiente Linux ao relatar um problema. Execute `make check` para alterações de lógica, além de verificar manualmente a experiência gráfica quando necessário. Consulte o licenciamento do repositório antes de redistribuir o código.

## Licença

Código e documentação originais sob [MIT](LICENSE), observadas as exclusões e atribuições em [NOTICE](NOTICE).

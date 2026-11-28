# TATE — Estação à deriva

Protótipo de jogo de plataforma nativo para Linux. Uma estação em órbita perdeu o sinal.
Atravesse os passadiços, recolha três células de energia e reative a antena.

Segure o salto para subir mais alto. No ar, use o impulso para atravessar o maior
vão da fase. Você tem um impulso por salto e recupera a carga quando toca uma
plataforma. Antes do maior vão há um trecho para treinar o impulso: uma plataforma
alta que só se alcança com ele, com chão firme embaixo. As descargas sinalizam antes
de ligar. Passe durante o intervalo ou salte por cima delas.

Ao passar por um farol, você ativa um ponto de retorno. Se cair no líquido ou
tocar uma descarga ativa, volta ao último farol ou à entrada com as células já
coletadas.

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
| Enter | Inicia, continua após uma pausa ou joga de novo |
| ← / → ou A / D | Move para os lados |
| Espaço, ↑ ou W | Pula. Segure para saltar mais alto |
| Shift ou X | Dá um impulso na direção em que você está olhando, no ar |
| E | Ativa a antena quando estiver ao alcance |
| P | Pausa ou continua |
| R | Segure por meio segundo para reiniciar a fase. Na pausa, reinicia na hora |
| F11 | Alterna tela cheia em gerenciadores de janelas compatíveis |

A imagem cresce em múltiplos inteiros do tamanho original, com bordas pretas, para
que todos os pixels tenham o mesmo tamanho. O melhor tempo fica salvo em
`~/.local/share/tate/recorde`, ou em `$XDG_DATA_HOME/tate/recorde` quando essa
variável está definida.
| Esc | Pausa. Na pausa, no título ou no fim da fase, fecha o jogo |

## Verificar

`make check` testa o percurso até a antena, o treino e a travessia com impulso, os
faróis, as descargas, o reinício segurando R e o recorde. O teste funciona sem um
servidor gráfico.

A fase, o astronauta e os gráficos foram criados para o TATE. A lógica está em
`game.c`, o desenho em `render.c` e a janela e os controles em `main.c`.

# TATE — Estação à deriva

Protótipo de jogo de plataforma nativo para Linux. Uma estação em órbita perdeu o sinal.
Atravesse os passadiços, recolha três células de energia e reative a antena.

Segure o salto para subir mais alto. No ar, use o impulso para atravessar o maior
vão da fase. Você tem um impulso por salto e recupera a carga quando toca uma
plataforma. As descargas sinalizam antes de ligar. Passe durante o intervalo ou
salte por cima delas.

Ao passar por um farol, você ativa um ponto de retorno. Se cair no líquido ou
tocar uma descarga ativa, volta ao último farol ou à entrada com as células já
coletadas.

## Compilar e jogar

Use um compilador C17, Make, pkg-config e os cabeçalhos da libX11. No Debian e
Ubuntu, os pacotes correspondentes são `build-essential`, `pkg-config` e
`libx11-dev`. O jogo usa uma sessão X11 ou Wayland com XWayland.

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
| R | Reinicia a fase |
| F11 | Alterna tela cheia em gerenciadores de janelas compatíveis |
| Esc | Fecha o jogo |

## Verificar

`make check` testa o percurso até a antena, a travessia com impulso, os faróis,
as descargas e o reinício. O teste funciona sem um servidor gráfico.

A fase, o astronauta e os gráficos foram criados para o TATE. A lógica está em
`game.c`, o desenho em `render.c` e a janela e os controles em `main.c`.

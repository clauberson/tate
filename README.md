# TATE — Adrift Station

**English** · [Português (Brasil)](README.pt-BR.md)

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![CI](https://github.com/clauberson/tate/actions/workflows/ci.yml/badge.svg)](https://github.com/clauberson/tate/actions/workflows/ci.yml)

A native Linux platformer prototype. An orbiting station has lost its signal. Collect each sector's cells and use its antenna to unlock the next stage.

| Stage | Challenge |
| --- | --- |
| 1. Workshop | Climb walkways, find two cells and cross the first gap |
| 2. Reservoir | Collect three cells between gaps and electrical discharges that signal before activation |
| 3. Outer Ring | Practice the dash over solid ground and use it to cross the station's largest gap |

Hold jump to rise higher. While airborne, dash in the direction the astronaut is facing. The charge replenishes on landing. Falling or touching an active discharge returns you to the last beacon with collected cells preserved.

## Build and play

Use a C17 compiler, Make, pkg-config and the libX11 and libXext headers. On Debian and Ubuntu, install `build-essential`, `pkg-config`, `libx11-dev` and `libxext-dev`. The game uses X11 or a Wayland session with XWayland.

```bash
make
./tate
```

| Key | Action |
| --- | --- |
| Enter | Start, advance to the next stage, resume or play again |
| ← / → or A / D | Move sideways |
| Space, ↑ or W | Jump; hold to jump higher |
| Shift or X | Dash in the air |
| E | Activate the antenna when within reach and all stage cells are collected |
| P | Pause or resume |
| R | Hold for half a second to restart the current stage; immediate when paused |
| F11 | Toggle fullscreen on compatible window managers |
| Esc | Pause during play; exit from menus |

Time accrues while playing and continues when restarting a stage. The full-campaign record is saved in `~/.local/share/tate/recorde-campanha` or `$XDG_DATA_HOME/tate/recorde-campanha`. The image scales by integer multiples of its original size, preserving pixel proportions.

## Verification

`make check` traverses all three stages and checks collection, antenna progression, dashing, discharges, stage restart and the final record. It works without a display server.

The original TATE maps are in `levels.c`, logic in `game.c`, drawing in `render.c`, and window and controls in `main.c`.

## Architecture

| File | Responsibility |
| --- | --- |
| `levels.c` | Stage maps and configuration |
| `game.c` | Simulation, rules and progression |
| `render.c` | Scene and interface rendering |
| `main.c` | Window and controls |

```mermaid
flowchart LR
    A[Input / X11] --> B[Game logic]
    C[Level data] --> B
    B --> D[Renderer]
    B --> E[Campaign record]
```

## Contributing

Include reproduction steps and your Linux environment when reporting problems. Run `make check` for logic changes and manually check graphics when necessary.

## License

Original code and documentation are licensed under [MIT](LICENSE), subject to the exclusions and attributions in [NOTICE](NOTICE).

# Double Pendulum Simulator

A real-time double pendulum simulation in C using raylib and raygui.

## Features

- Real physics simulation of a double pendulum
- Three views: Simulation, Phase space, Time graph
- Adjustable mass, length, and gravity via sliders
- Pause, resume, and reset

## Build

```bash
gcc pendulum_sem.c -o pendulum -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
```

## Controls

- Sliders to adjust M1, M2, L1, L2, G
- Buttons to pause/resume, reset, and toggle the panel
- Tabs at the bottom to switch views

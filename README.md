# Copycat

A lightweight, visual node-based programming and prototyping environment written in **C++20** and **SDL2**. Designed with a minimalist aesthetic inspired by Nothing OS.

## Features

* **Visual Node Graph**: Create logic flows, math operations, and custom expressions visually with grid snapping and resizable nodes.
* **C++ Code Generation**: Export graphs directly into clean, ready-to-use `.cpp` source files or standalone, zero-dependency `.hpp` headers.
* **Custom Expressions**: Write inline mathematical formulas using the `Custom Expr` node.
* **Save & Load**: Serialize and restore workspace graphs using custom `.ccat` project files.
* **Minimalist UI**: Built from scratch with minimal third-party dependencies for fast startup and low resource usage.

## Build Instructions

### Prerequisites
* A C++20 compatible compiler (`g++` or `clang++`)
* `CMake` (3.15+)
* `SDL2` and `SDL2_ttf` development libraries

#### Arch Linux
```bash
sudo pacman -S cmake gcc sdl2 sdl2_ttf
```

### Compiling
```bash
git clone https://github.com
cd copycat
mkdir build && cd build
cmake ..
cmake --build .
```

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details.

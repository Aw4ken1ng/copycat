<p align="center">
  <img src="docs/banner.png" alt="Copycat Banner" width="460">
</p>

<p align="center">
  <b>A lightweight, visual node-based programming and prototyping environment written in C++20 and SDL2.</b><br>
  Designed with a minimalist aesthetic inspired by Nothing OS.
</p>

---

## Features

* **Visual Node Graph**: Build logic flows, math operations, audio/visual graphs, and custom expressions visually with grid snapping and resizable nodes.
* **C++ Code Generation**: Export graphs directly into clean, ready-to-use `.cpp` source files or standalone, zero-dependency `.hpp` headers.
* **Custom Expressions**: Write inline mathematical formulas using the `Custom Expr` node.
* **Save & Load**: Serialize and restore workspace graphs using custom `.ccat` project files.
* **Minimalist UI**: Built from scratch with minimal third-party dependencies for fast startup and low resource usage.

## Preview

https://github.com/user-attachments/assets/f9e873e7-5841-41d3-916a-b9b093e0b795

<p align="center"> <img src="docs/preview.png" alt="Copycat Workspace" width="800"> </p>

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
git clone https://github.com/Aw4ken1ng/copycat
cd copycat
mkdir build && cd build
cmake ..
cmake --build .
```

## Controls

* **Right Click**: Open the categorized context menu to add nodes.
* **Left Click & Drag**: Move nodes, pan the canvas, or connect pins.
* **Scroll Wheel**: Zoom in and out.
* **Delete / Backspace**: Remove selected nodes or connections.

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details.

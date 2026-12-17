# SIMD and GPU Game of Life

Conway's Game of Life in C++23, written to compare the same algorithm on a CPU and a GPU.

![The viewer running a random grid](docs/viewer.png)

## Results

### Laptop

<!-- laptop -->
Not measured yet. Run `./scripts/benchmark.sh laptop`.
<!-- end laptop -->

### Desktop

<!-- desktop -->
Not measured yet. Run `./scripts/benchmark.sh desktop`.
<!-- end desktop -->

Each number is the median of 7 runs of about 2 seconds. The runs of all engines and sizes are shuffled over the whole benchmark, so a slow moment of the machine does not hit a single result. Each engine warms up before every run, and only the generations are timed, including the wait for the GPU to finish. Creating the engine and copying the grid to the GPU are left out.

CPU engines use one thread per physical core, except the single-threaded one. With several GPUs, only the fastest is shown. The speed does not depend on the pattern, because every cell is computed at every generation.

## How it works

**Packing.** A cell is one bit, and a 64-bit block holds 64 cells. Empty padding surrounds the grid, so reading neighbors needs no bounds check. Cells outside the grid are always dead.

**Counting.** Neighbors are never counted one cell at a time. Bitwise full adders sum the three rows around a block, which gives the next state of all its cells with about 45 bitwise operations and no branch.

**CPU.** The same [kernel](src/Cpu/StepRowsKernel.hpp) is compiled for 1, 4 or 8 blocks at a time (64-bit, AVX2, AVX-512), and the best version is chosen at run time. Each thread is pinned to its own physical core, owns a band of rows, and waits for the others on a barrier after each generation.

**GPU.** The [OpenCL kernel](src/Gpu/Step.cl) applies the same adders to one block per work-item. Both grids stay in GPU memory, and only the buffers are swapped between generations.

**Viewer.** The packed grid is uploaded as an OpenGL texture, and a [shader](viewer/Grid.frag) unpacks the bits. The window title shows the speed and the engine.

## Build

Requires Linux, CMake 3.25, a C++23 compiler (tested with GCC 16 and Clang 22), the OpenCL headers and loader, GLFW 3 and GLEW. GoogleTest is downloaded when it is not installed.

| Command | Result |
| --- | --- |
| `./scripts/run.sh [pattern.rle]` | Builds and runs the viewer |
| `./scripts/test.sh` | Builds and runs the tests |
| `./scripts/benchmark.sh <machine>` | Runs the benchmark and updates this page |
| `./scripts/fix.sh` | Fixes lint findings and formatting |
| `./scripts/check.sh` | Checks formatting and lint, then runs the tests |

`benchmark.sh` takes about 7 minutes and needs matplotlib. Plug in laptops and close other programs first. `fix.sh` and `check.sh` need clang-format and clang-tidy 22.

The viewer starts with a random grid, or with a pattern in the [RLE format](https://conwaylife.com/wiki/Run_Length_Encoded) such as those in [patterns](patterns).

| Key | Action |
| --- | --- |
| Space | Pause |
| Right | Advance by one generation |
| Up, down | Double or halve the speed |
| Tab | Switch between CPU and GPU engines |
| R | New random grid |
| Mouse | Drag to move, scroll to zoom |

## Tests

Every engine is compared with a simple cell-by-cell version on random grids of several sizes, and with a glider crossing block boundaries. The tests run with the address and undefined behavior sanitizers.

## Credits

This project started as coursework for COMP 426 at Concordia University, taught by R. Jayakumar.

## License

[MIT](LICENSE)

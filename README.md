# SIMD and GPU Game of Life

Conway's Game of Life in C++23, written to compare the same algorithm on a CPU and a GPU.

![The viewer running a random grid](docs/viewer.png)

## Results

### Laptop

<!-- laptop -->
11th Gen Intel Core i5-1135G7 @ 2.40GHz and Intel Iris Xe Graphics, median generations per second. Every run was within 29% of its median.

| Grid | CPU AVX-512 | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| 512x512 | 1,053,759 | 408,468 | 462,116 | 155,599 | 49,921 |
| 1024x1024 | 394,716 | 214,563 | 148,964 | 41,468 | 12,771 |
| 2048x2048 | 111,333 | 76,556 | 41,789 | 10,952 | 3,304 |
| 4096x4096 | 30,204 | 20,517 | 10,466 | 2,774 | 801 |
| 8192x8192 | 7,158 | 5,546 | 2,787 | 699 | 199 |
| 16384x16384 | 1,555 | 1,421 | 707 | 175 | 50 |
| 32768x32768 | 353 | 358 | 175 | 44 | 12 |

![Cells per second by grid size](benchmarks/results/laptop.svg)
<!-- end laptop -->

### Desktop

<!-- desktop -->
Not measured yet. Run `./scripts/benchmark.sh desktop`.
<!-- end desktop -->

Each number is the median of 7 runs of about 2 seconds. The runs of all engines and sizes are shuffled over the whole benchmark, so a slow moment of the machine does not hit a single result. Each engine warms up before every run, and only the generations are timed, including the wait for the GPU to finish. Creating the engine and copying the grid to the GPU are left out.

CPU engines use one thread per physical core, except the single-threaded one. With several GPUs, only the fastest is shown. Every cell is computed at every generation, so the speed does not depend on the pattern. A random grid, the same grid once it has settled after 20,000 generations (3% of cells alive), and an empty grid run at the same speed.

## How it works

**Packing.** A cell is one bit, and a 64-bit block holds 64 cells. Empty padding surrounds the grid, so reading neighbors needs no bounds check. Cells outside the grid are always dead.

**Counting.** Neighbors are never counted one cell at a time. Bitwise full adders sum the three rows around a block, which gives the next state of all its cells with about 45 bitwise operations and no branch.

**Several generations per pass.** Reading a large grid from memory takes longer than computing it, so both engines compute up to 32 generations each time they read a cell.

**CPU.** The same [kernel](src/Cpu/StepRowsKernel.hpp) is compiled for 1, 4 or 8 blocks at a time (64-bit, AVX2, AVX-512), and the best version is chosen at run time. AVX-512 also needs VBMI2, whose instructions shift across two blocks at once. Each thread is pinned to its own physical core and [owns a band of rows](src/Cpu/CpuEngine.cpp). It advances a few rows by 32 generations while they are still in its cache, then moves on. The rows along the edge of two bands are completed in a second phase, so threads only wait for each other twice per pass.

**GPU.** Each work-group of the [OpenCL kernel](src/Gpu/Step.cl) loads a column of 512 rows, with half a block of extra cells on each side. Its work-items keep 8 rows each in private memory, and only share their edges through local memory. The wrong results spread inward from the edges by one cell per generation, so the middle of the column is still right after 32 generations, and only that part is written.

**Viewer.** The packed grid is uploaded as an OpenGL texture, and a [shader](viewer/Grid.frag) unpacks the bits. The window title shows the measured speed, the target speed and the engine.

## Build

Requires Linux, CMake 3.25, a C++23 compiler (tested with GCC 16 and Clang 22), the OpenCL headers and loader, GLFW 3 and GLEW. GoogleTest is downloaded when it is not installed.

| Command | Result |
| --- | --- |
| `./scripts/run.sh [--engine gpu] [--size 4096] [pattern.rle]` | Builds and runs the viewer |
| `./scripts/test.sh` | Builds and runs the tests |
| `./scripts/benchmark.sh <machine>` | Runs the benchmark and updates this page |
| `./scripts/fix.sh` | Fixes lint findings and formatting |
| `./scripts/check.sh` | Checks formatting and lint, then runs the tests |

`benchmark.sh` takes about 7 minutes and needs matplotlib. Plug in laptops and close other programs first. `fix.sh` and `check.sh` need clang-format and clang-tidy 22.

The viewer starts with a random grid of 1024x1024 cells, or with a pattern in the [RLE format](https://conwaylife.com/wiki/Run_Length_Encoded) such as those in [patterns](patterns). `--size` takes a multiple of 512, and `--engine` a part of an engine name, such as `avx2` or `gpu`.

| Key | Action |
| --- | --- |
| Space | Pause |
| Right | Advance by one generation |
| Up, down | Double or halve the target speed |
| Shift + up, down | Change the target speed by 10% |
| F | Run as fast as possible, or return to the target speed |
| Tab | Switch to the next engine, with the same grid |
| R | New random grid |
| Mouse | Drag to move, scroll to zoom |
| Escape | Quit |

## Tests

Every engine is compared with a simple cell-by-cell version on random grids of several sizes, after 1, 7 and 40 generations while the grids are still busy, and with a glider crossing block boundaries. The tests run with the address and undefined behavior sanitizers.

## Credits

This project started as coursework for COMP 426 at Concordia University.

It is inspired by [Game of Life: How a nerdsnipe led to a fast implementation of game of life](https://binary-banter.github.io/game-of-life/) by Julia Dijkstra and Jonathan Brouwer, in particular the GPU kernel that computes several generations in local memory.

## License

[MIT](LICENSE)

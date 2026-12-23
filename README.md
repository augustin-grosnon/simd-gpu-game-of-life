# SIMD and GPU Game of Life

Conway's Game of Life in C++23, written to compare the same algorithm on a CPU and a GPU.

The [walkthrough page](https://augustin-grosnon.github.io/simd-gpu-game-of-life/) explains each optimization with an example you can change, and charts the benchmark results.

![The viewer running a random grid](docs/viewer.png)

## Results

### Laptop

<!-- laptop -->
11th Gen Intel Core i5-1135G7 @ 2.40GHz and Intel Iris Xe Graphics, median generations per second. Every run was within 24% of its median.

| Grid | CPU AVX-512 | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| 512x512 | 1,198,468 | 425,841 | 485,604 | 165,382 | 52,807 |
| 1024x1024 | 343,951 | 218,132 | 156,270 | 43,683 | 13,276 |
| 2048x2048 | 118,443 | 77,900 | 44,704 | 11,573 | 3,350 |
| 4096x4096 | 33,300 | 21,162 | 11,755 | 2,964 | 843 |
| 8192x8192 | 8,076 | 5,640 | 3,030 | 752 | 210 |
| 16384x16384 | 1,777 | 1,459 | 756 | 186 | 52 |
| 32768x32768 | 364 | 364 | 194 | 47 | 13 |
| 65536x65536 | 91 | 86 | 48 | 12 | 3 |

![Cells per second by grid size](benchmarks/results/laptop.svg)
<!-- end laptop -->

<!-- laptop optimizations -->
Each row adds one CPU optimization to the rows above it.

![Speed after each optimization](benchmarks/results/optimizations/laptop-steps.svg)

The next charts change one setting at a time. 100% is the speed of the program, and the setting it uses is in bold.

![Speed with each setting](benchmarks/results/optimizations/laptop-settings.svg)

Each value is the fastest of 7 short runs, because other programs only slow a run down.
<!-- end laptop optimizations -->

### Desktop

<!-- desktop -->
AMD Ryzen 7 7700X 8-Core Processor and NVIDIA GeForce RTX 5080, median generations per second. Every run was within 22% of its median.

| Grid | CPU AVX-512 | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| 512x512 | 1,141,081 | 1,879,062 | 970,897 | 317,224 | 63,482 |
| 1024x1024 | 592,649 | 1,873,590 | 468,559 | 101,706 | 16,054 |
| 2048x2048 | 236,866 | 1,709,704 | 160,590 | 28,045 | 4,020 |
| 4096x4096 | 70,799 | 536,097 | 43,897 | 7,353 | 1,013 |
| 8192x8192 | 18,251 | 167,720 | 11,251 | 1,878 | 252 |
| 16384x16384 | 4,472 | 46,036 | 2,834 | 472 | 63 |
| 32768x32768 | 1,096 | 11,930 | 703 | 119 | 16 |
| 65536x65536 | 280 | 2,975 | 174 | 30 | 4 |

![Cells per second by grid size](benchmarks/results/desktop.svg)
<!-- end desktop -->

<!-- desktop optimizations -->
<!-- end desktop optimizations -->

Each number is the median of 7 runs of about 2 seconds. The runs of all engines and sizes are shuffled over the whole benchmark, so a slow moment of the machine does not hit a single result. Each engine warms up before every run, and only the generations are timed, including the wait for the GPU to finish. Creating the engine and copying the grid to the GPU are left out.

CPU engines use one thread per physical core, except the single-threaded one. With several GPUs, only the fastest is shown. Every cell is computed at every generation, so the speed does not depend on the pattern. A random grid, the same grid once it has settled after 20,000 generations (3% of cells alive), and an empty grid run at the same speed.

## How it works

**Packing.** A cell is one bit, and a 64-bit block holds 64 cells. Empty padding surrounds the grid, so reading neighbors needs no bounds check. Cells outside the grid are always dead.

**Counting.** Neighbors are never counted one cell at a time. Bitwise full adders sum the three rows around a block, which gives the next state of all its cells with no branch. The portable kernels need about 28 logic operations plus 12 for the shifts. With AVX-512, each group of three logic operations is one ternary logic instruction, which takes the whole step down to 10 of them plus 6 shifts.

**Several generations per pass.** Reading a large grid from memory takes longer than computing it, so both engines compute up to 32 generations each time they read a cell.

**CPU.** The same [kernel](src/Cpu/StepRowsKernel.hpp) is compiled for 1, 4 or 8 blocks at a time (64-bit, AVX2, AVX-512), and the best version is chosen at run time. AVX-512 also needs VBMI2, whose instructions shift across two blocks at once. Each thread is pinned to its own physical core and [owns a band of rows](src/Cpu/CpuEngine.cpp). It advances a few rows by 32 generations while they are still in its cache, then moves on. The rows along the edge of two bands are completed in a second phase, so threads only wait for each other twice per pass.

**GPU.** Each work-group of the [OpenCL kernel](src/Gpu/Step.cl) loads a column of 512 rows, with half a block of extra cells on each side. Its work-items keep 8 rows each in private memory, and only share their edges through local memory. The wrong results spread inward from the edges by one cell per generation, so the middle of the column is still right after 32 generations, and only that part is written.

**Viewer.** The packed grid is uploaded as an OpenGL texture, and a [shader](viewer/Grid.frag) unpacks the bits. The window title shows the measured speed, the target speed and the engine.

## Build

Requires Linux or Windows, CMake 3.25, a C++23 compiler with GNU vector extensions (GCC or Clang, tested with GCC 16 and Clang 22, MinGW-w64 on Windows), the OpenCL headers and loader, GLFW 3 and GLEW. GoogleTest is downloaded when it is not installed. MSVC is not supported. On Windows, if the OpenCL headers of the GPU vendor are too old, clone the Khronos OpenCL-Headers and OpenCL-CLHPP and set `OPENCL_INCLUDE_DIRS` to their folders (`OpenCL-Headers` and `OpenCL-CLHPP/include`). Set `RC` to the Windows SDK `rc.exe` if the build cannot find it.

| Command | Result |
| --- | --- |
| `./scripts/run.sh [--engine gpu] [--size 4096] [pattern.rle]` | Builds and runs the viewer |
| `./scripts/test.sh` | Builds and runs the tests |
| `./scripts/benchmark.sh <machine>` or `python scripts/benchmark.py <machine>` | Runs the benchmark, saves the results as JSON and updates this page and the walkthrough page |
| `./scripts/optimizations.sh <machine>` or `python scripts/optimizations.py <machine>` | Measures the impact of each optimization, saves the results as JSON and updates this page and the walkthrough page. `--report` skips the measurement and uses the saved results |
| `./scripts/fix.sh` | Fixes lint findings and formatting |
| `./scripts/check.sh` | Checks formatting and lint, then runs the tests |

`benchmark.py` and `optimizations.py` work on Linux and Windows and need matplotlib. The first takes about 10 minutes and the second about 2. The JSON files also hold the processor, core count and cache sizes. Plug in laptops and close other programs first. `fix.sh` and `check.sh` need clang-format and clang-tidy 22.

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

Every engine and every variant measured by `optimizations.py` is compared with a simple cell-by-cell version on random grids of several sizes, after 1, 7 and 40 generations while the grids are still busy, and with a glider crossing block boundaries. The tests run with the address and undefined behavior sanitizers.

## Credits

This project started as coursework for COMP 426 at Concordia University.

It is inspired by [Game of Life: How a nerdsnipe led to a fast implementation of game of life](https://binary-banter.github.io/game-of-life/) by Julia Dijkstra and Jonathan Brouwer, in particular the GPU kernel that computes several generations in local memory, and the sequence of 10 ternary logic instructions used by the AVX-512 kernel.

## License

[MIT](LICENSE)

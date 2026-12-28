# SIMD and GPU Game of Life

Conway's Game of Life in C++23, written to compare the same algorithm on a CPU and a GPU.

See the [walkthrough page](https://augustin-grosnon.github.io/simd-gpu-game-of-life/) for interactive examples of each optimization and charts of the benchmark results.

![The viewer running a random grid](docs/viewer.png)

## Results

<!-- results -->
Median generations per second on a 16384x16384 grid. Each device is named after its CPU and links to its results for every grid size.

| CPU | Cores | AVX-512 | AVX2 | 64-bit | 64-bit, 1 thread |
| --- | --- | ---: | ---: | ---: | ---: |
| [Core i5-1135G7](benchmarks/results/core-i5-1135g7) | 4 | 1,777 | 756 | 186 | 52 |
| [Core i9-14900K](benchmarks/results/core-i9-14900k) | 8 performance and 16 efficiency | - | 3,830 | 931 | 120 |
| [Ryzen 7 7700X](benchmarks/results/ryzen-7-7700x) | 8 | 4,472 | 2,834 | 472 | 63 |

| GPU | Device | Speed |
| --- | --- | ---: |
| NVIDIA GeForce RTX 5080 | [Ryzen 7 7700X](benchmarks/results/ryzen-7-7700x) | 46,036 |
| gfx1201 | [Core i9-14900K](benchmarks/results/core-i9-14900k) | 29,129 |
| Intel Iris Xe Graphics | [Core i5-1135G7](benchmarks/results/core-i5-1135g7) | 1,459 |
| gfx1036 | [Ryzen 7 7700X](benchmarks/results/ryzen-7-7700x) | 660 |
| Mesa Intel Graphics (RPL-S) | [Core i9-14900K](benchmarks/results/core-i9-14900k) | 368 |
<!-- end results -->

Each number is the median of 7 runs of about 2 seconds. The runs of all engines and sizes are shuffled over the whole benchmark, so a slow moment of the machine does not hit a single result. Each engine warms up before every run, and only the generations are timed, including the wait for the GPU to finish. Creating the engine and copying the grid to the GPU are left out.

CPU engines use one thread per physical core, efficiency cores included, except the single-threaded one. The page of a device with several GPUs shows only the fastest. Every cell is computed at every generation, so the speed does not depend on the pattern. A random grid, the same grid once it has settled after 20,000 generations (3% of cells alive), and an empty grid run at the same speed.

## How it works

**Packing.** A cell is one bit, and a 64-bit block holds 64 cells. Empty padding surrounds the grid, so reading neighbors needs no bounds check. Cells outside the grid are always dead.

**Counting.** Neighbors are never counted one cell at a time. Bitwise full adders sum the three rows around a block, which gives the next state of all its cells with no branch. The portable kernels need about 28 logic operations plus 12 for the shifts. With AVX-512, each group of three logic operations is one ternary logic instruction, which takes the whole step down to 10 of them plus 6 shifts.

**Several generations per pass.** Reading a large grid from memory takes longer than computing it, so both engines compute up to 32 generations each time they read a cell.

**CPU.** The same [kernel](src/Cpu/StepRowsKernel.hpp) is compiled for 1, 4 or 8 blocks at a time (64-bit, AVX2, AVX-512), and the best version is chosen at run time. AVX-512 also needs VBMI2, whose instructions shift across two blocks at once. Each thread is pinned to its own physical core and [owns a band of rows](src/Cpu/CpuEngine.cpp). It advances a few rows by 32 generations while they are still in its cache, then moves on. The rows along the edge of two bands are completed in a second phase, so threads only wait for each other twice per pass. On a processor with performance and efficiency cores, the program times each core and gives the slower ones fewer rows. Each band keeps enough rows for a full pass, so the bands of a small grid stay almost equal.

**GPU.** Each work-group of the [OpenCL kernel](src/Gpu/Step.cl) loads a column of 512 rows, with half a block of extra cells on each side. Its work-items keep 8 rows each in private memory, and only share their edges through local memory. The wrong results spread inward from the edges by one cell per generation, so the middle of the column is still right after 32 generations, and only that part is written.

**Viewer.** The packed grid is uploaded as an OpenGL texture, and a [shader](viewer/Grid.frag) unpacks the bits. The window title shows the measured speed, the target speed and the engine.

## Build

Requires Linux or Windows, CMake 3.25, a C++23 compiler with GNU vector extensions (GCC or Clang, tested with GCC 16 and Clang 22, MinGW-w64 on Windows), the OpenCL headers and loader, GLFW 3 and GLEW. GoogleTest is downloaded when it is not installed. MSVC is not supported. On Windows, if the OpenCL headers of the GPU vendor are too old, clone the Khronos OpenCL-Headers and OpenCL-CLHPP and set `OPENCL_INCLUDE_DIRS` to their folders (`OpenCL-Headers` and `OpenCL-CLHPP/include`). Set `RC` to the Windows SDK `rc.exe` if the build cannot find it.

| Command | Result |
| --- | --- |
| `./scripts/run.sh [--engine gpu] [--size 4096] [--profile file] [pattern.rle]` | Builds and runs the viewer |
| `./scripts/test.sh` | Builds and runs the tests |
| `./scripts/benchmark.sh` | Measures this device, then updates this page, the page of the device and the walkthrough page. Add `benchmark` or `optimizations` to run only one of the two |
| `python scripts/report.py [file.json]` | Adds results measured on another device, if any, and updates the same pages without measuring |
| `./scripts/fix.sh` | Fixes lint findings and formatting |
| `./scripts/check.sh` | Checks formatting and lint, then runs the tests |

On Windows, run `python scripts/benchmark.py`. The scripts need matplotlib to draw the charts. The benchmark takes about 10 minutes and the optimizations about 4. Plug in laptops and close other programs first.

Each device has a folder in [benchmarks/results](benchmarks/results), named after its processor. It holds `benchmark.json`, `optimizations.json` or both, and new results replace the previous ones of the same device. Both files also hold the processor, core counts and cache sizes. A device is recognized by its processor, graphics cards and operating system.

`fix.sh` and `check.sh` need clang-format and clang-tidy 22.

The viewer starts with a random grid of 1024x1024 cells, or with a pattern in the [RLE format](https://conwaylife.com/wiki/Run_Length_Encoded) such as those in [patterns](patterns). `--size` takes a multiple of 512, and `--engine` a part of an engine name, such as `avx2` or `gpu`.

`--profile` replaces the default settings with the fastest ones measured on this computer for each grid size: threads, generations per pass and rows per tile on the CPU, generations per pass and work-group shape on the GPU. It is off by default. `./scripts/benchmark.sh optimizations` writes the profile to `profile.txt` in the folder of the device. A setting only changes when a second measurement confirms a gain of at least 3%. The profile applies to the fastest CPU engine and to the GPU it was measured on, which are marked `tuned` in the window title.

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

Every engine and every measured variant is compared with a simple cell-by-cell version on random grids of several sizes, after 1, 7 and 40 generations while the grids are still busy, and with a glider crossing block boundaries. The tests run with the address and undefined behavior sanitizers.

## Credits

This project started as coursework for COMP 426 at Concordia University.

It is inspired by [Game of Life: How a nerdsnipe led to a fast implementation of game of life](https://binary-banter.github.io/game-of-life/) by Julia Dijkstra and Jonathan Brouwer, in particular the GPU kernel that computes several generations in local memory, and the sequence of 10 ternary logic instructions used by the AVX-512 kernel.

## License

[MIT](LICENSE)

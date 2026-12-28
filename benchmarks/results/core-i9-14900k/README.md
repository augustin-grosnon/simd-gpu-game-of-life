# Core i9-14900K

- CPU: Intel Core i9-14900K
- Cores: 8 performance and 16 efficiency
- GPU: gfx1201
- System: Linux

## Speed by grid size

Median generations per second of 7 runs. Every run was within 69% of its median.

| Grid | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | 2,639,976 | 507,481 | 198,089 | 117,545 |
| 1024x1024 | 2,507,200 | 446,964 | 57,753 | 30,111 |
| 2048x2048 | 648,775 | 174,835 | 19,295 | 7,551 |
| 4096x4096 | 290,878 | 51,302 | 9,206 | 1,924 |
| 8192x8192 | 113,094 | 13,973 | 3,169 | 485 |
| 16384x16384 | 29,129 | 3,830 | 931 | 120 |
| 32768x32768 | 6,670 | 1,010 | 254 | 30 |
| 65536x65536 | 1,641 | 252 | 66 | 7.6 |

![Cells per second by grid size](speeds.svg)

## Impact of each optimization

Each row adds one CPU optimization to the rows above it.

![Speed after each optimization](steps.svg)

The next charts change one setting at a time. 100% is the speed of the program, and the setting it uses is in bold.

![Speed with each setting](settings.svg)

Each value is the fastest of 15 runs.

## Settings tuned for this device

The fastest settings for each grid size, saved in [profile.txt](profile.txt) for the `--profile` option. The ones that differ from the defaults are in bold, and the speed is compared with the defaults.

### CPU

| Grid | Threads | Generations per pass | Rows per tile | Speed |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | **8** | **16** | **256** | 9.7x |
| 1024x1024 | 24 | 32 | 16 | 1.00x |
| 2048x2048 | 24 | **8** | 16 | 1.07x |
| 4096x4096 | 24 | **8** | 16 | 1.16x |
| 8192x8192 | 24 | **4** | 16 | 1.11x |
| 16384x16384 | 24 | 32 | 16 | 1.00x |

### GPU

| Grid | Generations per pass | Rows per work-group | Rows per work-item | Speed |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | 32 | **128** | **2** | 1.93x |
| 1024x1024 | 32 | 512 | 8 | 1.00x |
| 2048x2048 | **8** | 512 | **4** | 1.47x |
| 4096x4096 | 32 | 512 | 8 | 1.00x |
| 8192x8192 | 32 | 512 | 8 | 1.00x |
| 16384x16384 | 32 | 512 | 8 | 1.00x |

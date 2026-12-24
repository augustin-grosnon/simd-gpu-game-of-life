# Core i5-1135G7

- CPU: 11th Gen Intel Core i5-1135G7 @ 2.40GHz
- Cores: 4
- GPU: Intel Iris Xe Graphics
- System: Linux

## Speed by grid size

Median generations per second of 7 runs. Every run was within 24% of its median.

| Grid | CPU AVX-512 | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| 512x512 | 1,198,468 | 425,841 | 485,604 | 165,382 | 52,807 |
| 1024x1024 | 343,951 | 218,132 | 156,270 | 43,683 | 13,276 |
| 2048x2048 | 118,443 | 77,900 | 44,704 | 11,573 | 3,350 |
| 4096x4096 | 33,300 | 21,162 | 11,755 | 2,964 | 843 |
| 8192x8192 | 8,076 | 5,640 | 3,030 | 752 | 210 |
| 16384x16384 | 1,777 | 1,459 | 756 | 186 | 52 |
| 32768x32768 | 364 | 364 | 194 | 47 | 13 |
| 65536x65536 | 91 | 86 | 48 | 12 | 3.2 |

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
| 512x512 | 4 | **64** | **256** | 1.21x |
| 1024x1024 | 4 | 32 | **64** | 1.06x |
| 2048x2048 | 4 | 32 | 16 | 1.00x |
| 4096x4096 | 4 | 32 | 16 | 1.00x |
| 8192x8192 | 4 | 32 | 16 | 1.00x |
| 16384x16384 | 4 | 32 | **4** | 1.06x |

### GPU

| Grid | Generations per pass | Rows per work-group | Rows per work-item | Speed |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | 32 | **256** | **4** | 1.12x |
| 1024x1024 | 32 | 512 | 8 | 1.00x |
| 2048x2048 | 32 | 512 | 8 | 1.00x |
| 4096x4096 | **16** | 512 | 8 | 1.06x |
| 8192x8192 | **16** | **1024** | **16** | 1.04x |
| 16384x16384 | 32 | **1024** | **16** | 1.04x |

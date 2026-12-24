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

# Core i9-14900K

- CPU: Intel Core i9-14900K
- Cores: 24
- GPU: gfx1201
- System: Linux

## Speed by grid size

Median generations per second of 7 runs. Every run was within 247% of its median.

| Grid | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: |
| 512x512 | 2,596,715 | 201,481 | 194,612 | 116,878 |
| 1024x1024 | 2,404,305 | 448,521 | 56,722 | 29,935 |
| 2048x2048 | 593,306 | 136,665 | 15,108 | 7,488 |
| 4096x4096 | 298,634 | 38,234 | 4,099 | 1,909 |
| 8192x8192 | 112,372 | 9,747 | 1,088 | 208 |
| 16384x16384 | 28,962 | 2,609 | 287 | 120 |
| 32768x32768 | 6,558 | 670 | 73 | 30 |
| 65536x65536 | 1,622 | 160 | 18 | 7.6 |

![Cells per second by grid size](speeds.svg)

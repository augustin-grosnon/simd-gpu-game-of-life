# Ryzen 7 7700X

- CPU: AMD Ryzen 7 7700X 8-Core Processor
- Cores: 8
- GPU: NVIDIA GeForce RTX 5080
- System: Windows

## Speed by grid size

Median generations per second of 7 runs. Every run was within 22% of its median.

| Grid | CPU AVX-512 | GPU | CPU AVX2 | CPU 64-bit | CPU 64-bit, 1 thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| 512x512 | 1,141,081 | 1,879,062 | 970,897 | 317,224 | 63,482 |
| 1024x1024 | 592,649 | 1,873,590 | 468,559 | 101,706 | 16,054 |
| 2048x2048 | 236,866 | 1,709,704 | 160,590 | 28,045 | 4,020 |
| 4096x4096 | 70,799 | 536,097 | 43,897 | 7,353 | 1,013 |
| 8192x8192 | 18,251 | 167,720 | 11,251 | 1,878 | 252 |
| 16384x16384 | 4,472 | 46,036 | 2,834 | 472 | 63 |
| 32768x32768 | 1,096 | 11,930 | 703 | 119 | 16 |
| 65536x65536 | 280 | 2,975 | 174 | 30 | 4.0 |

![Cells per second by grid size](speeds.svg)

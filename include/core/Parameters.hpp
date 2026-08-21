#pragma once

// #define UNCAP_FPS

#ifndef USE_AVX512
#define USE_AVX512
#endif

// #define FIXED_SEED

// #define WRAP_AROUND // TODO: fix wrap around feature, currently causing crash (padding not properly applied because we do not use GRID_HEIGHT everywhere anymore?)

namespace gol::core
{
    constexpr int WIDTH = 1024;
    constexpr int HEIGHT = 768;
    constexpr int BLOCKS_PER_ROW = 16;
    constexpr int FPS_LIMIT = 30;
}

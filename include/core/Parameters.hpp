#pragma once

// #define UNCAP_FPS
#define UNIFORM_RANDOM_INIT
#ifndef USE_AVX512
#define USE_AVX512
#endif
// #define FIXED_SEED
// #define WRAP_AROUND
// #define ENABLE_HISTORY
#define ENABLE_DIRTY_TRACKING

namespace gol::core
{
    constexpr int WIDTH = 1024;
    constexpr int HEIGHT = 768;
    constexpr int BLOCKS_PER_ROW = 16;
    constexpr int MIN_SPECIES = 5;
    constexpr int MAX_SPECIES = 10;
    constexpr int FPS_LIMIT = 30;
#ifdef ENABLE_HISTORY
    constexpr int HISTORY_CHECKPOINT_INTERVAL = 10;
    constexpr int HISTORY_MAX_SIZE = 1000;
#endif
}

#pragma once

#include <cstdint>
#include <random>

namespace gol::engine
{
    struct Xorshift64
    {
        uint64_t state;

        Xorshift64() : state(generateSeed()) {}
        explicit Xorshift64(uint64_t seed) : state((seed != 0u) ? seed : 1) {}

        auto next() -> uint64_t
        {
            uint64_t x = state;
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            state = x;
            return x;
        }

        auto randomUpto(uint64_t max) -> uint64_t
        {
            return next() % max;
        }

private:
        static auto generateSeed() -> uint64_t
        {
#ifdef FIXED_SEED
            return 42;
#else
            std::random_device rd;
            return rd();
#endif
        }
    };
}

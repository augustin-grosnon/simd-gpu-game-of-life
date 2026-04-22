#pragma once

#include <cstdint>
#include <random>

namespace gol::engine
{
    struct Xorshift64
    {
        uint64_t state;

        Xorshift64() : state(generateSeed()) {}
        Xorshift64(uint64_t seed) : state(seed ? seed : 1) {}

        inline uint64_t next()
        {
            uint64_t x = state;
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            state = x;
            return x;
        }

        inline uint64_t randomUpto(uint64_t max)
        {
            return next() % max;
        }

private:
        static uint64_t generateSeed()
        {
            std::random_device rd;
            return rd();
        }
    };
}

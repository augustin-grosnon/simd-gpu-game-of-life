#pragma once

#include "Parameters.hpp"
#include "Renderer.hpp"
#include "SIMD.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <GL/glew.h>
#include <oneapi/tbb/enumerable_thread_specific.h>
#include <oneapi/tbb/spin_mutex.h>
#include <oneapi/tbb/task_arena.h>
#include <tbb/blocked_range2d.h>
#include <tbb/enumerable_thread_specific.h>
#include <tbb/parallel_for.h>
#include <tbb/spin_mutex.h>
#include <tbb/task_arena.h>


namespace gol::engine
{
    using gol::core::HEIGHT;
    using gol::core::BLOCKS_PER_ROW;
    using gol::graphics::Renderer;

#ifndef WRAP_AROUND
        static constexpr int VERTICAL_PADDING = 64;
#ifdef USE_AVX512
        static constexpr int HORIZONTAL_PADDING = 8;
#else
        static constexpr int HORIZONTAL_PADDING = 4;
#endif
#else
        static constexpr int VERTICAL_PADDING = 0;
        static constexpr int HORIZONTAL_PADDING = 0;
#endif
    static constexpr int GRID_HEIGHT = HEIGHT + (VERTICAL_PADDING * 2);
    static constexpr int GRID_BLOCKS_PER_ROW = BLOCKS_PER_ROW + (HORIZONTAL_PADDING * 2);

    using Block = uint64_t;

    struct alignas(64) AlignedRow
    {
        Block data[GRID_BLOCKS_PER_ROW];
    };

    class Simulation
    {
        public:
            auto init(Renderer &r, std::optional<std::string> patternFile = std::nullopt) -> bool;
            auto initHeadless(std::optional<std::string> patternFile = std::nullopt) -> bool;
            void step();
            void stepBy(size_t steps);
            void updateTexture();
            void randomizeGrid();
            [[nodiscard]]
            auto texture() const -> GLuint;
            void destroy();
            [[nodiscard]]
            auto getCurrentStep() const -> size_t;
            [[nodiscard]]
            auto getLastStepTime() const -> double;


        private:
            void initializeRandomGrids();
            auto loadPatternFromFile(const std::string &filename) -> bool;
            auto loadRLELine(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset) -> bool;
            static auto parseRLEHeader(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset) -> bool;
            auto processRLECell(char c, int &count, int &x, int &y, int xOffset, int yOffset) -> bool;
            static inline void addMaskVec(SIMDBlock m, SIMDBlock &c1, SIMDBlock &c2, SIMDBlock &c4);
            inline void applyRules(int y, int bx);
            static inline void setCell(AlignedRow *grid, int y, int x, bool alive);
            static inline void setBlock(AlignedRow *grid, int y, int bx, Block value);
            static inline auto getBlock(const AlignedRow *grid, int y, int bx) -> Block;
            static inline auto getGridRowPtr(AlignedRow *grid, int y, int bx) -> Block *;
            void forceUpdateTexture();

            Renderer *_rdr = nullptr;
            GLuint _tex = 0;

            unsigned char *_texData = nullptr;

            std::unique_ptr<tbb::task_arena> _cellUpdateArena = nullptr;

            AlignedRow *_grids = nullptr;
            AlignedRow *_nextGrids = nullptr;

            double _lastStepTime = 0.0;
            std::chrono::steady_clock::time_point _lastStepStartTime;

            size_t _currentStep = 0;
    };
}

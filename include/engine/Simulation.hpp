#pragma once

#include "Parameters.hpp"
#include "Renderer.hpp"
#include "SIMD.hpp"
#include "Xorshift.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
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
    using gol::core::MAX_SPECIES;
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

    struct CellPlacementRequest
    {
        int centerX;
        int centerY;
        int patchSize;
        uint8_t species;
        bool dense;
        bool randomSpecies;
    };

    class Simulation
    {
        public:
            auto init(Renderer &r, int numSpecies, std::optional<std::string> patternFile = std::nullopt) -> bool;
            auto initHeadless(int numSpecies, std::optional<std::string> patternFile = std::nullopt) -> bool;
            void step();
            void stepBy(size_t steps);
            void updateTexture();
            void randomizeGrid();
            auto texture() const -> GLuint;
            void destroy();
            auto getAliveCellCount() const -> size_t;
            auto getCurrentStep() const -> size_t;
            auto getLastStepTime() const -> double;
            void placeCells(int centerX, int centerY, int patchSize, uint8_t species, bool dense, bool randomSpecies);
            void processPendingCellPlacements();

            auto tryEnqueueCellPlacement(const CellPlacementRequest &request) -> bool;
            auto dequeueCellPlacements(CellPlacementRequest *buffer, size_t maxCount) -> size_t;

#ifdef ENABLE_HISTORY
            void goToStep(const size_t targetStep);
            void stepBack();
            void stepBackBy(const size_t steps);
#endif

        private:
            void initializeRandomGrids();
            auto loadPatternFromFile(const std::string &filename) -> bool;
            auto loadRLELine(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset) -> bool;
            static auto parseRLEHeader(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset) -> bool;
            auto processRLECell(char c, int &count, int &x, int &y, int xOffset, int yOffset) -> bool;
            static inline void addMaskVec(SIMDBlock m, SIMDBlock &c1, SIMDBlock &c2, SIMDBlock &c4);
            inline void applyRules(unsigned char species, int y, int bx);
            inline void resolveConflictsForRowBlock(int y0, int y1);
            static inline void setCell(AlignedRow *grid, int species, int y, int x, bool alive);
            static inline void setBlock(AlignedRow *grid, int species, int y, int bx, Block value);
            static inline auto getBlock(const AlignedRow *grid, int species, int y, int bx) -> Block;
            static inline auto getGridRowPtr(AlignedRow *grid, int species, int y, int bx) -> Block *;
            void forceUpdateTexture();
            void executeCellPlacement(const CellPlacementRequest &request);
#ifdef ENABLE_DIRTY_TRACKING
            inline void markBlockDirty(int species, int y, int bx);
            inline auto isBlockDirty(int species, int y, int bx) const -> bool;
            inline void markTextureDirty(int y, int bx);
            inline auto isTextureDirty(int y, int bx) const -> bool;
            void resetDirtyFlags();
            void resetTextureDirtyFlags();
#endif
#ifdef ENABLE_HISTORY
            void saveCheckpoint();
            void removeOldestCheckpoint();
            void removeNewestCheckpoint();
#endif

            Renderer *_rdr = nullptr;
            unsigned char _numSpecies = 0;
            GLuint _tex = 0;

            unsigned char *_texData = nullptr;

            std::unique_ptr<tbb::task_arena> _cellUpdateArena = nullptr;
            tbb::enumerable_thread_specific<Xorshift64> _threadLocalRNG;

            static constexpr size_t CELL_PLACEMENT_QUEUE_SIZE = 1024;
            std::array<CellPlacementRequest, CELL_PLACEMENT_QUEUE_SIZE> _cellPlacementQueue;
            std::atomic<size_t> _cellPlacementHead{0};
            std::atomic<size_t> _cellPlacementTail{0};

            mutable tbb::spin_mutex _cellPlacementMutex;
            std::deque<CellPlacementRequest> _pendingCellPlacements;

            AlignedRow *_grids = nullptr;
            AlignedRow *_nextGrids = nullptr;

#ifdef ENABLE_DIRTY_TRACKING
            bool *_dirtyFlags = nullptr;
            std::atomic<bool> *_textureDirtyFlags = nullptr;
#endif

            double _lastStepTime = 0.0;
            std::chrono::steady_clock::time_point _lastStepStartTime;

            size_t _currentStep = 0;

#ifdef ENABLE_HISTORY
            struct Checkpoint
            {
                size_t step;
                AlignedRow *grids;
            };

            std::deque<Checkpoint> _checkpoints;
#endif
    };
}

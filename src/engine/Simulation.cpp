#include "Simulation.hpp"
#include "Error.hpp"
#include "Logger.hpp"
#include "Parameters.hpp"
#include "Renderer.hpp"
#include "SIMD.hpp"
#include "Shader.hpp"
#include "Xorshift.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <memory>
#include <mutex>
#include <oneapi/tbb/parallel_for.h>
#include <optional>
#include <random>
#include <ratio>
#include <string>

#include <oneapi/tbb/blocked_range.h>
#include <oneapi/tbb/enumerable_thread_specific.h>
#include <oneapi/tbb/spin_mutex.h>
#include <oneapi/tbb/task_arena.h>

using gol::engine::Simulation;
using gol::engine::Block;
using gol::graphics::Renderer;
using gol::core::Error;
using gol::core::Logger;
using gol::core::WIDTH;
using gol::core::HEIGHT;
using gol::core::BLOCKS_PER_ROW;
#ifdef ENABLE_HISTORY
using gol::core::HISTORY_CHECKPOINT_INTERVAL;
using gol::core::HISTORY_MAX_SIZE;
#endif

auto Simulation::init(Renderer &r, int numSpecies, std::optional<std::string> patternFile) -> bool
{
    _rdr = &r;
    _numSpecies = numSpecies;

    size_t totalRows = _numSpecies * GRID_HEIGHT;
    _grids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * totalRows));
    _nextGrids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * totalRows));

    if ((_grids == nullptr) || (_nextGrids == nullptr)) {
        if (_grids != nullptr)
        {
            std::free(_grids);
        }

        if (_nextGrids != nullptr)
        {
            std::free(_nextGrids);
        }

        return false;
    }

    std::memset(_grids, 0, sizeof(AlignedRow) * totalRows);
    std::memset(_nextGrids, 0, sizeof(AlignedRow) * totalRows);

    _texData = new unsigned char[WIDTH * HEIGHT]();

#ifdef ENABLE_DIRTY_TRACKING
    size_t dirtyFlagsSize = _numSpecies * HEIGHT * BLOCKS_PER_ROW;
    _dirtyFlags = new bool[dirtyFlagsSize]();

    size_t textureDirtySize = HEIGHT * BLOCKS_PER_ROW;
    _textureDirtyFlags = new std::atomic<bool>[textureDirtySize]();

    if ((_dirtyFlags == nullptr) || (_textureDirtyFlags == nullptr)) {
        if (_grids != nullptr)
        {
            std::free(_grids);
        }

        if (_nextGrids != nullptr)
        {
            std::free(_nextGrids);
        }

        delete[] _texData;
        delete[] _dirtyFlags;
        delete[] _textureDirtyFlags;

        return false;
    }
#endif

    if (patternFile.has_value()) {
        if (!loadPatternFromFile(patternFile.value())) {
            Logger::error() << "Failed to load pattern from file: " << patternFile.value() << '\n';
            std::free(_grids);
            std::free(_nextGrids);
            delete[] _texData;
#ifdef ENABLE_DIRTY_TRACKING
            delete[] _dirtyFlags;
            delete[] _textureDirtyFlags;
#endif
            return false;
        }
    } else {
        initializeRandomGrids();
    }

#ifdef ENABLE_DIRTY_TRACKING
    std::memset(_dirtyFlags, true, _numSpecies * HEIGHT * BLOCKS_PER_ROW * sizeof(bool));
    for (int y = 0; y < HEIGHT; ++y)
    {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx)
        {
            _textureDirtyFlags[(y * BLOCKS_PER_ROW) + bx].store(true, std::memory_order_relaxed);
        }
    }
#endif

    _cellUpdateArena = std::make_unique<tbb::task_arena>(-1, 1, tbb::task_arena::priority::high);

    _threadLocalRNG = tbb::enumerable_thread_specific<Xorshift64>();

    _tex = _rdr->createTexture(WIDTH, HEIGHT);

#ifdef ENABLE_HISTORY
    saveCheckpoint();
#endif

    forceUpdateTexture();

    return _tex != 0;
}

auto Simulation::initHeadless(int numSpecies, std::optional<std::string> patternFile) -> bool
{
    _rdr = nullptr;
    _numSpecies = numSpecies;

    size_t totalRows = _numSpecies * GRID_HEIGHT;
    _grids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * totalRows));
    _nextGrids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * totalRows));

    if ((_grids == nullptr) || (_nextGrids == nullptr)) {
        if (_grids != nullptr)
        {
            std::free(_grids);
        }

        if (_nextGrids != nullptr)
        {
            std::free(_nextGrids);
        }

        return false;
    }

    std::memset(_grids, 0, sizeof(AlignedRow) * totalRows);
    std::memset(_nextGrids, 0, sizeof(AlignedRow) * totalRows);

    _texData = new unsigned char[WIDTH * HEIGHT]();

#ifdef ENABLE_DIRTY_TRACKING
    size_t dirtyFlagsSize = _numSpecies * HEIGHT * BLOCKS_PER_ROW;
    _dirtyFlags = new bool[dirtyFlagsSize]();

    size_t textureDirtySize = HEIGHT * BLOCKS_PER_ROW;
    _textureDirtyFlags = new std::atomic<bool>[textureDirtySize]();

    if ((_dirtyFlags == nullptr) || (_textureDirtyFlags == nullptr)) {
        if (_grids != nullptr)
        {
            std::free(_grids);
        }

        if (_nextGrids != nullptr)
        {
            std::free(_nextGrids);
        }

        delete[] _texData;
        delete[] _dirtyFlags;
        delete[] _textureDirtyFlags;

        return false;
    }
#endif

    if (patternFile.has_value()) {
        if (!loadPatternFromFile(patternFile.value())) {
            std::free(_grids);
            std::free(_nextGrids);
            delete[] _texData;
#ifdef ENABLE_DIRTY_TRACKING
            delete[] _dirtyFlags;
            delete[] _textureDirtyFlags;
#endif
            return false;
        }
    } else {
        initializeRandomGrids();
    }

#ifdef ENABLE_DIRTY_TRACKING
    std::memset(_dirtyFlags, true, _numSpecies * HEIGHT * BLOCKS_PER_ROW * sizeof(bool));
    for (int y = 0; y < HEIGHT; ++y)
    {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx)
        {
            _textureDirtyFlags[(y * BLOCKS_PER_ROW) + bx].store(true, std::memory_order_relaxed);
        }
    }
#endif

    _cellUpdateArena = std::make_unique<tbb::task_arena>(-1, 1, tbb::task_arena::priority::high);

    _threadLocalRNG = tbb::enumerable_thread_specific<Xorshift64>();

    _tex = 0;

#ifdef ENABLE_HISTORY
    saveCheckpoint();
#endif

    forceUpdateTexture();

    return true;
}

void Simulation::initializeRandomGrids()
{
#ifdef FIXED_SEED
    std::mt19937_64 rng(42);
#else
    std::mt19937_64 rng(std::chrono::steady_clock::now().time_since_epoch().count());
#endif

#ifdef UNIFORM_RANDOM_INIT
    std::uniform_int_distribution<int> speciesDist(0, _numSpecies - 1);

    for (int y = 0; y < HEIGHT; ++y)
    {
        for (int x = 0; x < WIDTH; ++x)
        {
            setCell(_grids, speciesDist(rng), y, x, true);
        }
    }
#else
    std::uniform_int_distribution<int> patchCountDist(100, 500);
    std::uniform_int_distribution<int> patchWidthDist(10, 50);
    std::uniform_int_distribution<int> patchHeightDist(10, 50);
    std::uniform_real_distribution<double> aliveProbDist(0, 1);
    std::uniform_int_distribution<int> xPosDist(0, WIDTH - 1);
    std::uniform_int_distribution<int> yPosDist(0, HEIGHT - 1);
    std::uniform_int_distribution<int> speciesDist(0, _numSpecies - 1);

    int numPatches = patchCountDist(rng);
    for (int p = 0; p < numPatches; ++p) {
        int centerX = xPosDist(rng);
        int centerY = yPosDist(rng);
        int patchW = patchWidthDist(rng);
        int patchH = patchHeightDist(rng);

        for (int dy = -patchH / 2; dy <= patchH / 2; ++dy) {
            for (int dx = -patchW / 2; dx <= patchW / 2; ++dx) {
                int nx = centerX + dx;
                int ny = centerY + dy;
                if (nx < 0 || nx >= WIDTH || ny < 0 || ny >= HEIGHT) continue;

                if (aliveProbDist(rng) < 0.5)
                    setCell(_grids, speciesDist(rng), ny, nx, true);
            }
        }
    }
#endif
}

auto Simulation::loadPatternFromFile(const std::string &filename) -> bool
{
    std::ifstream file(filename);
    if (!file.is_open()) {
        Logger::error() << "Failed to open pattern file: " << filename << '\n';
        return false;
    }

    int gridWidth = 0;
    int gridHeight = 0;
    int x = 0;
    int y = 0;
    int xOffset = 0;
    int yOffset = 0;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line[0] != '#' && !loadRLELine(line, gridWidth, gridHeight, x, y, xOffset, yOffset)) {
            Logger::error() << "Failed to parse RLE line: " << line << '\n';
            return false;
        }
    }
    return true;
}

auto Simulation::loadRLELine(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset) -> bool
{
    if (line[0] == 'x')
    {
        return parseRLEHeader(line, gridWidth, gridHeight, x, y, xOffset, yOffset);
    }

    int count = 0;
    for (char c : line) {
        if (std::isdigit(c) != 0) {
            count = (count * 10) + (c - '0');
        } else if (c == 'b' || c == 'o') {
            if (!processRLECell(c, count, x, y, xOffset, yOffset))
            {
                return false;
            }
        } else if (c == '$') {
            y += (count == 0 ? 1 : count);
            x = 0;
            count = 0;
        } else if (c == '!') {
            break;
        } else if (std::isspace(c) == 0) {
            Logger::error() << "Unknown character in RLE: " << c << '\n';
            return false;
        }
    }
    return true;
}

auto Simulation::parseRLEHeader(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset) -> bool
{
    int xVal = 0;
    int yVal = 0;

    if (sscanf(line.c_str(), "x = %d , y = %d", &xVal, &yVal) != 2) {
        Logger::error() << "Failed to parse RLE header" << '\n';
        return false;
    }

    gridWidth = xVal;
    gridHeight = yVal;
    xOffset = (WIDTH - gridWidth) / 2;
    yOffset = (HEIGHT - gridHeight) / 2;
    x = y = 0;
    return true;
}

auto Simulation::processRLECell(const char c, int &count, int &x, int &y, const int xOffset, const int yOffset) -> bool
{
    if (count == 0)
    {
        count = 1;
    }

    for (int i = 0; i < count; ++i) {
        const int gx = x + xOffset;
        const int gy = y + yOffset;
        if (c == 'o' && gx >= 0 && gx < WIDTH && gy >= 0 && gy < HEIGHT) {
            setCell(_grids, 0, gy, gx, true);
        } else if (c == 'o') {
            Logger::error() << "Pattern exceeds grid bounds at (" << gx << ", " << gy << ")" << '\n';
            return false;
        }
        ++x;
    }
    count = 0;
    return true;
}

inline void Simulation::addMaskVec(const SIMDBlock m, SIMDBlock &c1, SIMDBlock &c2, SIMDBlock &c4)
{
    const SIMDBlock carry = c1 & m;
    c1 ^= m;
    const SIMDBlock carry2 = c2 & carry;
    c2 ^= carry;
    c4 |= carry2;
    c2 |= carry;
}

inline void Simulation::applyRules(const unsigned char species, const int y, const int bx)
{
#ifdef WRAP_AROUND
    const Block * __restrict abovePtr = getGridRowPtr(_grids, species, (y - 1 + GRID_HEIGHT) % GRID_HEIGHT, bx);
    const Block * __restrict belowPtr = getGridRowPtr(_grids, species, (y + 1) % GRID_HEIGHT, bx);
#else
    const Block * __restrict abovePtr = getGridRowPtr(_grids, species, y - 1, bx);
    const Block * __restrict belowPtr = getGridRowPtr(_grids, species, y + 1, bx);
#endif
    const Block * __restrict herePtr = getGridRowPtr(_grids, species, y, bx);

    const SIMDBlock curVec = SIMDBlock::load(herePtr);
    const SIMDBlock leftLoad = SIMDBlock::load(herePtr - 1);
    const SIMDBlock rightLoad = SIMDBlock::load(herePtr + 1);

    const SIMDBlock leftWithCarry  = (curVec << 1) | (leftLoad >> 63);
    const SIMDBlock rightWithCarry = (curVec >> 1) | (rightLoad << 63);

    const SIMDBlock aboveVec = SIMDBlock::load(abovePtr);
    const SIMDBlock aboveLeftLoad = SIMDBlock::load(abovePtr - 1);
    const SIMDBlock aboveRightLoad = SIMDBlock::load(abovePtr + 1);

    const SIMDBlock belowVec = SIMDBlock::load(belowPtr);
    const SIMDBlock belowLeftLoad = SIMDBlock::load(belowPtr - 1);
    const SIMDBlock belowRightLoad = SIMDBlock::load(belowPtr + 1);

    SIMDBlock c1 = SIMDBlock::zero();
    SIMDBlock c2 = SIMDBlock::zero();
    SIMDBlock c4 = SIMDBlock::zero();

    addMaskVec(leftWithCarry, c1, c2, c4);
    addMaskVec(rightWithCarry, c1, c2, c4);

    addMaskVec(aboveVec, c1, c2, c4);
    const SIMDBlock aboveLeftWithCarry = (aboveVec << 1) | (aboveLeftLoad >> 63);
    const SIMDBlock aboveRightWithCarry = (aboveVec >> 1) | (aboveRightLoad << 63);
    addMaskVec(aboveLeftWithCarry, c1, c2, c4);
    addMaskVec(aboveRightWithCarry, c1, c2, c4);

    addMaskVec(belowVec, c1, c2, c4);
    const SIMDBlock belowLeftWithCarry = (belowVec << 1) | (belowLeftLoad >> 63);
    const SIMDBlock belowRightWithCarry = (belowVec >> 1) | (belowRightLoad << 63);
    addMaskVec(belowLeftWithCarry, c1, c2, c4);
    addMaskVec(belowRightWithCarry, c1, c2, c4);

    const SIMDBlock allOnes = SIMDBlock::ones();

    SIMDBlock is3a   = (c1 & c2) & andnot(c4, allOnes);
    SIMDBlock is2a   = andnot(c1, c2) & andnot(c4, allOnes);
    SIMDBlock nextA  = (curVec & (is2a | is3a)) | ((~curVec) & is3a);

#ifdef ENABLE_DIRTY_TRACKING
    const SIMDBlock changed = curVec ^ nextA;
    if (!changed.testz()) [[likely]] {
        alignas(64) uint64_t changedBlocks[SIMDBlock::lanes];
        changed.store(changedBlocks);

        for (int lane = 0; lane < SIMDBlock::lanes; ++lane)
        {
            if (changedBlocks[lane] != 0)
            {
                markBlockDirty(species, y, bx + lane);
            }
        }
    }
#endif

    nextA.store(getGridRowPtr(_nextGrids, species, y, bx));
}

// TODO: optimize with SIMD
inline void Simulation::resolveConflictsForRowBlock(const int y0, const int y1)
{
#ifndef ENABLE_HISTORY
    auto &rng = _threadLocalRNG.local();
#endif

    Block next[16];
    Block survivors[16];
    Block resolved[16];
    Block newCells[16];

    for (int y = y0; y < y1; ++y) {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx) {
#ifdef ENABLE_DIRTY_TRACKING
            bool anyDirty = false;
            for (int s = 0; s < _numSpecies && !anyDirty; ++s)
            {
                if (isBlockDirty(s, y, bx)) [[likely]]
                {
                    anyDirty = true;
                }
            }

            if (!anyDirty) [[unlikely]]
            {
                continue;
            }
#endif
            Block previouslyOccupiedMask = 0;
            Block survivorsMask = 0;
            Block birthCandidatesMask = 0;

            for (int s = 0; s < _numSpecies; ++s) {
                const Block p = getBlock(_grids, s, y, bx);
                const Block n = getBlock(_nextGrids, s, y, bx);
                next[s] = n;

                const Block surv = p & n;
                survivors[s] = surv;
                survivorsMask |= surv;
                previouslyOccupiedMask |= p;
                resolved[s] = 0;
            }

            if (survivorsMask == 0 && previouslyOccupiedMask == 0) [[unlikely]]
            {
                continue;
            }

            for (int s = 0; s < _numSpecies; ++s) {
                const Block newBits = next[s] & ~previouslyOccupiedMask;
                newCells[s] = newBits;
                birthCandidatesMask |= newBits;
            }

            if ((birthCandidatesMask | survivorsMask) == 0) [[unlikely]]
            {
                continue;
            }

            Block pending = birthCandidatesMask;
            while (pending != 0u)
            {
                const Block bit = pending & -pending;
                pending &= pending - 1;

                int winner = -1;
#ifndef ENABLE_HISTORY
                int count = 0;
#endif

                for (int s = 0; s < _numSpecies; ++s) {
                    if ((newCells[s] & bit) != 0u) [[likely]] {
#ifdef ENABLE_HISTORY
                        winner = s;
#else
                        ++count;
                        if (rng.randomUpto(count) == 0) [[unlikely]]
                        {
                            winner = s;
                        }
#endif
                    }
                }
                if (winner >= 0)
                {
                    resolved[winner] |= bit;
                }
            }

            for (int s = 0; s < _numSpecies; ++s) {
                const Block bits = survivors[s] | resolved[s];
                setBlock(_nextGrids, s, y, bx, bits);
            }

#ifdef ENABLE_DIRTY_TRACKING
            markTextureDirty(y, bx);
#endif
        }
    }
}

inline void Simulation::setCell(AlignedRow *const grid, const int species, const int y, const int x, const bool alive)
{
    const int bx = x >> 6;
    const int bit = x & 63;
    const int gridY = y + VERTICAL_PADDING;
    const int gridBx = bx + HORIZONTAL_PADDING;

    AlignedRow &row = grid[(species * GRID_HEIGHT) + gridY];
    if (alive)
    {
        row.data[gridBx] |= (1ULL << bit);
    }
    else
    {
        row.data[gridBx] &= ~(1ULL << bit);
    }
}

inline void Simulation::setBlock(AlignedRow *const grid, const int species, const int y, const int bx, const Block value)
{
    grid[(species * GRID_HEIGHT) + (y + VERTICAL_PADDING)].data[bx + HORIZONTAL_PADDING] = value;
}

inline auto Simulation::getGridRowPtr(AlignedRow *const grid, const int species, const int y, const int bx) -> Block *
{
    return &grid[(species * GRID_HEIGHT) + (y + VERTICAL_PADDING)].data[bx + HORIZONTAL_PADDING];
}

inline auto Simulation::getBlock(const AlignedRow *const grid, const int species, const int y, const int bx) -> Block
{
    return grid[(species * GRID_HEIGHT) + (y + VERTICAL_PADDING)].data[bx + HORIZONTAL_PADDING];
}

void Simulation::step()
{
    auto stepStartTime = std::chrono::steady_clock::now();

    _cellUpdateArena->execute([this] -> void {
        tbb::parallel_for(
            tbb::blocked_range<int>(0, HEIGHT, 32),
            [this](const tbb::blocked_range<int> &range) -> void {
                for (int s = 0; s < _numSpecies; ++s) {
                    for (int y = range.begin(); y < range.end(); ++y) {
                        if (y + 1 < range.end()) [[likely]]
                        {
                            __builtin_prefetch(getGridRowPtr(_grids, s, y + 1, 0), 0, 3);
                        }
#ifdef USE_AVX512
                        applyRules(s, y, 0);
                        applyRules(s, y, 8);
#else
                        applyRules(s, y, 0);
                        applyRules(s, y, 4);
                        applyRules(s, y, 8);
                        applyRules(s, y, 12);
#endif
                    }
                }

                resolveConflictsForRowBlock(range.begin(), range.end());
            }
        );
    });

    std::swap(_grids, _nextGrids);

#ifdef ENABLE_DIRTY_TRACKING
    resetDirtyFlags();
#endif

    auto stepEndTime = std::chrono::steady_clock::now();
    std::chrono::duration<double, std::milli> dur = stepEndTime - stepStartTime;
    _lastStepTime = dur.count();

    _currentStep++;

#ifdef ENABLE_HISTORY
    if (_currentStep % HISTORY_CHECKPOINT_INTERVAL == 0)
    {
        saveCheckpoint();
    }
#endif
}

void Simulation::stepBy(const size_t steps)
{
    for (size_t i = 0; i < steps; ++i)
    {
        step();
    }
}

void Simulation::randomizeGrid()
{
    size_t totalRows = _numSpecies * GRID_HEIGHT;
    std::memset(_grids, 0, sizeof(AlignedRow) * totalRows);
    std::memset(_nextGrids, 0, sizeof(AlignedRow) * totalRows);

    initializeRandomGrids();

    _currentStep = 0;

#ifdef ENABLE_DIRTY_TRACKING
    std::memset(_dirtyFlags, true, _numSpecies * HEIGHT * BLOCKS_PER_ROW * sizeof(bool));
    for (int y = 0; y < HEIGHT; ++y)
    {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx)
        {
            _textureDirtyFlags[(y * BLOCKS_PER_ROW) + bx].store(true, std::memory_order_relaxed);
        }
    }
#endif

#ifdef ENABLE_HISTORY
    for (auto &cp : _checkpoints)
    {
        std::free(cp.grids);
    }
    _checkpoints.clear();
    saveCheckpoint();
#endif
    forceUpdateTexture();
}

#ifdef ENABLE_HISTORY
void Simulation::goToStep(size_t targetStep)
{
    if (targetStep > _currentStep) {
        stepBy(targetStep - _currentStep);
        return;
    }

    if (_checkpoints.empty() || targetStep < _checkpoints.front().step) {
        Logger::error() << "Target step is out of range or no checkpoints available." << '\n';
        return;
    }

    size_t cpIndex = 0;
    for (size_t i = 0; i < _checkpoints.size(); ++i) {
        if (_checkpoints[i].step <= targetStep)
        {
            cpIndex = i;
        }
        else
        {
            break;
        }
    }

    const auto &cp = _checkpoints[cpIndex];

    size_t totalRows = _numSpecies * GRID_HEIGHT;
    std::memcpy(_grids, cp.grids, sizeof(AlignedRow) * totalRows);

    _currentStep = cp.step;

    while (_checkpoints.size() > cpIndex + 1)
    {
        removeNewestCheckpoint();
    }

    size_t stepsToDo = targetStep - _currentStep;
    if (stepsToDo != 0) {
        stepBy(stepsToDo);
    } else {
        forceUpdateTexture();
    }
}

void Simulation::stepBack()
{
    stepBackBy(1);
}

void Simulation::stepBackBy(size_t steps)
{
    if (steps == 0)
    {
        return;
    }

    size_t targetStep = 0;
    if (_currentStep < steps) {
        if (_checkpoints.empty())
        {
            Logger::error() << "Cannot step back: no checkpoints available." << '\n';
            return;
        }
        targetStep = _checkpoints.front().step;
    } else {
        targetStep = _currentStep - steps;
    }

    goToStep(targetStep);
}

void Simulation::saveCheckpoint()
{
    size_t totalRows = _numSpecies * GRID_HEIGHT;
    auto *checkpointGrids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * totalRows));

    if (checkpointGrids == nullptr) {
        Logger::error() << "Failed to allocate memory for checkpoint" << '\n';
        return;
    }

    std::memcpy(checkpointGrids, _grids, sizeof(AlignedRow) * totalRows);

    _checkpoints.push_back({ _currentStep, checkpointGrids });

    size_t maxSize = HISTORY_MAX_SIZE;
    if (!_checkpoints.empty() && _checkpoints.front().step == 0)
    {
        maxSize = HISTORY_MAX_SIZE + 1;
    }

    if (_checkpoints.size() > maxSize)
    {
        removeOldestCheckpoint();
    }
}

void Simulation::removeOldestCheckpoint()
{
    if (_checkpoints.empty())
    {
        return;
    }

    if (_checkpoints.size() <= 1)
    {
        return;
    }

    if (_checkpoints.front().step == 0 && _checkpoints.size() > 1) {
        std::free(_checkpoints[1].grids);
        _checkpoints.erase(_checkpoints.begin() + 1);
    } else if (_checkpoints.front().step != 0) {
        std::free(_checkpoints.front().grids);
        _checkpoints.pop_front();
    }
}

void Simulation::removeNewestCheckpoint()
{
    if (_checkpoints.empty())
    {
        return;
    }

    std::free(_checkpoints.back().grids);
    _checkpoints.pop_back();
}
#endif

auto Simulation::texture() const -> GLuint
{
    return _tex;
}

void Simulation::forceUpdateTexture()
{
    std::fill(_texData, _texData + (WIDTH * HEIGHT), 0);

    _cellUpdateArena->execute([this] -> void {
        tbb::parallel_for(
            tbb::blocked_range<int>(0, HEIGHT, 32),
            [this](const tbb::blocked_range<int>& range) -> void {
                for (int y = range.begin(); y < range.end(); ++y) {
                    for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx) {

                        for (int s = 0; s < _numSpecies; ++s) {
                            Block bits = getBlock(_grids, s, y, bx);
                            while (bits) {
                                Block bit = bits & -bits;
                                bits &= bits - 1;
                                int bitIndex = __builtin_ctzll(bit);
                                int x = (bx * 64) + bitIndex;
                                if (x >= 0 && x < WIDTH)
                                {
                                    _texData[(y * WIDTH) + x] = static_cast<unsigned char>(s + 1);
                                }
                            }
                        }
                    }
                }
            }
        );
    });
#ifdef ENABLE_DIRTY_TRACKING
    resetTextureDirtyFlags();
#endif
    updateTexture();
}

void Simulation::updateTexture()
{
    std::fill(_texData, _texData + (WIDTH * HEIGHT), 0);

    for (int y = 0; y < HEIGHT; ++y) {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx) {
            for (int s = 0; s < _numSpecies; ++s) {
                Block bits = getBlock(_grids, s, y, bx);
                while (bits != 0u)
                {
                    Block bit = bits & -bits;
                    bits &= bits - 1;
                    int bitIndex = __builtin_ctzll(bit);
                    int x = (bx * 64) + bitIndex;
                    if (x >= 0 && x < WIDTH)
                    {
                        _texData[(y * WIDTH) + x] = static_cast<unsigned char>(s + 1);
                    }
                }
            }
        }
    }

    _rdr->uploadTexture(_tex, _texData);
}

void Simulation::destroy()
{
    _cellUpdateArena.reset();

    if (_grids != nullptr) {
        std::free(_grids);
        _grids = nullptr;
    }
    if (_nextGrids != nullptr) {
        std::free(_nextGrids);
        _nextGrids = nullptr;
    }
    if (_texData != nullptr) {
        delete[] _texData;
        _texData = nullptr;
    }

#ifdef ENABLE_DIRTY_TRACKING
    if (_dirtyFlags != nullptr) {
        delete[] _dirtyFlags;
        _dirtyFlags = nullptr;
    }
    if (_textureDirtyFlags != nullptr) {
        delete[] _textureDirtyFlags;
        _textureDirtyFlags = nullptr;
    }
#endif

#ifdef ENABLE_HISTORY
    while (!_checkpoints.empty())
    {
        removeOldestCheckpoint();
    }
#endif

    _rdr->destroyTexture(_tex);
}

auto Simulation::getAliveCellCount() const -> size_t
{
    size_t count = 0;
    for (int s = 0; s < _numSpecies; ++s)
    {
        for (int y = 0; y < HEIGHT; ++y)
        {
            for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx)
            {
                count += __builtin_popcountll(getBlock(_grids, s, y, bx));
            }
        }
    }
    return count;
}

auto Simulation::getCurrentStep() const -> size_t
{
    return _currentStep;
}

auto Simulation::getLastStepTime() const -> double
{
    return _lastStepTime;
}

void Simulation::placeCells(const int centerX, const int centerY, const int patchSize, const uint8_t species, const bool dense, const bool randomSpecies)
{
    CellPlacementRequest request{
        .centerX=centerX,
        .centerY=centerY,
        .patchSize=patchSize,
        .species=species,
        .dense=dense,
        .randomSpecies=randomSpecies
    };

    if (tryEnqueueCellPlacement(request))
    {
        return;
    }

    std::lock_guard<tbb::spin_mutex> lock(_cellPlacementMutex);
    _pendingCellPlacements.push_back(request);
}

auto Simulation::tryEnqueueCellPlacement(const CellPlacementRequest &request) -> bool
{
    size_t tail = _cellPlacementTail.load(std::memory_order_relaxed);
    size_t nextTail = (tail + 1) % CELL_PLACEMENT_QUEUE_SIZE;

    if (nextTail == _cellPlacementHead.load(std::memory_order_acquire))
    {
        return false;
    }

    _cellPlacementQueue[tail] = request;
    _cellPlacementTail.store(nextTail, std::memory_order_release);
    return true;
}

auto Simulation::dequeueCellPlacements(CellPlacementRequest* buffer, size_t maxCount) -> size_t
{
    size_t count = 0;
    size_t head = _cellPlacementHead.load(std::memory_order_relaxed);
    size_t tail = _cellPlacementTail.load(std::memory_order_acquire);

    while (head != tail && count < maxCount) {
        buffer[count++] = _cellPlacementQueue[head];
        head = (head + 1) % CELL_PLACEMENT_QUEUE_SIZE;
    }

    if (count > 0)
    {
        _cellPlacementHead.store(head, std::memory_order_release);
    }

    return count;
}

void Simulation::processPendingCellPlacements()
{
    constexpr size_t BATCH_SIZE = 64;
    CellPlacementRequest batch[BATCH_SIZE];

    size_t count = dequeueCellPlacements(batch, BATCH_SIZE);
    for (size_t i = 0; i < count; ++i)
    {
        executeCellPlacement(batch[i]);
    }

    std::deque<CellPlacementRequest> requests;
    {
        std::lock_guard<tbb::spin_mutex> lock(_cellPlacementMutex);
        requests.swap(_pendingCellPlacements);
    }

    for (const auto &request : requests)
    {
        executeCellPlacement(request);
    }
}

void Simulation::executeCellPlacement(const CellPlacementRequest &request)
{
    auto &rng = _threadLocalRNG.local();
    int halfSize = request.patchSize / 2;

    for (int dy = -halfSize; dy <= halfSize; ++dy) {
        for (int dx = -halfSize; dx <= halfSize; ++dx) {
            int x = request.centerX + dx;
            int y = request.centerY + dy;

#ifdef WRAP_AROUND
            x = (x + WIDTH) % WIDTH;
            y = (y + HEIGHT) % HEIGHT;
#else
            if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT)
            {
                continue;
            }
#endif

            if (!request.dense && (rng.randomUpto(2) == 0))
            {
                continue;
            }

#ifdef ENABLE_DIRTY_TRACKING
            int bx = x >> 6;
            markTextureDirty(y, bx);
            for (int s = 0; s < _numSpecies; ++s)
            {
                markBlockDirty(s, y, bx);
            }
#endif

            for (int s = 0; s < _numSpecies; ++s) {
                setCell(_grids, s, y, x, false);
                setCell(_nextGrids, s, y, x, false);
            }
            if (request.species != 0) {
                int targetSpecies = request.randomSpecies ? rng.randomUpto(_numSpecies) : (request.species - 1);
                if (targetSpecies >= 0 && targetSpecies < _numSpecies) {
                    setCell(_grids, targetSpecies, y, x, true);
                    setCell(_nextGrids, targetSpecies, y, x, true);
                }
            }
        }
    }

    forceUpdateTexture();
}

#ifdef ENABLE_DIRTY_TRACKING
inline void Simulation::markBlockDirty(int species, int y, int bx)
{
    if (species >= 0 && species < _numSpecies && y >= 0 && y < HEIGHT && bx >= 0 && bx < BLOCKS_PER_ROW)
    {
        _dirtyFlags[(species * HEIGHT * BLOCKS_PER_ROW) + (y * BLOCKS_PER_ROW) + bx] = true;
    }
}

inline auto Simulation::isBlockDirty(int species, int y, int bx) const -> bool
{
    if (species >= 0 && species < _numSpecies && y >= 0 && y < HEIGHT && bx >= 0 && bx < BLOCKS_PER_ROW)
    {
        return _dirtyFlags[(species * HEIGHT * BLOCKS_PER_ROW) + (y * BLOCKS_PER_ROW) + bx];
    }
    return false;
}

inline void Simulation::markTextureDirty(int y, int bx)
{
    if (y >= 0 && y < HEIGHT && bx >= 0 && bx < BLOCKS_PER_ROW)
    {
        _textureDirtyFlags[(y * BLOCKS_PER_ROW) + bx].store(true, std::memory_order_relaxed);
    }
}

inline auto Simulation::isTextureDirty(int y, int bx) const -> bool
{
    if (y >= 0 && y < HEIGHT && bx >= 0 && bx < BLOCKS_PER_ROW)
    {
        return _textureDirtyFlags[(y * BLOCKS_PER_ROW) + bx].load(std::memory_order_relaxed);
    }
    return false;
}

void Simulation::resetDirtyFlags()
{
    size_t dirtyFlagsSize = _numSpecies * HEIGHT * BLOCKS_PER_ROW;
    std::memset(_dirtyFlags, 0, dirtyFlagsSize * sizeof(bool));
}

void Simulation::resetTextureDirtyFlags()
{
    for (int y = 0; y < HEIGHT; ++y)
    {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx)
        {
            _textureDirtyFlags[(y * BLOCKS_PER_ROW) + bx].store(false, std::memory_order_relaxed);
        }
    }
}

#endif

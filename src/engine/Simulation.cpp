#include "Logger.hpp"
#include "Parameters.hpp"
#include "Renderer.hpp"
#include "SIMD.hpp"
#include "Shader.hpp"
#include "Simulation.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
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
using gol::core::Logger;
using gol::core::WIDTH;
using gol::core::HEIGHT;
using gol::core::BLOCKS_PER_ROW;


auto Simulation::init(Renderer &r, std::optional<std::string> patternFile) -> bool
{
    _rdr = &r;

    _grids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * GRID_HEIGHT));
    _nextGrids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * GRID_HEIGHT));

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

    std::memset(_grids, 0, sizeof(AlignedRow) * GRID_HEIGHT);
    std::memset(_nextGrids, 0, sizeof(AlignedRow) * GRID_HEIGHT);

    _texData = new unsigned char[WIDTH * HEIGHT]();

    if (patternFile.has_value()) {
        if (!loadPatternFromFile(patternFile.value())) {
            Logger::error() << "Failed to load pattern from file: " << patternFile.value() << '\n';
            std::free(_grids);
            std::free(_nextGrids);
            delete[] _texData;

            return false;
        }
    } else {
        initializeRandomGrids();
    }

    _cellUpdateArena = std::make_unique<tbb::task_arena>(-1, 1, tbb::task_arena::priority::high);

    _tex = _rdr->createTexture(WIDTH, HEIGHT);

    forceUpdateTexture();

    return _tex != 0;
}

auto Simulation::initHeadless(std::optional<std::string> patternFile) -> bool
{
    _rdr = nullptr;

    _grids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * GRID_HEIGHT));
    _nextGrids = static_cast<AlignedRow*>(aligned_alloc(64, sizeof(AlignedRow) * GRID_HEIGHT));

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

    std::memset(_grids, 0, sizeof(AlignedRow) * GRID_HEIGHT);
    std::memset(_nextGrids, 0, sizeof(AlignedRow) * GRID_HEIGHT);

    _texData = new unsigned char[WIDTH * HEIGHT]();

    if (patternFile.has_value()) {
        if (!loadPatternFromFile(patternFile.value())) {
            std::free(_grids);
            std::free(_nextGrids);
            delete[] _texData;

            return false;
        }
    } else {
        initializeRandomGrids();
    }

    _cellUpdateArena = std::make_unique<tbb::task_arena>(-1, 1, tbb::task_arena::priority::high);

    _tex = 0;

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

    std::uniform_int_distribution<int> patchCountDist(100, 500);
    std::uniform_int_distribution<int> patchWidthDist(10, 50);
    std::uniform_int_distribution<int> patchHeightDist(10, 50);
    std::uniform_real_distribution<double> aliveProbDist(0, 1);
    std::uniform_int_distribution<int> xPosDist(0, WIDTH - 1);
    std::uniform_int_distribution<int> yPosDist(0, HEIGHT - 1);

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
                if (nx < 0 || nx >= WIDTH || ny < 0 || ny >= HEIGHT)
                {
                    continue;
                }

                if (aliveProbDist(rng) < 0.5)
                {
                    setCell(_grids, ny, nx, true);
                }
            }
        }
    }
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
            setCell(_grids, gy, gx, true);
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

inline void Simulation::applyRules(const int y, const int bx)
{
#ifdef WRAP_AROUND
    const Block * __restrict abovePtr = getGridRowPtr(_grids, (y - 1 + GRID_HEIGHT) % GRID_HEIGHT, bx);
    const Block * __restrict belowPtr = getGridRowPtr(_grids, (y + 1) % GRID_HEIGHT, bx);
#else
    const Block * __restrict abovePtr = getGridRowPtr(_grids, y - 1, bx);
    const Block * __restrict belowPtr = getGridRowPtr(_grids, y + 1, bx);
#endif
    const Block * __restrict herePtr = getGridRowPtr(_grids, y, bx);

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

    nextA.store(getGridRowPtr(_nextGrids, y, bx));
}

inline void Simulation::setCell(AlignedRow *const grid, const int y, const int x, const bool alive)
{
    const int bx = x >> 6;
    const int bit = x & 63;
    const int gridY = y + VERTICAL_PADDING;
    const int gridBx = bx + HORIZONTAL_PADDING;

    AlignedRow &row = grid[gridY];
    if (alive)
    {
        row.data[gridBx] |= (1ULL << bit);
    }
    else
    {
        row.data[gridBx] &= ~(1ULL << bit);
    }
}

inline void Simulation::setBlock(AlignedRow *const grid, const int y, const int bx, const Block value)
{
    grid[y + VERTICAL_PADDING].data[bx + HORIZONTAL_PADDING] = value;
}

inline auto Simulation::getGridRowPtr(AlignedRow *const grid, const int y, const int bx) -> Block *
{
    return &grid[y + VERTICAL_PADDING].data[bx + HORIZONTAL_PADDING];
}

inline auto Simulation::getBlock(const AlignedRow *const grid, const int y, const int bx) -> Block
{
    return grid[y + VERTICAL_PADDING].data[bx + HORIZONTAL_PADDING];
}

void Simulation::step()
{
    auto stepStartTime = std::chrono::steady_clock::now();

    _cellUpdateArena->execute([this] -> void {
        tbb::parallel_for(
            tbb::blocked_range<int>(0, HEIGHT, 32),
            [this](const tbb::blocked_range<int> &range) -> void {
                for (int y = range.begin(); y < range.end(); ++y)
                {
                    if (y + 1 < range.end()) [[likely]]
                    {
                        __builtin_prefetch(getGridRowPtr(_grids, y + 1, 0), 0, 3);
                    }
#ifdef USE_AVX512
                    applyRules(y, 0);
                    applyRules(y, 8);
#else
                    applyRules(y, 0);
                    applyRules(y, 4);
                    applyRules(y, 8);
                    applyRules(y, 12);
#endif
                }
            }
        );
    });

    std::swap(_grids, _nextGrids);

    auto stepEndTime = std::chrono::steady_clock::now();
    std::chrono::duration<double, std::milli> dur = stepEndTime - stepStartTime;
    _lastStepTime = dur.count();

    _currentStep++;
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
    std::memset(_grids, 0, sizeof(AlignedRow) * GRID_HEIGHT);
    std::memset(_nextGrids, 0, sizeof(AlignedRow) * GRID_HEIGHT);

    initializeRandomGrids();

    _currentStep = 0;

    forceUpdateTexture();
}

auto Simulation::texture() const -> GLuint
{
    return _tex;
}

void Simulation::forceUpdateTexture()
{
    std::fill(_texData, _texData + (WIDTH * HEIGHT), 0);

    _cellUpdateArena->execute([this] -> void
    {
        tbb::parallel_for(
            tbb::blocked_range<int>(0, HEIGHT, 32),
            [this](const tbb::blocked_range<int>& range) -> void
            {
                for (int y = range.begin(); y < range.end(); ++y)
                {
                    for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx)
                    {
                        Block bits = getBlock(_grids, y, bx);
                        while (bits) {
                            Block bit = bits & -bits;
                            bits &= bits - 1;
                            int bitIndex = __builtin_ctzll(bit);
                            int x = (bx * 64) + bitIndex;
                            if (x >= 0 && x < WIDTH)
                            {
                                _texData[(y * WIDTH) + x] = 1;
                            }
                        }
                    }
                }
            }
        );
    });

    updateTexture();
}

void Simulation::updateTexture()
{
    std::fill(_texData, _texData + (WIDTH * HEIGHT), 0);

    for (int y = 0; y < HEIGHT; ++y) {
        for (int bx = 0; bx < BLOCKS_PER_ROW; ++bx) {
            Block bits = getBlock(_grids, y, bx);
            while (bits != 0u)
            {
                Block bit = bits & -bits;
                bits &= bits - 1;
                int bitIndex = __builtin_ctzll(bit);
                int x = (bx * 64) + bitIndex;
                if (x >= 0 && x < WIDTH)
                {
                    _texData[(y * WIDTH) + x] = 1;
                }
            }
        }
    }

    Renderer::uploadTexture(_tex, _texData);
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

    Renderer::destroyTexture(_tex);
}

auto Simulation::getLastStepTime() const -> double
{
    return _lastStepTime;
}

auto Simulation::getCurrentStep() const -> size_t
{
    return _currentStep;
}

#include "Life/Engine.hpp"

#include "Life/CpuEngine.hpp"
#include "Life/CpuKernel.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"
#include "Life/Pattern.hpp"

#include <cctype>
#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

auto referenceAdvance(
    const Life::Grid& grid, int generations
) -> Life::Grid
{
    const auto stride = grid.width() + 2;

    const auto position = [stride](int x, int y) -> std::size_t {
        const auto offset = ((y + 1) * stride) + x + 1;

        return static_cast<std::size_t>(offset);
    };

    std::vector<char> cells(position(0, grid.height() + 1));

    for (auto y = 0; y < grid.height(); ++y)
    {
        for (auto x = 0; x < grid.width(); ++x)
        {
            cells.at(position(x, y)) = grid.isAlive(x, y) ? 1 : 0;
        }
    }

    for (auto generation = 0; generation < generations; ++generation)
    {
        const auto current = cells;

        for (auto y = 0; y < grid.height(); ++y)
        {
            for (auto x = 0; x < grid.width(); ++x)
            {
                const auto* cell = &current[position(x, y)];

                const auto neighbors = cell[-stride - 1] + cell[-stride] + cell[-stride + 1] +
                                       cell[-1] + cell[1] + cell[stride - 1] + cell[stride] +
                                       cell[stride + 1];

                const auto survives = neighbors == 2 && *cell == 1;

                cells[position(x, y)] = neighbors == 3 || survives ? 1 : 0;
            }
        }
    }

    Life::Grid result(grid.width(), grid.height());

    for (auto y = 0; y < grid.height(); ++y)
    {
        for (auto x = 0; x < grid.width(); ++x)
        {
            if (cells.at(position(x, y)) == 1)
            {
                result.revive(x, y);
            }
        }
    }

    return result;
}

auto testedEngines() -> std::vector<Life::EngineOption>
{
    using enum Life::CpuKernel;

    auto options = Life::availableEngines();

    const auto addCpu = [&](std::string name, const Life::CpuOptions& cpu) -> void {
        if (Life::isSupported(cpu.kernel))
        {
            options.push_back(
                {.name = std::move(name),
                 .create = [cpu](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
                     return std::make_unique<Life::CpuEngine>(grid, cpu);
                 }}
            );
        }
    };

    const auto addGpu = [&](std::string name, const Life::GpuOptions& gpu) -> void {
        if (Life::GpuEngine::isSupported(gpu))
        {
            options.push_back(
                {.name = std::move(name),
                 .create = [gpu](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
                     return std::make_unique<Life::GpuEngine>(grid, gpu);
                 }}
            );
        }
    };

    for (const auto threadCount : {1, 3, 64})
    {
        addCpu("CPU threads " + std::to_string(threadCount), {.threadCount = threadCount});
    }

    for (const auto& [name, kernel] :
         {std::pair{"BytesBranching", BytesBranching},
          std::pair{"Bytes", Bytes},
          std::pair{"BytesAvx2", BytesAvx2},
          std::pair{"BytesAvx512", BytesAvx512},
          std::pair{"BitsAvx512Basic", BitsAvx512Basic},
          std::pair{"BitsAvx512FunnelShift", BitsAvx512FunnelShift},
          std::pair{"BitsAvx512TernaryLogic", BitsAvx512TernaryLogic}})
    {
        addCpu(name, {.kernel = kernel, .threadCount = 3});
    }

    addCpu("CPU not pinned", {.threadCount = 3, .isPinned = false});

    for (const auto threadCount : {3, 64})
    {
        addCpu(
            "CPU bands by speed " + std::to_string(threadCount),
            {.threadCount = threadCount, .sizesBandsBySpeed = true}
        );
    }

    for (const auto generations : {1, 5, 64})
    {
        addCpu(
            "CPU generations " + std::to_string(generations),
            {.threadCount = 3, .generationsPerPass = generations}
        );
    }

    for (const auto rows : {1, 4, 1024})
    {
        addCpu("CPU tile " + std::to_string(rows), {.threadCount = 3, .rowsPerTile = rows});
    }

    for (auto device = 0; std::cmp_less(device, Life::GpuEngine::deviceNames().size()); ++device)
    {
        const auto prefix = "GPU " + std::to_string(device);

        addGpu(prefix + " generations 1", {.device = device, .generationsPerPass = 1});

        addGpu(prefix + " generations 5", {.device = device, .generationsPerPass = 5});

        addGpu(prefix + " rows 16", {.device = device, .rowsPerItem = 16});

        addGpu(prefix + " items 256", {.device = device, .itemsPerGroup = 256, .rowsPerItem = 2});
    }

    return options;
}

class EngineTest : public testing::TestWithParam<Life::EngineOption>
{
};

TEST_P(
    EngineTest, MatchesReference
)
{
    for (const auto& [width, height] : {std::pair{512, 1}, {512, 7}, {1024, 64}, {1536, 33}})
    {
        const auto start = Life::Grid::random(width, height, 42);

        const auto engine = GetParam().create(start);

        engine->advance(1);

        EXPECT_EQ(engine->grid(), referenceAdvance(start, 1));

        engine->advance(6);

        EXPECT_EQ(engine->grid(), referenceAdvance(start, 7));
    }
}

TEST_P(
    EngineTest, MatchesReferenceOverSeveralPasses
)
{
    static const auto start = Life::Grid::random(512, 500, 42);

    static const auto expected = referenceAdvance(start, 40);

    const auto engine = GetParam().create(start);

    engine->advance(40);

    EXPECT_EQ(engine->grid(), expected);
}

TEST_P(
    EngineTest, GliderCrossesBlocksAndLanes
)
{
    constexpr auto generations = 64;

    Life::Grid start(1024, 64);

    Life::Grid expected(1024, 64);

    for (const auto& [x, y] : Life::parseRle("x = 3, y = 3\nbo$2bo$3o!").cells)
    {
        start.revive(504 + x, 8 + y);

        expected.revive(504 + x + (generations / 4), 8 + y + (generations / 4));
    }

    const auto engine = GetParam().create(start);

    engine->advance(generations);

    EXPECT_EQ(engine->grid(), expected);
}

TEST_P(
    EngineTest, LoadReplacesTheGrid
)
{
    const auto engine = GetParam().create(Life::Grid::random(512, 64, 1));

    engine->advance(3);

    const auto replacement = Life::Grid::random(1024, 16, 2);

    engine->load(replacement);

    EXPECT_EQ(engine->grid(), replacement);

    engine->advance(5);

    EXPECT_EQ(engine->grid(), referenceAdvance(replacement, 5));
}

TEST(
    EngineOptionsTest, RejectsInvalidOptions
)
{
    const Life::Grid grid(512, 1);

    EXPECT_THROW(Life::CpuEngine(grid, {.threadCount = 0}), std::invalid_argument);

    EXPECT_THROW(Life::CpuEngine(grid, {.rowsPerTile = 0}), std::invalid_argument);

    if (!Life::GpuEngine::deviceNames().empty())
    {
        EXPECT_FALSE(Life::GpuEngine::isSupported({.generationsPerPass = 33}));

        EXPECT_FALSE(Life::GpuEngine::isSupported({.rowsPerItem = 1}));
    }
}

INSTANTIATE_TEST_SUITE_P(
    AvailableEngines,
    EngineTest,
    testing::ValuesIn(testedEngines()),
    [](const testing::TestParamInfo<Life::EngineOption>& info) -> std::string {
        auto name = info.param.name;

        std::erase_if(name, [](unsigned char character) -> bool {
            return std::isalnum(character) == 0;
        });

        return name;
    }
);

} // namespace

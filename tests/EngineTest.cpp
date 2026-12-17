#include "Life/Engine.hpp"

#include "Life/CpuEngine.hpp"
#include "Life/Grid.hpp"
#include "Life/Pattern.hpp"

#include <cctype>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

auto countNeighbors(
    const Life::Grid& grid, int x, int y
) -> int
{
    auto count = 0;

    for (auto row = y - 1; row <= y + 1; ++row)
    {
        for (auto column = x - 1; column <= x + 1; ++column)
        {
            if ((row != y || column != x) && grid.contains(column, row) &&
                grid.isAlive(column, row))
            {
                ++count;
            }
        }
    }

    return count;
}

auto referenceAdvance(
    Life::Grid grid, int generations
) -> Life::Grid
{
    for (auto generation = 0; generation < generations; ++generation)
    {
        Life::Grid next(grid.width(), grid.height());

        for (auto y = 0; y < grid.height(); ++y)
        {
            for (auto x = 0; x < grid.width(); ++x)
            {
                const auto neighbors = countNeighbors(grid, x, y);

                if (neighbors == 3 || (neighbors == 2 && grid.isAlive(x, y)))
                {
                    next.revive(x, y);
                }
            }
        }

        grid = next;
    }

    return grid;
}

auto testedEngines() -> std::vector<Life::EngineOption>
{
    auto options = Life::availableEngines();

    for (const auto threadCount : {1, 3, 64})
    {
        options.push_back(
            {.name = "CPU threads " + std::to_string(threadCount),
             .create = [threadCount](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
                 return std::make_unique<Life::CpuEngine>(grid, Life::Simd::None, threadCount);
             }}
        );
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

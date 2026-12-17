#include "Life/Pattern.hpp"

#include "Life/Grid.hpp"

#include <filesystem>
#include <gtest/gtest.h>
#include <stdexcept>
#include <vector>

namespace
{

TEST(
    PatternTest, ParsesRunsLinesAndComments
)
{
    const auto pattern = Life::parseRle("#N Test\nx = 4, y = 3, rule = B3/S23\nb2o$$\n3bo!");

    EXPECT_EQ(pattern.width, 4);

    EXPECT_EQ(pattern.height, 3);

    EXPECT_EQ(pattern.cells, (std::vector<Life::Cell>{{1, 0}, {2, 0}, {3, 2}}));
}

TEST(
    PatternTest, RejectsInvalidText
)
{
    EXPECT_THROW(static_cast<void>(Life::parseRle("")), std::runtime_error);

    EXPECT_THROW(static_cast<void>(Life::parseRle("bo!")), std::runtime_error);

    EXPECT_THROW(static_cast<void>(Life::parseRle("x = 1, y = 1\nz!")), std::runtime_error);

    EXPECT_THROW(static_cast<void>(Life::parseRle("x = 1, y = 1\no")), std::runtime_error);
}

TEST(
    PatternTest, PlacesPatternAtCenter
)
{
    Life::Grid grid(512, 9);

    Life::placeAtCenter(Life::parseRle("x = 2, y = 1\n2o!"), grid);

    EXPECT_TRUE(grid.isAlive(255, 4));

    EXPECT_TRUE(grid.isAlive(256, 4));
}

TEST(
    PatternTest, RejectsPatternLargerThanGrid
)
{
    Life::Grid grid(512, 2);

    EXPECT_THROW(
        Life::placeAtCenter(Life::parseRle("x = 1, y = 5\no4$o!"), grid), std::runtime_error
    );
}

TEST(
    PatternTest, LoadsIncludedPatterns
)
{
    EXPECT_EQ(
        Life::loadRle(std::filesystem::path(PATTERNS_DIRECTORY) / "acorn.rle").cells.size(), 7
    );

    EXPECT_EQ(
        Life::loadRle(std::filesystem::path(PATTERNS_DIRECTORY) / "gosper-glider-gun.rle")
            .cells.size(),
        36
    );
}

} // namespace

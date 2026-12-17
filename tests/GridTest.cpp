#include "Life/Grid.hpp"

#include <gtest/gtest.h>
#include <stdexcept>

namespace
{

TEST(
    GridTest, RejectsInvalidSizes
)
{
    EXPECT_THROW(Life::Grid(0, 8), std::invalid_argument);

    EXPECT_THROW(Life::Grid(512, 0), std::invalid_argument);

    EXPECT_THROW(Life::Grid(500, 8), std::invalid_argument);
}

TEST(
    GridTest, RevivesOnlyTheRequestedCell
)
{
    Life::Grid grid(512, 4);

    grid.revive(64, 2);

    for (auto y = 0; y < grid.height(); ++y)
    {
        for (auto x = 0; x < grid.width(); ++x)
        {
            EXPECT_EQ(grid.isAlive(x, y), x == 64 && y == 2);
        }
    }
}

TEST(
    GridTest, RandomGridDependsOnlyOnTheSeed
)
{
    EXPECT_EQ(Life::Grid::random(512, 64, 1), Life::Grid::random(512, 64, 1));

    EXPECT_NE(Life::Grid::random(512, 64, 1), Life::Grid::random(512, 64, 2));
}

} // namespace

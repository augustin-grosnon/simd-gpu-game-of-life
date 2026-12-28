#include "Cpu/Bands.hpp"

#include <gtest/gtest.h>
#include <vector>

namespace
{

TEST(
    BandsTest, SplitsRowsEqually
)
{
    EXPECT_EQ(Life::equalBands(10, 3), (std::vector{0, 3, 6, 10}));
}

TEST(
    BandsTest, SplitsRowsBySpeed
)
{
    EXPECT_EQ(Life::bandsBySpeed(400, 10, {1.0, 0.5, 0.5}), (std::vector{0, 200, 300, 400}));

    EXPECT_EQ(Life::bandsBySpeed(7, 7, {1.0}), (std::vector{0, 7}));
}

TEST(
    BandsTest, KeepsEveryBandAboveTheSmallestSize
)
{
    EXPECT_EQ(Life::bandsBySpeed(400, 40, {1.0, 0.001, 0.5}), (std::vector{0, 240, 280, 400}));

    EXPECT_EQ(Life::bandsBySpeed(120, 40, {1.0, 0.001, 0.5}), (std::vector{0, 40, 80, 120}));
}

} // namespace

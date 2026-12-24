#include "Life/Profile.hpp"

#include "Life/CpuEngine.hpp"
#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace
{

constexpr auto text = "# made by a test\r\n"
                      "cpu Some CPU @ 2.40GHz\r\n"
                      "gpu Some(R) GPU\n"
                      "\n"
                      "cpu-settings 512 2 16 64\n"
                      "cpu-settings 4096 8 32 4\n"
                      "gpu-settings 512 8 32 16\n";

TEST(
    ProfileTest, ParsesNamesAndSettings
)
{
    const auto profile = Life::parseProfile(text);

    EXPECT_EQ(profile.cpu, "Some CPU @ 2.40GHz");

    EXPECT_EQ(profile.gpu, "Some(R) GPU");

    EXPECT_EQ(
        profile.cpuSettings.at(4096),
        (Life::CpuSettings{.threadCount = 8, .generationsPerPass = 32, .rowsPerTile = 4})
    );

    EXPECT_EQ(
        profile.gpuSettings.at(512),
        (Life::GpuSettings{.generationsPerPass = 8, .itemsPerGroup = 32, .rowsPerItem = 16})
    );
}

TEST(
    ProfileTest, RejectsInvalidText
)
{
    for (const auto* line :
         {"other 1", "cpu-settings 512 2 16", "cpu-settings 512 0 16 64", "gpu-settings 512 a 1 1"})
    {
        EXPECT_THROW(static_cast<void>(Life::parseProfile(line)), std::runtime_error);
    }
}

TEST(
    ProfileTest, UsesTheNearestGridSize
)
{
    const auto profile = Life::parseProfile(text);

    const auto threadsFor = [&](int width, int height) -> int {
        return Life::tuned(Life::CpuOptions{}, profile, Life::Grid(width, height)).threadCount;
    };

    EXPECT_EQ(threadsFor(512, 1), 2);

    EXPECT_EQ(threadsFor(1024, 1024), 2);

    EXPECT_EQ(threadsFor(2048, 2048), 8);

    EXPECT_EQ(threadsFor(8192, 4096), 8);

    EXPECT_EQ(Life::tuned(Life::CpuOptions{}, {}, Life::Grid(512, 1)), Life::CpuOptions{});
}

TEST(
    ProfileTest, AppliesOnlyToTheSameCpu
)
{
    EXPECT_THROW(
        static_cast<void>(Life::availableEngines(Life::parseProfile(text))), std::invalid_argument
    );

    auto profile = Life::parseProfile(text);

    profile.cpu = Life::systemInfo().cpu;

    const auto engines = Life::availableEngines(profile);

    EXPECT_TRUE(engines.front().name.ends_with(", tuned"));

    const auto start = Life::Grid::random(1024, 300, 1);

    const auto normal = Life::availableEngines().front().create(start);

    const auto tuned = engines.front().create(start);

    normal->advance(40);

    tuned->advance(40);

    EXPECT_EQ(tuned->grid(), normal->grid());
}

} // namespace

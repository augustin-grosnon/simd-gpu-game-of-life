#ifndef LIFE_PROFILE_HPP
#define LIFE_PROFILE_HPP

#include "Life/CpuEngine.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace Life
{

struct CpuSettings
{
    int threadCount = 1;

    int generationsPerPass = 1;

    int rowsPerTile = 1;

    auto operator==(const CpuSettings&) const -> bool = default;
};

struct GpuSettings
{
    int generationsPerPass = 1;

    int itemsPerGroup = 1;

    int rowsPerItem = 1;

    auto operator==(const GpuSettings&) const -> bool = default;
};

// * the settings are stored by grid side.
struct Profile
{
    std::string cpu;

    std::string gpu;

    std::map<int, CpuSettings> cpuSettings;

    std::map<int, GpuSettings> gpuSettings;
};

[[nodiscard]]
auto parseProfile(std::string_view text) -> Profile;

[[nodiscard]]
auto loadProfile(const std::filesystem::path& path) -> Profile;

[[nodiscard]]
auto tuned(CpuOptions options, const Profile& profile, const Grid& grid) -> CpuOptions;

[[nodiscard]]
auto tuned(GpuOptions options, const Profile& profile, const Grid& grid) -> GpuOptions;

} // namespace Life

#endif // LIFE_PROFILE_HPP

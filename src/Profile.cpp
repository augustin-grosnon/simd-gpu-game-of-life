#include "Life/Profile.hpp"

#include "Life/CpuEngine.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <istream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace Life
{

namespace
{

auto parseSettings(
    std::istream& line, int& size, int& first, int& second, int& third
) -> void
{
    line >> size >> first >> second >> third;

    if (!line || std::min({size, first, second, third}) < 1)
    {
        throw std::runtime_error("Profile: each settings line needs 4 positive numbers");
    }
}

template <typename Settings>
auto nearest(
    const std::map<int, Settings>& settings, const Grid& grid
) -> const Settings*
{
    const auto side = std::sqrt(static_cast<double>(grid.width()) * grid.height());

    const auto found = std::ranges::min_element(settings, {}, [side](const auto& entry) -> double {
        return std::abs(std::log(entry.first / side));
    });

    return found == settings.end() ? nullptr : &found->second;
}

} // namespace

auto parseProfile(
    std::string_view text
) -> Profile
{
    Profile profile;

    std::istringstream lines{std::string(text)};

    for (std::string content; std::getline(lines, content);)
    {
        if (content.ends_with('\r'))
        {
            content.pop_back();
        }

        if (content.empty() || content.starts_with('#'))
        {
            continue;
        }

        std::istringstream line(content);

        std::string kind;

        line >> kind >> std::ws;

        auto size = 0;

        if (kind == "cpu")
        {
            std::getline(line, profile.cpu);
        }
        else if (kind == "gpu")
        {
            std::getline(line, profile.gpu);
        }
        else if (kind == "cpu-settings")
        {
            CpuSettings settings;

            parseSettings(
                line, size, settings.threadCount, settings.generationsPerPass, settings.rowsPerTile
            );

            profile.cpuSettings[size] = settings;
        }
        else if (kind == "gpu-settings")
        {
            GpuSettings settings;

            parseSettings(
                line,
                size,
                settings.generationsPerPass,
                settings.itemsPerGroup,
                settings.rowsPerItem
            );

            profile.gpuSettings[size] = settings;
        }
        else
        {
            throw std::runtime_error(std::format("Profile: unexpected line '{}'", content));
        }
    }

    return profile;
}

auto loadProfile(
    const std::filesystem::path& path
) -> Profile
{
    const std::ifstream file(path);

    if (!file)
    {
        throw std::runtime_error(std::format("Cannot open {}", path.string()));
    }

    std::ostringstream text;

    text << file.rdbuf();

    return parseProfile(text.str());
}

auto tuned(
    CpuOptions options, const Profile& profile, const Grid& grid
) -> CpuOptions
{
    if (const auto* settings = nearest(profile.cpuSettings, grid))
    {
        options.threadCount = settings->threadCount;

        options.generationsPerPass = settings->generationsPerPass;

        options.rowsPerTile = settings->rowsPerTile;
    }

    return options;
}

auto tuned(
    GpuOptions options, const Profile& profile, const Grid& grid
) -> GpuOptions
{
    if (const auto* settings = nearest(profile.gpuSettings, grid))
    {
        options.generationsPerPass = settings->generationsPerPass;

        options.itemsPerGroup = settings->itemsPerGroup;

        options.rowsPerItem = settings->rowsPerItem;
    }

    return options;
}

} // namespace Life

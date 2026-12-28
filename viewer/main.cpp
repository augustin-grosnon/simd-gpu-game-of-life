#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Life/Pattern.hpp"
#include "Life/Profile.hpp"
#include "Viewer.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <exception>
#include <format>
#include <iostream>
#include <iterator>
#include <optional>
#include <random>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr auto usage =
    "Usage: game-of-life [--engine name] [--size cells] [--profile file] [pattern.rle]";

struct Options
{
    std::string engine;

    int size = 1024;

    Life::Profile profile;

    std::optional<std::string> pattern;
};

auto parseOptions(
    std::span<char*> arguments
) -> Options
{
    Options options;

    for (auto argument = arguments.begin(); argument != arguments.end(); ++argument)
    {
        const std::string_view name(*argument);

        if (name == "--engine" || name == "--size" || name == "--profile")
        {
            if (++argument == arguments.end())
            {
                throw std::invalid_argument(usage);
            }

            if (name == "--engine")
            {
                options.engine = *argument;
            }
            else if (name == "--profile")
            {
                options.profile = Life::loadProfile(*argument);
            }
            else
            {
                options.size = std::stoi(*argument);
            }
        }
        else if (name.starts_with("-"))
        {
            throw std::invalid_argument(usage);
        }
        else
        {
            options.pattern = name;
        }
    }

    return options;
}

auto createGrid(
    const Options& options
) -> Life::Grid
{
    if (!options.pattern)
    {
        return Life::Grid::random(options.size, options.size, std::random_device{}());
    }

    Life::Grid grid(options.size, options.size);

    Life::placeAtCenter(Life::loadRle(*options.pattern), grid);

    return grid;
}

auto containsIgnoringCase(
    std::string_view text, std::string_view searched
) -> bool
{
    const auto isSame = [](unsigned char left, unsigned char right) -> bool {
        return std::tolower(left) == std::tolower(right);
    };

    return !std::ranges::search(text, searched, isSame).empty() || searched.empty();
}

auto findEngine(
    const std::vector<Life::EngineOption>& engines, std::string_view name
) -> std::size_t
{
    const auto found = std::ranges::find_if(engines, [name](const auto& engine) -> bool {
        return containsIgnoringCase(engine.name, name);
    });

    if (found != engines.end())
    {
        return static_cast<std::size_t>(std::distance(engines.begin(), found));
    }

    auto message = std::format("No engine matches '{}'. Available engines:", name);

    for (const auto& engine : engines)
    {
        message += "\n  " + engine.name;
    }

    throw std::invalid_argument(message);
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        const auto options =
            parseOptions(std::span(argv, static_cast<std::size_t>(argc)).subspan(1));

        auto engines = Life::availableEngines(options.profile);

        const auto selected = findEngine(engines, options.engine);

        Life::Viewer(createGrid(options), std::move(engines), selected).run();
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';

        return 1;
    }

    return 0;
}

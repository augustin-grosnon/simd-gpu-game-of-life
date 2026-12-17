#ifndef LIFE_PATTERN_HPP
#define LIFE_PATTERN_HPP

#include "Life/Grid.hpp"

#include <filesystem>
#include <string_view>
#include <vector>

namespace Life
{

struct Cell
{
    int x = 0;

    int y = 0;

    auto operator==(const Cell&) const -> bool = default;
};

struct Pattern
{
    int width = 0;

    int height = 0;

    std::vector<Cell> cells;
};

[[nodiscard]]
auto parseRle(std::string_view text) -> Pattern;

[[nodiscard]]
auto loadRle(const std::filesystem::path& path) -> Pattern;

auto placeAtCenter(const Pattern& pattern, Grid& grid) -> void;

} // namespace Life

#endif // LIFE_PATTERN_HPP

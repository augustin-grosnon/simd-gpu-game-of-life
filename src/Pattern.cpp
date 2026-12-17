#include "Life/Pattern.hpp"

#include "Life/Grid.hpp"

#include <cctype>
#include <filesystem>
#include <format>
#include <fstream>
#include <istream>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace Life
{

namespace
{

auto parseHeader(
    const std::string& line
) -> Pattern
{
    Pattern pattern;

    std::istringstream stream(line);

    char x{};

    char y{};

    char symbol{};

    stream >> x >> symbol >> pattern.width >> symbol >> y >> symbol >> pattern.height;

    if (!stream || x != 'x' || y != 'y')
    {
        throw std::runtime_error("RLE pattern: expected a header such as 'x = 3, y = 3'");
    }

    return pattern;
}

auto parseCells(
    std::istream& stream, Pattern& pattern
) -> void
{
    Cell position;

    auto count = 0;

    for (const auto character : std::views::istream<char>(stream))
    {
        if (std::isdigit(static_cast<unsigned char>(character)) != 0)
        {
            count = (count * 10) + (character - '0');

            continue;
        }

        const auto length = count == 0 ? 1 : std::exchange(count, 0);

        switch (character)
        {
        case 'b':
            position.x += length;
            break;

        case 'o':
            for (auto cell = 0; cell < length; ++cell)
            {
                pattern.cells.push_back(position);

                ++position.x;
            }
            break;

        case '$':
            position = {.x = 0, .y = position.y + length};
            break;

        case '!':
            return;

        default:
            throw std::runtime_error(
                std::format("RLE pattern: unexpected character '{}'", character)
            );
        }
    }

    throw std::runtime_error("RLE pattern: missing '!' at the end");
}

} // namespace

auto parseRle(
    std::string_view text
) -> Pattern
{
    std::istringstream stream{std::string(text)};

    std::string line;

    while (std::getline(stream, line) && line.starts_with('#'))
    {
    }

    auto pattern = parseHeader(line);

    parseCells(stream, pattern);

    return pattern;
}

auto loadRle(
    const std::filesystem::path& path
) -> Pattern
{
    const std::ifstream file(path);

    if (!file)
    {
        throw std::runtime_error(std::format("Cannot open {}", path.string()));
    }

    std::ostringstream text;

    text << file.rdbuf();

    return parseRle(text.str());
}

auto placeAtCenter(
    const Pattern& pattern, Grid& grid
) -> void
{
    const auto left = (grid.width() - pattern.width) / 2;

    const auto top = (grid.height() - pattern.height) / 2;

    for (const auto& [x, y] : pattern.cells)
    {
        if (!grid.contains(left + x, top + y))
        {
            throw std::runtime_error("The pattern is larger than the grid");
        }

        grid.revive(left + x, top + y);
    }
}

} // namespace Life

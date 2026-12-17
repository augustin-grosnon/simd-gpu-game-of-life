#include "Life/Grid.hpp"

#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <stdexcept>

namespace Life
{

Grid::Grid(
    int width, int height
)
    : width_(width)
    , height_(height)
{
    if (width <= 0 || width % widthStep != 0 || height <= 0)
    {
        throw std::invalid_argument("Grid width must be a multiple of 512, and height positive");
    }

    lines_.resize((rowOffset(height + 1) - padding) / padding);
}

auto Grid::random(
    int width, int height, std::uint64_t seed
) -> Grid
{
    Grid grid(width, height);

    std::mt19937_64 engine(seed);

    for (auto y = 0; y < height; ++y)
    {
        for (auto& block : std::span(grid.row(y), static_cast<std::size_t>(grid.blocksPerRow())))
        {
            const auto mask = engine();

            block = engine() & mask;
        }
    }

    return grid;
}

auto Grid::width() const -> int
{
    return width_;
}

auto Grid::height() const -> int
{
    return height_;
}

auto Grid::blocksPerRow() const -> int
{
    return width_ / blockWidth;
}

auto Grid::stride() const -> int
{
    return blocksPerRow() + (2 * padding);
}

auto Grid::contains(
    int x, int y
) const -> bool
{
    return x >= 0 && x < width_ && y >= 0 && y < height_;
}

auto Grid::isAlive(
    int x, int y
) const -> bool
{
    return ((row(y)[x / blockWidth] >> (x % blockWidth)) & 1U) != 0;
}

auto Grid::revive(
    int x, int y
) -> void
{
    row(y)[x / blockWidth] |= Block{1} << (x % blockWidth);
}

auto Grid::row(
    int y
) -> Block*
{
    return lines_.front().blocks.data() + rowOffset(y);
}

auto Grid::row(
    int y
) const -> const Block*
{
    return lines_.front().blocks.data() + rowOffset(y);
}

auto Grid::storage() -> std::span<Block>
{
    return {lines_.front().blocks.data(), lines_.size() * padding};
}

auto Grid::storage() const -> std::span<const Block>
{
    return {lines_.front().blocks.data(), lines_.size() * padding};
}

auto Grid::rowOffset(
    int y
) const -> std::size_t
{
    return (static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(stride())) + padding;
}

} // namespace Life

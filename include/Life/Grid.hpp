#ifndef LIFE_GRID_HPP
#define LIFE_GRID_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Life
{

using Block = std::uint64_t;

/*
    One bit per cell, 64 cells per block. The lowest bit is the leftmost cell.
    Empty padding surrounds the cells, so engines read neighbors without bounds checks.
*/
class Grid
{
public:

    static constexpr int blockWidth = 64;

    static constexpr int widthStep = 512;

    static constexpr int padding = widthStep / blockWidth;

    Grid(int width, int height);

    [[nodiscard]]
    static auto random(int width, int height, std::uint64_t seed) -> Grid;

    [[nodiscard]]
    auto width() const -> int;

    [[nodiscard]]
    auto height() const -> int;

    [[nodiscard]]
    auto blocksPerRow() const -> int;

    [[nodiscard]]
    auto stride() const -> int;

    [[nodiscard]]
    auto contains(int x, int y) const -> bool;

    [[nodiscard]]
    auto isAlive(int x, int y) const -> bool;

    auto revive(int x, int y) -> void;

    [[nodiscard]]
    auto row(int y) -> Block*;

    [[nodiscard]]
    auto row(int y) const -> const Block*;

    [[nodiscard]]
    auto storage() -> std::span<Block>;

    [[nodiscard]]
    auto storage() const -> std::span<const Block>;

    auto operator==(const Grid&) const -> bool = default;

private:

    struct alignas(
        64
    ) CacheLine
    {
        std::array<Block, padding> blocks{};

        auto operator==(const CacheLine&) const -> bool = default;
    };

    [[nodiscard]]
    auto rowOffset(int y) const -> std::size_t;

    int width_;

    int height_;

    std::vector<CacheLine> lines_;
};

} // namespace Life

#endif // LIFE_GRID_HPP

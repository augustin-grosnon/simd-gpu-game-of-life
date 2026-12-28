#include "Cpu/ByteGrid.hpp"

#include "Life/Grid.hpp"

#include <cstdint>

namespace Life
{

namespace
{

constexpr auto bitsPerByte = 8;

} // namespace

auto toBytes(
    const Grid& bits
) -> Grid
{
    Grid bytes(bits.width() * bitsPerByte, bits.height());

    for (auto y = 0; y < bits.height(); ++y)
    {
        const auto* source = bits.row(y);

        auto* target = reinterpret_cast<std::uint8_t*>(bytes.row(y));

        for (auto x = 0; x < bits.width(); ++x)
        {
            target[x] = (source[x / Grid::blockWidth] >> (x % Grid::blockWidth)) & 1U;
        }
    }

    return bytes;
}

auto toBits(
    const Grid& bytes
) -> Grid
{
    Grid bits(bytes.width() / bitsPerByte, bytes.height());

    for (auto y = 0; y < bits.height(); ++y)
    {
        const auto* source = reinterpret_cast<const std::uint8_t*>(bytes.row(y));

        auto* target = bits.row(y);

        for (auto x = 0; x < bits.width(); ++x)
        {
            target[x / Grid::blockWidth] |= Block{source[x]} << (x % Grid::blockWidth);
        }
    }

    return bits;
}

} // namespace Life

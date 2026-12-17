#ifndef LIFE_CPUENGINE_HPP
#define LIFE_CPUENGINE_HPP

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Life
{

enum class Simd : std::uint8_t
{
    None,
    Avx2,
    Avx512
};

[[nodiscard]]
auto isSupported(Simd simd) -> bool;

[[nodiscard]]
auto physicalCores() -> std::vector<int>;

class CpuEngine final : public Engine
{
public:

    CpuEngine(const Grid& grid, Simd simd, int threadCount);

    auto load(const Grid& grid) -> void override;

    auto advance(int generations) -> void override;

    [[nodiscard]]
    auto grid() -> const Grid& override;

private:

    std::array<Grid, 2> grids_;

    std::size_t current_ = 0;

    Simd simd_;

    int threadCount_;

    std::vector<int> cores_;
};

} // namespace Life

#endif // LIFE_CPUENGINE_HPP

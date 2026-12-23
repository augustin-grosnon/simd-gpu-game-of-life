#ifndef LIFE_CPUENGINE_HPP
#define LIFE_CPUENGINE_HPP

#include "Life/CpuKernel.hpp"
#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace Life
{

struct CpuOptions
{
    CpuKernel kernel = CpuKernel::Bits64;

    int threadCount = 1;

    bool isPinned = true;

    int generationsPerPass = 32;

    int rowsPerTile = 16;

    auto operator==(const CpuOptions&) const -> bool = default;
};

class CpuEngine final : public Engine
{
public:

    CpuEngine(const Grid& grid, const CpuOptions& options);

    auto load(const Grid& grid) -> void override;

    auto advance(int generations) -> void override;

    [[nodiscard]]
    auto grid() -> const Grid& override;

private:

    CpuOptions options_;

    std::array<Grid, 2> grids_{Grid(Grid::widthStep, 1), Grid(Grid::widthStep, 1)};

    std::optional<Grid> converted_;

    std::size_t current_ = 0;

    std::vector<int> cores_;
};

} // namespace Life

#endif // LIFE_CPUENGINE_HPP

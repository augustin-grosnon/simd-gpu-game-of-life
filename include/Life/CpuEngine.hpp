#ifndef LIFE_CPUENGINE_HPP
#define LIFE_CPUENGINE_HPP

#include "Life/CpuKernel.hpp"
#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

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

    bool sizesBandsBySpeed = false;

    int generationsPerPass = 32;

    int rowsPerTile = 16;

    auto operator==(const CpuOptions&) const -> bool = default;
};

[[nodiscard]]
auto allCoreOptions(CpuKernel kernel) -> CpuOptions;

class CpuEngine final : public Engine
{
public:

    CpuEngine(const Grid& grid, const CpuOptions& options);

    auto load(const Grid& grid) -> void override;

    auto advance(int generations) -> void override;

    [[nodiscard]]
    auto grid() -> const Grid& override;

private:

    [[nodiscard]]
    auto bandBorders(int bandCount) const -> std::vector<int>;

    auto updateBandSpeeds(const std::vector<int>& borders, const std::vector<double>& busySeconds)
        -> void;

    CpuOptions options_;

    std::array<Grid, 2> grids_{Grid(Grid::widthStep, 1), Grid(Grid::widthStep, 1)};

    std::optional<Grid> converted_;

    std::size_t current_ = 0;

    std::vector<Core> cores_;

    std::vector<double> bandSpeeds_;
};

} // namespace Life

#endif // LIFE_CPUENGINE_HPP

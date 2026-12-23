#ifndef LIFE_GPUENGINE_HPP
#define LIFE_GPUENGINE_HPP

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <memory>
#include <string>
#include <vector>

namespace Life
{

struct GpuOptions
{
    int device = 0;

    int itemsPerGroup = 64;

    int rowsPerItem = 8;

    int generationsPerPass = 32;

    auto operator==(const GpuOptions&) const -> bool = default;
};

class GpuEngine final : public Engine
{
public:

    [[nodiscard]]
    static auto deviceNames() -> std::vector<std::string>;

    [[nodiscard]]
    static auto isSupported(const GpuOptions& options) -> bool;

    GpuEngine(const Grid& grid, const GpuOptions& options);

    GpuEngine(const GpuEngine&) = delete;

    GpuEngine(GpuEngine&&) = delete;

    auto operator=(const GpuEngine&) -> GpuEngine& = delete;

    auto operator=(GpuEngine&&) -> GpuEngine& = delete;

    ~GpuEngine() override;

    auto load(const Grid& grid) -> void override;

    auto advance(int generations) -> void override;

    [[nodiscard]]
    auto grid() -> const Grid& override;

private:

    struct State;

    GpuOptions options_;

    std::unique_ptr<State> state_;

    Grid grid_;
};

} // namespace Life

#endif // LIFE_GPUENGINE_HPP

#ifndef LIFE_GPUENGINE_HPP
#define LIFE_GPUENGINE_HPP

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <memory>
#include <string>
#include <vector>

namespace Life
{

class GpuEngine final : public Engine
{
public:

    [[nodiscard]]
    static auto deviceNames() -> std::vector<std::string>;

    GpuEngine(const Grid& grid, int device);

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

    std::unique_ptr<State> state_;

    Grid grid_;
};

} // namespace Life

#endif // LIFE_GPUENGINE_HPP

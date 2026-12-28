#include "Life/Engine.hpp"

#include "Life/CpuEngine.hpp"
#include "Life/CpuKernel.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"
#include "Life/Profile.hpp"
#include "Life/System.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Life
{

auto availableEngines() -> std::vector<EngineOption>
{
    return availableEngines(Profile{});
}

auto availableEngines(
    const Profile& profile
) -> std::vector<EngineOption>
{
    if (!profile.cpu.empty() && profile.cpu != systemInfo().cpu)
    {
        throw std::invalid_argument(std::format("This profile was made on {}", profile.cpu));
    }

    std::vector<EngineOption> options;

    for (const auto& [name, kernel] :
         {std::pair{"CPU AVX-512", CpuKernel::BitsAvx512},
          std::pair{"CPU AVX2", CpuKernel::BitsAvx2},
          std::pair{"CPU 64-bit", CpuKernel::Bits64}})
    {
        if (isSupported(kernel))
        {
            const auto isTuned = kernel == fastestKernel() && !profile.cpuSettings.empty();

            const auto used = isTuned ? profile : Profile{};

            options.push_back(
                {.name = std::string(name) + (isTuned ? ", tuned" : ""),
                 .create = [kernel, used](const Grid& grid) -> std::unique_ptr<Engine> {
                     return std::make_unique<CpuEngine>(
                         grid, tuned(allCoreOptions(kernel), used, grid)
                     );
                 }}
            );
        }
    }

    auto device = 0;

    for (const auto& name : GpuEngine::deviceNames())
    {
        const auto isTuned = name == profile.gpu && !profile.gpuSettings.empty();

        const auto used = isTuned ? profile : Profile{};

        options.push_back(
            {.name = "GPU " + name + (isTuned ? ", tuned" : ""),
             .create = [device, used](const Grid& grid) -> std::unique_ptr<Engine> {
                 return std::make_unique<GpuEngine>(
                     grid, tuned(GpuOptions{.device = device}, used, grid)
                 );
             }}
        );

        ++device;
    }

    return options;
}

} // namespace Life

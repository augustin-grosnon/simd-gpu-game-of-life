#include "Life/Engine.hpp"

#include "Life/CpuEngine.hpp"
#include "Life/CpuKernel.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

#include <memory>
#include <utility>
#include <vector>

namespace Life
{

auto availableEngines() -> std::vector<EngineOption>
{
    std::vector<EngineOption> options;

    const auto threadCount = static_cast<int>(physicalCores().size());

    for (const auto& [name, kernel] :
         {std::pair{"CPU AVX-512", CpuKernel::BitsAvx512},
          std::pair{"CPU AVX2", CpuKernel::BitsAvx2},
          std::pair{"CPU 64-bit", CpuKernel::Bits64}})
    {
        if (isSupported(kernel))
        {
            options.push_back(
                {.name = name,
                 .create = [kernel, threadCount](const Grid& grid) -> std::unique_ptr<Engine> {
                     return std::make_unique<CpuEngine>(
                         grid, CpuOptions{.kernel = kernel, .threadCount = threadCount}
                     );
                 }}
            );
        }
    }

    auto device = 0;

    for (const auto& name : GpuEngine::deviceNames())
    {
        options.push_back(
            {.name = "GPU " + name,
             .create = [device](const Grid& grid) -> std::unique_ptr<Engine> {
                 return std::make_unique<GpuEngine>(grid, GpuOptions{.device = device});
             }}
        );

        ++device;
    }

    return options;
}

} // namespace Life

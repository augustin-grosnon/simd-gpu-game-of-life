#include "Life/Engine.hpp"

#include "Life/CpuEngine.hpp"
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

    for (const auto& [name, simd] :
         {std::pair{"CPU AVX-512", Simd::Avx512},
          std::pair{"CPU AVX2", Simd::Avx2},
          std::pair{"CPU 64-bit", Simd::None}})
    {
        if (isSupported(simd))
        {
            options.push_back(
                {.name = name,
                 .create = [simd, threadCount](const Grid& grid) -> std::unique_ptr<Engine> {
                     return std::make_unique<CpuEngine>(grid, simd, threadCount);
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
                 return std::make_unique<GpuEngine>(grid, device);
             }}
        );

        ++device;
    }

    return options;
}

} // namespace Life

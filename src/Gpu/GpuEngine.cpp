#include "Life/GpuEngine.hpp"

#include "Gpu/StepSource.hpp"
#include "Life/Grid.hpp"

#include <CL/cl.h>
#include <CL/opencl.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Life
{

namespace
{

constexpr auto itemsPerGroup = 64;

constexpr auto rowsPerItem = 8;

constexpr auto generationsPerPass = 32;

constexpr auto rowsPerGroup = (itemsPerGroup * rowsPerItem) - (2 * generationsPerPass);

auto gpuDevices() -> std::vector<cl::Device>
{
    std::vector<cl::Platform> platforms;

    try
    {
        cl::Platform::get(&platforms);
    }
    catch (const cl::Error&)
    {
        return {};
    }

    std::vector<cl::Device> result;

    for (const auto& platform : platforms)
    {
        std::vector<cl::Device> devices;

        try
        {
            platform.getDevices(CL_DEVICE_TYPE_GPU, &devices);
        }
        catch (const cl::Error&)
        {
            continue;
        }

        result.insert(result.end(), devices.begin(), devices.end());
    }

    return result;
}

} // namespace

struct GpuEngine::State
{
    cl::Context context;

    cl::CommandQueue queue;

    std::array<cl::Buffer, 2> buffers;

    std::array<cl::Kernel, 2> kernels;

    std::size_t current = 0;

    bool isGridStale = false;

    explicit State(
        const cl::Device& device
    )
        : context(device)
        , queue(context, device)
    {
    }
};

auto GpuEngine::deviceNames() -> std::vector<std::string>
{
    std::vector<std::string> names;

    for (const auto& device : gpuDevices())
    {
        names.push_back(device.getInfo<CL_DEVICE_NAME>());
    }

    return names;
}

GpuEngine::GpuEngine(
    const Grid& grid, int device
)
    : state_(std::make_unique<State>(gpuDevices().at(static_cast<std::size_t>(device))))
    , grid_(grid)
{
    load(grid);
}

GpuEngine::~GpuEngine() = default;

auto GpuEngine::load(
    const Grid& grid
) -> void
{
    auto& [context, queue, buffers, kernels, current, isGridStale] = *state_;

    grid_ = grid;

    isGridStale = false;

    current = 0;

    const cl::Program program(context, stepSource);

    const auto options = std::format(
        "-DSTRIDE={} -DPADDING={} -DCOLUMNS={} -DHEIGHT={} -DITEMS={} -DROWS={} -DGENERATIONS={}",
        grid.stride(),
        Grid::padding,
        grid.blocksPerRow(),
        grid.height(),
        itemsPerGroup,
        rowsPerItem,
        generationsPerPass
    );

    program.build(options.c_str());

    const auto storage = grid.storage();

    for (auto& buffer : buffers)
    {
        buffer = cl::Buffer(context, CL_MEM_READ_WRITE, storage.size_bytes());

        queue.enqueueWriteBuffer(buffer, CL_TRUE, 0, storage.size_bytes(), storage.data());
    }

    for (auto source = std::size_t{0}; source < kernels.size(); ++source)
    {
        kernels.at(source) = cl::Kernel(program, "step");

        kernels.at(source).setArg(0, buffers.at(source));

        kernels.at(source).setArg(1, buffers.at(1 - source));
    }
}

auto GpuEngine::advance(
    int generations
) -> void
{
    // Some drivers freeze the machine when the queue grows without limit.
    constexpr auto longestQueue = 32;

    auto& [context, queue, buffers, kernels, current, isGridStale] = *state_;

    const auto groups = (grid_.height() + rowsPerGroup - 1) / rowsPerGroup;

    const cl::NDRange size(
        static_cast<std::size_t>(groups * itemsPerGroup),
        static_cast<std::size_t>(grid_.blocksPerRow())
    );

    const cl::NDRange groupSize(itemsPerGroup, 1);

    for (auto pass = 1; generations > 0; ++pass)
    {
        auto& kernel = kernels.at(current);

        kernel.setArg(2, std::min(generations, generationsPerPass));

        queue.enqueueNDRangeKernel(kernel, cl::NullRange, size, groupSize);

        generations -= generationsPerPass;

        current = 1 - current;

        if (pass % longestQueue == 0)
        {
            queue.finish();
        }
    }

    queue.finish();

    isGridStale = true;
}

auto GpuEngine::grid() -> const Grid&
{
    if (std::exchange(state_->isGridStale, false))
    {
        const auto storage = grid_.storage();

        state_->queue.enqueueReadBuffer(
            state_->buffers.at(state_->current), CL_TRUE, 0, storage.size_bytes(), storage.data()
        );
    }

    return grid_;
}

} // namespace Life

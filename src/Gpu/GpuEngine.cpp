#include "Life/GpuEngine.hpp"

#include "Gpu/StepSource.hpp"
#include "Life/Grid.hpp"

#include <CL/cl.h>
#include <CL/cl_platform.h>
#include <CL/opencl.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Life
{

namespace
{

// * the kernel loads half a block of extra cells on each side of a column.
constexpr auto mostGenerationsPerPass = Grid::blockWidth / 2;

auto keptRowsPerGroup(
    const GpuOptions& options
) -> int
{
    return (options.itemsPerGroup * options.rowsPerItem) - (2 * options.generationsPerPass);
}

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

auto GpuEngine::isSupported(
    const GpuOptions& options
) -> bool
{
    if (options.itemsPerGroup < 1 || options.rowsPerItem < 1 || options.generationsPerPass < 1 ||
        options.generationsPerPass > mostGenerationsPerPass || keptRowsPerGroup(options) < 1)
    {
        return false;
    }

    const auto device = gpuDevices().at(static_cast<std::size_t>(options.device));

    const auto items = static_cast<std::size_t>(options.itemsPerGroup);

    const auto sharedBytes = 2 * (items + 2) * sizeof(cl_uint4);

    return items <= device.getInfo<CL_DEVICE_MAX_WORK_GROUP_SIZE>() &&
           items <= device.getInfo<CL_DEVICE_MAX_WORK_ITEM_SIZES>().front() &&
           sharedBytes <= device.getInfo<CL_DEVICE_LOCAL_MEM_SIZE>();
}

GpuEngine::GpuEngine(
    const Grid& grid, const GpuOptions& options
)
    : options_(options)
    , state_(std::make_unique<State>(gpuDevices().at(static_cast<std::size_t>(options.device))))
    , grid_(grid)
{
    if (!isSupported(options))
    {
        throw std::invalid_argument("This GPU does not support the requested options");
    }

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

    const auto definitions = std::format(
        "-DSTRIDE={} -DPADDING={} -DCOLUMNS={} -DHEIGHT={} -DITEMS={} -DROWS={} -DGENERATIONS={}",
        grid.stride(),
        Grid::padding,
        grid.blocksPerRow(),
        grid.height(),
        options_.itemsPerGroup,
        options_.rowsPerItem,
        options_.generationsPerPass
    );

    program.build(definitions.c_str());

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

    const auto itemsPerGroup = options_.itemsPerGroup;

    const auto generationsPerPass = options_.generationsPerPass;

    const auto rowsPerGroup = keptRowsPerGroup(options_);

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

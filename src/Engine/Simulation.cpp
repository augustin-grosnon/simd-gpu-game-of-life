#include "Simulation.hpp"
#include "Error.hpp"
#include "Logger.hpp"
#include "CompilerCompat.hpp"
#include <algorithm>
#include <tbb/tick_count.h>
#include <bitset>
#include <cstring>
#include <set>
#include <thread>
#include <vector>
#include <sstream>
#include <fstream>
#include <CL/cl_gl.h>

#if defined(__linux__)
    #include <GL/glx.h>
#endif

using gol::engine::Simulation;
using gol::graphics::Renderer;
using gol::graphics::SPSCounter;
using gol::core::Error;
using gol::core::Logger;
using gol::core::WIDTH;
using gol::core::HEIGHT;
using gol::core::BLOCKS_PER_ROW;

static inline void clLogBuildErrors(cl_program prog, cl_device_id dev)
{
    size_t logsz = 0;
    clGetProgramBuildInfo(prog, dev, CL_PROGRAM_BUILD_LOG, 0, nullptr, &logsz);
    if (logsz == 0) return;
    std::vector<char> log(logsz);
    clGetProgramBuildInfo(prog, dev, CL_PROGRAM_BUILD_LOG, logsz, log.data(), nullptr);
    Logger::error() << "OpenCL build log:\n" << log.data() << std::endl;
}

static bool tryCreateCLContextWithGL(cl_platform_id &plat, cl_device_id &dev, cl_context &ctx, cl_int &err)
{
    cl_uint numPlatforms = 0;
    err = clGetPlatformIDs(0, nullptr, &numPlatforms);
    if (err != CL_SUCCESS || numPlatforms == 0) return false;
    std::vector<cl_platform_id> plats(numPlatforms);
    clGetPlatformIDs(numPlatforms, plats.data(), nullptr);
    cl_device_id chosenDev = nullptr;
    cl_platform_id chosenPlat = nullptr;
    for (auto p : plats) {
        size_t nameSz = 0;
        clGetPlatformInfo(p, CL_PLATFORM_VENDOR, 0, nullptr, &nameSz);
        std::string vendor;
        vendor.resize(nameSz);
        clGetPlatformInfo(p, CL_PLATFORM_VENDOR, nameSz, (void*)vendor.data(), nullptr);
        cl_device_id devs[8];
        cl_uint nd = 0;
        if (clGetDeviceIDs(p, CL_DEVICE_TYPE_GPU, 8, devs, &nd) != CL_SUCCESS) continue;
        for (cl_uint i = 0; i < nd; ++i){
            chosenDev = devs[i];
            chosenPlat = p;
            break;
        }
        if (chosenDev) break;
    }
    if (!chosenDev) return false;

#if defined(_WIN32)
    HGLRC glrc = wglGetCurrentContext();
    HDC hdc = wglGetCurrentDC();
    if (!glrc || !hdc) return false;
    cl_context_properties props[] = {
        CL_GL_CONTEXT_KHR, (cl_context_properties)glrc,
        CL_WGL_HDC_KHR, (cl_context_properties)hdc,
        CL_CONTEXT_PLATFORM, (cl_context_properties)chosenPlat,
        0
    };
#else
    GLXContext glxCtx = glXGetCurrentContext();
    Display *dpy = glXGetCurrentDisplay();
    if (!glxCtx || !dpy) return false;
    cl_context_properties props[] = {
        CL_GL_CONTEXT_KHR, (cl_context_properties)glxCtx,
        CL_GLX_DISPLAY_KHR, (cl_context_properties)dpy,
        CL_CONTEXT_PLATFORM, (cl_context_properties)chosenPlat,
        0
    };
#endif

    ctx = clCreateContext(props, 1, &chosenDev, nullptr, nullptr, &err);
    if (err != CL_SUCCESS) return false;
    plat = chosenPlat;
    dev = chosenDev;
    return true;
}

static cl_device_id findCPUDevice(cl_platform_id platform)
{
    cl_uint numDevices = 0;
    cl_int err = clGetDeviceIDs(platform, CL_DEVICE_TYPE_CPU, 0, nullptr, &numDevices);
    if (err == CL_SUCCESS && numDevices > 0) {
        std::vector<cl_device_id> devices(numDevices);
        clGetDeviceIDs(platform, CL_DEVICE_TYPE_CPU, numDevices, devices.data(), nullptr);

        char deviceName[256];
        clGetDeviceInfo(devices[0], CL_DEVICE_NAME, sizeof(deviceName), deviceName, nullptr);
        Logger::info() << "Found CPU device: " << deviceName << std::endl;

        return devices[0];
    }
    return nullptr;
}

static cl_device_id findAnyCPUDevice(cl_platform_id &outPlatform)
{
    cl_uint numPlatforms = 0;
    cl_int err = clGetPlatformIDs(0, nullptr, &numPlatforms);
    if (err != CL_SUCCESS || numPlatforms == 0) return nullptr;

    std::vector<cl_platform_id> platforms(numPlatforms);
    clGetPlatformIDs(numPlatforms, platforms.data(), nullptr);

    for (auto platform : platforms) {
        cl_uint numDevices = 0;
        err = clGetDeviceIDs(platform, CL_DEVICE_TYPE_CPU, 0, nullptr, &numDevices);
        if (err == CL_SUCCESS && numDevices > 0) {
            std::vector<cl_device_id> devices(numDevices);
            clGetDeviceIDs(platform, CL_DEVICE_TYPE_CPU, numDevices, devices.data(), nullptr);

            char deviceName[256];
            clGetDeviceInfo(devices[0], CL_DEVICE_NAME, sizeof(deviceName), deviceName, nullptr);
            Logger::info() << "Found CPU device on different platform: " << deviceName << std::endl;

            outPlatform = platform;
            return devices[0];
        }
    }
    return nullptr;
}

bool Simulation::init(Renderer &r, int numSpecies, std::optional<std::string> patternFile)
{
    if (!initializeBasicState(r, numSpecies)) return false;

    std::vector<cl_ulong> hostInit(_gridSize * 2, 0);
    if (!initializeGridData(patternFile, hostInit)) return false;

    if (!initializeOpenCL(hostInit)) return false;

    logDeviceInfo();
    return _tex != 0;
}

bool Simulation::initializeBasicState(Renderer &r, int numSpecies)
{
    _rdr = &r;
    _numSpecies = static_cast<unsigned char>(numSpecies);
    _speciesStride = static_cast<size_t>(GRID_BLOCKS_PER_ROW) * static_cast<size_t>(GRID_HEIGHT);
    _gridSize = GRID_BLOCKS_PER_ROW * GRID_HEIGHT * static_cast<size_t>(_numSpecies);

    _cellUpdateArena = std::make_unique<tbb::task_arena>(-1, 1, tbb::task_arena::priority::high);
    _threadLocalRNG = tbb::enumerable_thread_specific<Xorshift64>();
    _tex = _rdr->createTexture(WIDTH, HEIGHT);
    _spsCounter = std::make_unique<SPSCounter>(3.0);

    return true;
}

bool Simulation::initializeGridData(std::optional<std::string> patternFile, std::vector<cl_ulong> &hostInit)
{
    if (patternFile.has_value()) {
        return loadPatternFromFile(patternFile.value(), hostInit);
    } else {
        initializeRandomGrids(hostInit);
        return true;
    }
}

bool Simulation::initializeOpenCL(const std::vector<cl_ulong> &hostInit)
{
    if (!setupOpenCLContext()) {
        Logger::error() << "OpenCL initialization failed." << std::endl;
        _clReady = false;
        return _tex != 0;
    }

    if (!createCommandQueue()) {
        _clReady = false;
        return _tex != 0;
    }

    if (!buildKernels()) {
        _clReady = false;
        return _tex != 0;
    }

    if (!setupBuffersAndTexture(hostInit)) {
        _clReady = false;
        return _tex != 0;
    }

    configureKernelArguments();
    _clReady = true;
    return true;
}

bool Simulation::setupOpenCLContext()
{
    cl_int err = CL_SUCCESS;
    cl_platform_id plat = nullptr;
    cl_device_id dev = nullptr;
    cl_context ctx = nullptr;

    if (tryCreateCLContextWithGL(plat, dev, ctx, err)) {
        _clPlatform = plat;
        _clDevice = dev;
        _clContext = ctx;

        _clCpuDevice = findCPUDevice(_clPlatform);
        if (_clCpuDevice) {
            Logger::info() << "CPU device is on same platform as GPU - hybrid pipeline enabled" << std::endl;
            _clCpuContext = _clContext;
            _cpuPipelineMode = CPUPipelineMode::ExplicitCopy;
        } else {
            if (!setupCrossPlatformCPUPipeline()) {
                Logger::warn() << "No CPU OpenCL device found on system, falling back to GPU-only mode" << std::endl;
                _cpuPipelineMode = CPUPipelineMode::Disabled;
            }
        }

        return true;
    }

    return createBasicOpenCLContext();
}

bool Simulation::createBasicOpenCLContext()
{
    cl_uint numPlatforms = 0;
    cl_int err = clGetPlatformIDs(0, nullptr, &numPlatforms);
    if (err != CL_SUCCESS || numPlatforms == 0) return false;

    std::vector<cl_platform_id> plats(numPlatforms);
    clGetPlatformIDs(numPlatforms, plats.data(), nullptr);

    for (auto p : plats) {
        size_t nameSz = 0;
        clGetPlatformInfo(p, CL_PLATFORM_VENDOR, 0, nullptr, &nameSz);
        std::string vendor;
        vendor.resize(nameSz);
        clGetPlatformInfo(p, CL_PLATFORM_VENDOR, nameSz, (void*)vendor.data(), nullptr);
        cl_device_id devs[8];
        cl_uint nd = 0;
        if (clGetDeviceIDs(p, CL_DEVICE_TYPE_GPU, 8, devs, &nd) != CL_SUCCESS) continue;
        _clPlatform = p;
        _clDevice = devs[0];

        _clCpuDevice = findCPUDevice(_clPlatform);
        if (_clCpuDevice) {
            Logger::info() << "CPU device is on same platform as GPU - hybrid pipeline enabled" << std::endl;
            _cpuPipelineMode = CPUPipelineMode::ExplicitCopy;
        } else {
            if (!setupCrossPlatformCPUPipeline()) {
                Logger::warn() << "No CPU OpenCL device found on system, falling back to GPU-only mode" << std::endl;
                _cpuPipelineMode = CPUPipelineMode::Disabled;
            }
        }

        cl_context_properties props[] = { CL_CONTEXT_PLATFORM, (cl_context_properties)p, 0 };

        if (_clCpuDevice) {
            cl_device_id devices[] = { _clDevice, _clCpuDevice };
            _clContext = clCreateContext(props, 2, devices, nullptr, nullptr, &err);
            if (err != CL_SUCCESS) {
                Logger::warn() << "Failed to create multi-device context, trying GPU-only: " << err << std::endl;
                _clContext = clCreateContext(props, 1, &_clDevice, nullptr, nullptr, &err);
                _clCpuDevice = nullptr;
                _clCpuContext = nullptr;
                _cpuPipelineMode = CPUPipelineMode::Disabled;
            } else {
                _clCpuContext = _clContext;
            }
        } else {
            _clContext = clCreateContext(props, 1, &_clDevice, nullptr, nullptr, &err);
        }

        if (err == CL_SUCCESS) return true;
    }
    return false;
}

bool Simulation::createCommandQueue()
{
    if (!_clContext) {
        Logger::error() << "Cannot create command queue: _clContext is null" << std::endl;
        return false;
    }

#ifdef DEBUG
    cl_queue_properties properties[] = { CL_QUEUE_PROPERTIES, CL_QUEUE_PROFILING_ENABLE, 0 };
#else
    cl_queue_properties properties[] = { CL_QUEUE_PROPERTIES, 0, 0 };
#endif
    cl_int err;
    _clQueue = clCreateCommandQueueWithProperties(_clContext, _clDevice, properties, &err);
    if (err != CL_SUCCESS) {
        Logger::error() << "Failed to create CL command queue" << std::endl;
        return false;
    }

    if (_clCpuDevice && _cpuPipelineMode != CPUPipelineMode::Disabled) {
        cl_context cpuQueueContext = (_clCpuContext && _clCpuContext != _clContext) ? _clCpuContext : _clContext;
        _clCpuQueue = clCreateCommandQueueWithProperties(cpuQueueContext, _clCpuDevice, properties, &err);
        if (err != CL_SUCCESS) {
            Logger::error() << "Failed to create CPU command queue (error: " << err << ")" << std::endl;
            return false;
        }
        Logger::info() << "Created CPU command queue for pack_to_image kernel" << std::endl;
    }

    return true;
}

bool Simulation::buildKernels()
{
    if (!loadAndCompileKernelSources()) return false;

    cl_int err;
    _updateKernel = clCreateKernel(_clProgram, "species_update", &err);
    _resolveKernel = clCreateKernel(_clProgram, "resolve_conflict", &err);
    _packKernel = clCreateKernel(_clProgram, "pack_to_image", &err);

    if (!_updateKernel || !_resolveKernel || !_packKernel) {
        Logger::error() << "Failed to create kernels" << std::endl;
        return false;
    }

    return true;
}

bool Simulation::loadAndCompileKernelSources()
{
    std::vector<const char*> sources;
    std::vector<std::string> sourceStrings;

    for (const auto& name : { "kernels/species_update.cl", "kernels/resolve_conflict.cl", "kernels/pack_to_image.cl" }) {
        std::ifstream file(name);
        if (!file) { Logger::error() << "Failed to open " << name << std::endl; return false; }
        std::string src((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        sourceStrings.push_back(std::move(src));
    }

    sources.reserve(sourceStrings.size());
    for (auto &s : sourceStrings) sources.push_back(s.c_str());

    if (!_clContext) {
        Logger::error() << "Cannot compile kernels: _clContext is null" << std::endl;
        return false;
    }

    cl_int err;
    _clProgram = clCreateProgramWithSource(_clContext, sources.size(), sources.data(), nullptr, &err);
    if (err != CL_SUCCESS) { Logger::error() << "clCreateProgramWithSource failed" << std::endl; return false; }

    std::ostringstream opt;
    opt << "-cl-mad-enable -cl-fast-relaxed-math -cl-unsafe-math-optimizations -cl-finite-math-only"
        << " -D GRID_BLOCKS_PER_ROW=" << GRID_BLOCKS_PER_ROW
        << " -D GRID_HEIGHT=" << GRID_HEIGHT
        << " -D SPECIES_STRIDE=" << _speciesStride
        << " -D NUM_SPECIES=" << static_cast<int>(_numSpecies)
        << " -D HORIZONTAL_PADDING=" << HORIZONTAL_PADDING
        << " -D VERTICAL_PADDING=" << VERTICAL_PADDING
        << " -D GRID_SIZE=" << _gridSize;

    std::string options = opt.str();
    err = clBuildProgram(_clProgram, 1, &_clDevice, options.c_str(), nullptr, nullptr);
    if (err != CL_SUCCESS) {
        clLogBuildErrors(_clProgram, _clDevice);
        Logger::error() << "clBuildProgram failed" << std::endl;
        return false;
    }
    return true;
}

bool Simulation::setupBuffersAndTexture(const std::vector<cl_ulong> &hostInit)
{
    if (!_clContext) {
        Logger::error() << "Cannot setup buffers: _clContext is null" << std::endl;
        return false;
    }

    cl_int err;

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        std::memcpy(_svmGridBuffer, hostInit.data(), sizeof(cl_ulong) * hostInit.size());

        Logger::info() << "Using SVM buffer for grids" << std::endl;
    } else {
        _clGrids = clCreateBuffer(_clContext, CL_MEM_READ_WRITE, sizeof(cl_ulong) * hostInit.size(), nullptr, &err);
        if (err != CL_SUCCESS) {
            Logger::error() << "Failed to create device buffers" << std::endl;
            return false;
        }
        clEnqueueWriteBuffer(_clQueue, _clGrids, CL_TRUE, 0, sizeof(cl_ulong) * hostInit.size(), hostInit.data(), 0, nullptr, nullptr);
    }

    _curBufferIndex = 0;
    _lastResolveEvent = nullptr;

    if (_tex != 0 && _clContext) {
        _clImage = clCreateFromGLTexture(_clContext, CL_MEM_WRITE_ONLY, GL_TEXTURE_2D, 0, _tex, &err);
        if (err != CL_SUCCESS) {
            Logger::error() << "clCreateFromGLTexture failed" << std::endl;
            _clImage = nullptr;
        }
    }
    return true;
}

void Simulation::configureKernelArguments()
{
    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        clSetKernelArgSVMPointer(_updateKernel, 0, _svmGridBuffer);
        clSetKernelArg(_updateKernel, 1, sizeof(cl_uint), &_curBufferIndex);

        clSetKernelArgSVMPointer(_resolveKernel, 0, _svmGridBuffer);
        clSetKernelArg(_resolveKernel, 1, sizeof(cl_uint), &_curBufferIndex);

        if (_clImage) {
            clSetKernelArgSVMPointer(_packKernel, 0, _svmGridBuffer);
            clSetKernelArg(_packKernel, 1, sizeof(cl_mem), &_clImage);
            clSetKernelArg(_packKernel, 2, sizeof(cl_uint), &_curBufferIndex);
        }
    } else {
        clSetKernelArg(_updateKernel, 0, sizeof(cl_mem), &_clGrids);
        clSetKernelArg(_updateKernel, 1, sizeof(cl_uint), &_curBufferIndex);

        clSetKernelArg(_resolveKernel, 0, sizeof(cl_mem), &_clGrids);
        clSetKernelArg(_resolveKernel, 1, sizeof(cl_uint), &_curBufferIndex);

        if (_clImage) {
            clSetKernelArg(_packKernel, 0, sizeof(cl_mem), &_clGrids);
            clSetKernelArg(_packKernel, 1, sizeof(cl_mem), &_clImage);
            clSetKernelArg(_packKernel, 2, sizeof(cl_uint), &_curBufferIndex);
        }
    }
}

void Simulation::logDeviceInfo()
{
    logKernelInfo(_updateKernel, "Update kernel");
    logKernelInfo(_resolveKernel, "Resolve kernel");
    logKernelInfo(_packKernel, "Pack kernel");

    cl_uint computeUnits;
    cl_uint dims;
    size_t workItemSizes[3];
    size_t maxWorkGroupSize;
    cl_ulong localMem;
    cl_ulong cacheSize;
    cl_uint cacheLine;
    cl_uint vecWidth;
    cl_uint clockMHz;

    clGetDeviceInfo(_clDevice, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(cl_uint), &computeUnits, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_MAX_WORK_ITEM_DIMENSIONS, sizeof(cl_uint), &dims, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_MAX_WORK_ITEM_SIZES, sizeof(size_t)*dims, workItemSizes, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_MAX_WORK_GROUP_SIZE, sizeof(size_t), &maxWorkGroupSize, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_LOCAL_MEM_SIZE, sizeof(cl_ulong), &localMem, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_GLOBAL_MEM_CACHE_SIZE, sizeof(cl_ulong), &cacheSize, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_GLOBAL_MEM_CACHELINE_SIZE, sizeof(cl_uint), &cacheLine, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_PREFERRED_VECTOR_WIDTH_LONG, sizeof(cl_uint), &vecWidth, nullptr);
    clGetDeviceInfo(_clDevice, CL_DEVICE_MAX_CLOCK_FREQUENCY, sizeof(cl_uint), &clockMHz, nullptr);

    Logger::info() << "OpenCL GPU Device Info:" << std::endl;
    Logger::info() << "  Compute Units: " << computeUnits << std::endl;
    Logger::info() << "  Max Work Item Dimensions: " << dims << std::endl;
    Logger::info() << "  Max Work Item Sizes:" << std::endl;
    for (cl_uint i = 0; i < dims; ++i)
        Logger::info() << workItemSizes[i] << (i + 1 < dims ? " x " : "") << std::endl;
    Logger::info() << "  Max Work Group Size: " << maxWorkGroupSize << std::endl;
    Logger::info() << "  Local Memory Size: " << (localMem / 1024) << " KB" << std::endl;
    Logger::info() << "  Global Memory Cache Size: " << (cacheSize / 1024) << " KB" << std::endl;
    Logger::info() << "  Global Memory Cache Line Size: " << cacheLine << " bytes" << std::endl;
    Logger::info() << "  Preferred Vector Width (long): " << vecWidth << std::endl;
    Logger::info() << "  Max Clock Frequency: " << clockMHz << " MHz" << std::endl;

    if (_clCpuDevice) {
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(cl_uint), &computeUnits, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_MAX_WORK_ITEM_DIMENSIONS, sizeof(cl_uint), &dims, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_MAX_WORK_ITEM_SIZES, sizeof(size_t)*dims, workItemSizes, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_MAX_WORK_GROUP_SIZE, sizeof(size_t), &maxWorkGroupSize, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_LOCAL_MEM_SIZE, sizeof(cl_ulong), &localMem, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_GLOBAL_MEM_CACHE_SIZE, sizeof(cl_ulong), &cacheSize, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_GLOBAL_MEM_CACHELINE_SIZE, sizeof(cl_uint), &cacheLine, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_PREFERRED_VECTOR_WIDTH_LONG, sizeof(cl_uint), &vecWidth, nullptr);
        clGetDeviceInfo(_clCpuDevice, CL_DEVICE_MAX_CLOCK_FREQUENCY, sizeof(cl_uint), &clockMHz, nullptr);

        Logger::info() << "OpenCL CPU Device Info:" << std::endl;
        Logger::info() << "  Compute Units: " << computeUnits << std::endl;
        Logger::info() << "  Max Work Item Dimensions: " << dims << std::endl;
        Logger::info() << "  Max Work Item Sizes:" << std::endl;
        for (cl_uint i = 0; i < dims; ++i)
            Logger::info() << workItemSizes[i] << (i + 1 < dims ? " x " : "") << std::endl;
        Logger::info() << "  Max Work Group Size: " << maxWorkGroupSize << std::endl;
        Logger::info() << "  Local Memory Size: " << (localMem / 1024) << " KB" << std::endl;
        Logger::info() << "  Global Memory Cache Size: " << (cacheSize / 1024) << " KB" << std::endl;
        Logger::info() << "  Global Memory Cache Line Size: " << cacheLine << " bytes" << std::endl;
        Logger::info() << "  Preferred Vector Width (long): " << vecWidth << std::endl;
        Logger::info() << "  Max Clock Frequency: " << clockMHz << " MHz" << std::endl;

        if (_cpuPipelineMode == CPUPipelineMode::SVM) {
            Logger::info() << "Pipeline Mode: Hybrid CPU/GPU with SVM (zero-copy shared memory)" << std::endl;
        } else if (_cpuPipelineMode == CPUPipelineMode::ExplicitCopy) {
            Logger::info() << "Pipeline Mode: Hybrid CPU/GPU with explicit buffer copy (cross-platform)" << std::endl;
        } else {
            Logger::info() << "Pipeline Mode: Hybrid CPU/GPU (same platform, pack_to_image on CPU)" << std::endl;
        }
    } else {
        Logger::info() << "Pipeline Mode: GPU-only (no CPU device found)" << std::endl;
    }
}

void Simulation::logKernelInfo(cl_kernel kernel, const std::string &name)
{
    size_t maxWorkGroupSize;
    size_t maxWGSize;
    cl_ulong localMemUsage;
    size_t wgMultiple;
    cl_ulong privateMemUsage;

    clGetKernelWorkGroupInfo(kernel, _clDevice, CL_KERNEL_WORK_GROUP_SIZE, sizeof(size_t), &maxWorkGroupSize, nullptr);
    clGetKernelWorkGroupInfo(kernel, _clDevice, CL_KERNEL_WORK_GROUP_SIZE, sizeof(size_t), &maxWGSize, nullptr);
    clGetKernelWorkGroupInfo(kernel, _clDevice, CL_KERNEL_LOCAL_MEM_SIZE, sizeof(cl_ulong), &localMemUsage, nullptr);
    clGetKernelWorkGroupInfo(kernel, _clDevice, CL_KERNEL_PREFERRED_WORK_GROUP_SIZE_MULTIPLE, sizeof(size_t), &wgMultiple, nullptr);
    clGetKernelWorkGroupInfo(kernel, _clDevice, CL_KERNEL_PRIVATE_MEM_SIZE, sizeof(cl_ulong), &privateMemUsage, nullptr);

    Logger::info() << name << ": Max work-group size: " << maxWorkGroupSize << std::endl;
    Logger::info() << name << ": Work-group size: " << maxWGSize << std::endl;
    Logger::info() << name << ": Local memory usage: " << (localMemUsage / 1024) << " KB" << std::endl;
    Logger::info() << name << ": Preferred work-group size multiple: " << wgMultiple << std::endl;
    Logger::info() << name << ": Private memory usage: " << (privateMemUsage / 1024) << " KB" << std::endl;
}

void Simulation::step()
{
    if (!_clReady) return;

#ifdef DEBUG
    auto tstart = tbb::tick_count::now();
#endif

    executeUpdateKernel();
    executeResolveKernel();

    _curBufferIndex ^= 1;
    _currentStep++;

#ifdef DEBUG
    auto tend = tbb::tick_count::now();
    double elapsedMs = (tend - tstart).seconds() * 1000.0;
    _lastStepTime = elapsedMs;

    static size_t sampleCount = 0;
    static double mean = 0.0;
    static double m2 = 0.0;
    ++sampleCount;
    double delta = elapsedMs - mean;
    mean += delta / sampleCount;
    m2 += delta * (elapsedMs - mean);
    double variance = sampleCount > 1 ? (m2 / (sampleCount - 1)) : 0.0;
    double stddev = variance > 0.0 ? std::sqrt(variance) : 0.0;

    if ((sampleCount % 100) == 0) {
        Logger::info() << "=== Generation Stats (100 frames avg) ===" << std::endl;
        Logger::info() << "  Total generation time: last=" << elapsedMs << " ms, mean=" << mean << " ms, stddev=" << stddev << " ms" << std::endl;
    }
#endif
}

inline void Simulation::executeUpdateKernel()
{
    const size_t globalSpeciesUpdate[3] = { BLOCKS_PER_ROW, (size_t)HEIGHT, (size_t)_numSpecies };

    cl_event evUpdate = nullptr;
    cl_event waitForUpdate = _lastResolveEvent;

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        clSetKernelArgSVMPointer(_updateKernel, 0, _svmGridBuffer);
    }
    clSetKernelArg(_updateKernel, 1, sizeof(cl_uint), &_curBufferIndex);

    cl_int err = clEnqueueNDRangeKernel(_clQueue, _updateKernel, 3, nullptr, globalSpeciesUpdate, nullptr, (waitForUpdate ? 1 : 0), (waitForUpdate ? &waitForUpdate : nullptr), &evUpdate);
    if (err != CL_SUCCESS) Logger::error() << "Failed enqueue species_update err=" << err << std::endl;

#ifdef DEBUG
    clFinish(_clQueue);

    cl_ulong startUpdate;
    cl_ulong endUpdate;
    clGetEventProfilingInfo(evUpdate, CL_PROFILING_COMMAND_START, sizeof(startUpdate), &startUpdate, nullptr);
    clGetEventProfilingInfo(evUpdate, CL_PROFILING_COMMAND_END, sizeof(endUpdate), &endUpdate, nullptr);
    double elapsedmsUpdate = (endUpdate - startUpdate) * 1e-6;
    Logger::info() << "  [GPU] species_update kernel: " << elapsedmsUpdate << " ms" << std::endl;
#endif

    if (_updateEvent)
        clReleaseEvent(_updateEvent);
    _updateEvent = evUpdate;
}

inline void Simulation::executeResolveKernel()
{
    const size_t globalResolve[2] = { BLOCKS_PER_ROW, (size_t)HEIGHT };

    cl_event evResolve = nullptr;
    cl_uint frameArg = (cl_uint)(_currentStep & 0xffffffffu);

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        clSetKernelArgSVMPointer(_resolveKernel, 0, _svmGridBuffer);
    }
    clSetKernelArg(_resolveKernel, 1, sizeof(cl_uint), &_curBufferIndex);
    clSetKernelArg(_resolveKernel, 2, sizeof(cl_uint), &frameArg);

    cl_int err = clEnqueueNDRangeKernel(_clQueue, _resolveKernel, 2, nullptr, globalResolve, nullptr, 1, &_updateEvent, &evResolve);
    if (err != CL_SUCCESS) Logger::error() << "Failed enqueue resolve_conflict err=" << err << std::endl;

#ifdef DEBUG
    clFinish(_clQueue);

    cl_ulong startResolve;
    cl_ulong endResolve;
    clGetEventProfilingInfo(evResolve, CL_PROFILING_COMMAND_START, sizeof(startResolve), &startResolve, nullptr);
    clGetEventProfilingInfo(evResolve, CL_PROFILING_COMMAND_END, sizeof(endResolve), &endResolve, nullptr);
    double elapsedmsResolve = (endResolve - startResolve) * 1e-6;
    Logger::info() << "  [GPU] resolve_conflict kernel: " << elapsedmsResolve << " ms" << std::endl;
#endif

    if (_updateEvent) {
        clReleaseEvent(_updateEvent);
        _updateEvent = nullptr;
    }

    if (_lastResolveEvent)
        clReleaseEvent(_lastResolveEvent);
    _lastResolveEvent = evResolve;
}

void Simulation::stepBy(const size_t steps)
{
    if (_paused && !_executeSingleStep) return;

    if (_executeSingleStep) {
        _executeSingleStep = false;
        step();
        if (_spsCounter) _spsCounter->addSteps(1);
        return;
    }

    for (size_t i = 0; i < steps; ++i)
        step();

    if (_spsCounter) _spsCounter->addSteps(steps);
}

GLuint Simulation::texture() const
{
    return _tex;
}

void Simulation::forceUpdateTexture()
{
    updateTexture();
}

void Simulation::updateTexture()
{
    if (!_clReady || !_clImage || !_clQueue) return;

    cl_event evAcquire = nullptr;
    if (!acquireGLTexture(evAcquire)) return;

    cl_event evPack = nullptr;
    cl_uint prevBufferIndex = _curBufferIndex ^ 1;

    size_t global[1] = { (size_t)HEIGHT };

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        cl_event waitEvents[2];
        int waitCount = 0;
        if (_lastResolveEvent) waitEvents[waitCount++] = _lastResolveEvent;
        waitEvents[waitCount++] = evAcquire;

        clSetKernelArgSVMPointer(_packKernel, 0, _svmGridBuffer);
        clSetKernelArg(_packKernel, 1, sizeof(cl_mem), &_clImage);
        clSetKernelArg(_packKernel, 2, sizeof(cl_uint), &prevBufferIndex);

        cl_command_queue targetQueue = _clCpuQueue ? _clCpuQueue : _clQueue;
        cl_int err = clEnqueueNDRangeKernel(targetQueue, _packKernel, 1, nullptr, global, nullptr,  waitCount, waitEvents, &evPack);
        if (err != CL_SUCCESS) {
            Logger::error() << "pack_to_image enqueue failed (SVM): " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            return;
        }
    } else if (_cpuPipelineMode == CPUPipelineMode::ExplicitCopy) {
#ifdef DEBUG
        auto tRenderStart = tbb::tick_count::now();
#endif
        size_t bufferSize = sizeof(cl_ulong) * _gridSize * 2;

#ifdef DEBUG
        auto tStage1Start = tbb::tick_count::now();
#endif
        cl_event evGpuRead = nullptr;
        cl_int err = clEnqueueReadBuffer(_clQueue, _clGrids, CL_FALSE, 0, bufferSize, _hostStagingBuffer.data(), _lastResolveEvent ? 1 : 0, _lastResolveEvent ? &_lastResolveEvent : nullptr, &evGpuRead);
        if (err != CL_SUCCESS) {
            Logger::error() << "GPU->Host read failed: " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            return;
        }
#ifdef DEBUG
        auto tStage1End = tbb::tick_count::now();
        double stage1Ms = (tStage1End - tStage1Start).seconds() * 1000.0;
        Logger::info() << "  GPU->Host read: " << stage1Ms << " ms" << std::endl;
#endif

#ifdef DEBUG
        auto tStage2Start = tbb::tick_count::now();
#endif
        bool samePlatformMode = (_clCpuContext == _clContext);

        cl_event evCpuWrite = nullptr;
        if (samePlatformMode) {
            err = clEnqueueWriteBuffer(_clCpuQueue, _clCpuGrids, CL_FALSE, 0, bufferSize, _hostStagingBuffer.data(), 1, &evGpuRead, &evCpuWrite);
        } else {
            clFinish(_clQueue);
            err = clEnqueueWriteBuffer(_clCpuQueue, _clCpuGrids, CL_FALSE, 0, bufferSize, _hostStagingBuffer.data(), 0, nullptr, &evCpuWrite);
        }

        if (evGpuRead) clReleaseEvent(evGpuRead);
        if (err != CL_SUCCESS) {
            Logger::error() << "Host->CPU write failed: " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            return;
        }

        cl_event evCpuPack = nullptr;
        clSetKernelArg(_cpuPackKernel, 0, sizeof(cl_mem), &_clCpuGrids);
        clSetKernelArg(_cpuPackKernel, 1, sizeof(cl_mem), &_clCpuImage);
        clSetKernelArg(_cpuPackKernel, 2, sizeof(cl_uint), &prevBufferIndex);

#ifdef DEBUG
        auto tStage2End = tbb::tick_count::now();
        double stage2Ms = (tStage2End - tStage2Start).seconds() * 1000.0;
        Logger::info() << "  Host->CPU write (enqueue): " << stage2Ms << " ms" << std::endl;
#endif

        err = clEnqueueNDRangeKernel(_clCpuQueue, _cpuPackKernel, 1, nullptr, global, nullptr, 1, &evCpuWrite, &evCpuPack);
        if (err != CL_SUCCESS) {
            Logger::error() << "pack_to_image enqueue failed (ExplicitCopy): " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            if (evCpuWrite) clReleaseEvent(evCpuWrite);
            return;
        }

#ifdef DEBUG
        auto tStage4Start = tbb::tick_count::now();
#endif
        size_t origin[3] = {0, 0, 0};
        size_t region[3] = {(size_t)WIDTH, (size_t)HEIGHT, 1};
        std::vector<uint8_t> imageData(WIDTH * HEIGHT);

        cl_event evCpuImageRead = nullptr;
        err = clEnqueueReadImage(_clCpuQueue, _clCpuImage, CL_FALSE, origin, region, 0, 0,  imageData.data(), 1, &evCpuPack, &evCpuImageRead);
        if (err != CL_SUCCESS) {
            Logger::error() << "CPU image->Host read failed: " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            if (evCpuWrite) clReleaseEvent(evCpuWrite);
            if (evCpuPack) clReleaseEvent(evCpuPack);
            return;
        }

#ifdef DEBUG
        auto tStage4End = tbb::tick_count::now();
        double stage4Ms = (tStage4End - tStage4Start).seconds() * 1000.0;

        cl_ulong cpuPackStart, cpuPackEnd;
        clGetEventProfilingInfo(evCpuPack, CL_PROFILING_COMMAND_START, sizeof(cpuPackStart), &cpuPackStart, nullptr);
        clGetEventProfilingInfo(evCpuPack, CL_PROFILING_COMMAND_END, sizeof(cpuPackEnd), &cpuPackEnd, nullptr);
        double stage3KernelMs = (cpuPackEnd - cpuPackStart) * 1e-6;

        Logger::info() << "  CPU pack_to_image kernel: " << stage3KernelMs << " ms" << std::endl;
        Logger::info() << "  CPU->Host image read: " << stage4Ms << " ms" << std::endl;

        auto tStage5Start = tbb::tick_count::now();
#endif

        if (!samePlatformMode)
            clFinish(_clCpuQueue);

        cl_event waitForWrite[2];
        int waitCount = 0;
        if (evAcquire) waitForWrite[waitCount++] = evAcquire;
        if (samePlatformMode && evCpuImageRead) waitForWrite[waitCount++] = evCpuImageRead;

        err = clEnqueueWriteImage(_clQueue, _clImage, CL_FALSE, origin, region, 0, 0, imageData.data(), waitCount, waitCount > 0 ? waitForWrite : nullptr, &evPack);
        if (evCpuImageRead) clReleaseEvent(evCpuImageRead);
        if (err != CL_SUCCESS) {
            Logger::error() << "Host->GPU texture write failed: " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            if (evCpuWrite) clReleaseEvent(evCpuWrite);
            if (evCpuPack) clReleaseEvent(evCpuPack);
            return;
        }

        if (evCpuWrite) clReleaseEvent(evCpuWrite);
        if (evCpuPack) clReleaseEvent(evCpuPack);

#ifdef DEBUG
        auto tStage5End = tbb::tick_count::now();
        double stage5Ms = (tStage5End - tStage5Start).seconds() * 1000.0;
        Logger::info() << "  Host->GPU texture write (enqueue): " << stage5Ms << " ms" << std::endl;

        auto tRenderEnd = tbb::tick_count::now();
        double totalRenderMs = (tRenderEnd - tRenderStart).seconds() * 1000.0;
        Logger::info() << "  [Total Render Pipeline]: " << totalRenderMs << " ms" << std::endl;
#endif

    } else {
        cl_event waitEvents[2];
        int waitCount = 0;
        if (_lastResolveEvent) waitEvents[waitCount++] = _lastResolveEvent;
        if (evAcquire) waitEvents[waitCount++] = evAcquire;

        clSetKernelArg(_packKernel, 0, sizeof(cl_mem), &_clGrids);
        clSetKernelArg(_packKernel, 1, sizeof(cl_mem), &_clImage);
        clSetKernelArg(_packKernel, 2, sizeof(cl_uint), &prevBufferIndex);

        cl_command_queue targetQueue = _clCpuQueue ? _clCpuQueue : _clQueue;
        cl_int err = clEnqueueNDRangeKernel(targetQueue, _packKernel, 1, nullptr, global, nullptr, waitCount, waitEvents, &evPack);
        if (err != CL_SUCCESS) {
            Logger::error() << "pack_to_image enqueue failed: " << err << std::endl;
            clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 0, nullptr, nullptr);
            if (evAcquire) clReleaseEvent(evAcquire);
            return;
        }
    }

#ifdef DEBUG
    if (_cpuPipelineMode != CPUPipelineMode::ExplicitCopy) {
        cl_command_queue debugQueue = (_cpuPipelineMode != CPUPipelineMode::Disabled && _clCpuQueue) ? _clCpuQueue : _clQueue;
        clFinish(debugQueue);

        cl_ulong startPack;
        cl_ulong endPack;
        clGetEventProfilingInfo(evPack, CL_PROFILING_COMMAND_START, sizeof(startPack), &startPack, nullptr);
        clGetEventProfilingInfo(evPack, CL_PROFILING_COMMAND_END, sizeof(endPack), &endPack, nullptr);
        double elapsedmsPack = (endPack - startPack) * 1e-6;

        if (_cpuPipelineMode == CPUPipelineMode::SVM) {
            Logger::info() << "=== Render Pipeline (SVM Mode) ===" << std::endl;
            Logger::info() << "  [CPU] pack_to_image kernel: " << elapsedmsPack << " ms" << std::endl;
        } else {
            Logger::info() << "=== Render Pipeline (GPU-Only Mode) ===" << std::endl;
            Logger::info() << "  [GPU] pack_to_image kernel: " << elapsedmsPack << " ms" << std::endl;
        }
    }
#endif

    cl_event evRelease = nullptr;
    cl_int err = clEnqueueReleaseGLObjects(_clQueue, 1, &_clImage, 1, &evPack, &evRelease);
    if (err != CL_SUCCESS) {
        Logger::error() << "clEnqueueReleaseGLObjects failed: " << err << std::endl;
        if (evAcquire) clReleaseEvent(evAcquire);
        if (evPack) clReleaseEvent(evPack);
        return;
    }

    if (_lastPackEvent) clReleaseEvent(_lastPackEvent);
    _lastPackEvent = evPack;

    if (evAcquire) clReleaseEvent(evAcquire);
    if (evRelease) clReleaseEvent(evRelease);
}

bool Simulation::acquireGLTexture(cl_event &evAcquire)
{
    if (!_clQueue) {
        Logger::warn() << "Cannot acquire GL texture: _clQueue is null" << std::endl;
        return false;
    }

    cl_int err = clEnqueueAcquireGLObjects(_clQueue, 1, &_clImage, 0, nullptr, &evAcquire);
    if (err != CL_SUCCESS) {
        Logger::warn() << "clEnqueueAcquireGLObjects failed: " << err << ". Falling back to CPU upload." << std::endl;
        return false;
    }
    return true;
}

void Simulation::initializeRandomGrids(std::vector<cl_ulong> &hostInit)
{
    std::random_device rd;
    std::mt19937_64 rng(rd());
    std::uniform_int_distribution<int> speciesDist(0, _numSpecies - 1);

    for (int y = 0; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x)
            setCell(hostInit, speciesDist(rng), y, x, true);

    _curBufferIndex = 0;
}

bool Simulation::loadPatternFromFile(const std::string &filename, std::vector<cl_ulong> &hostInit)
{
    std::ifstream file(filename);
    if (!file.is_open()) {
        Logger::error() << "Failed to open pattern file: " << filename << std::endl;
        return false;
    }

    int gridWidth = 0;
    int gridHeight = 0;
    int x = 0;
    int y = 0;
    int xOffset = 0;
    int yOffset = 0;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line[0] != '#' && !loadRLELine(line, gridWidth, gridHeight, x, y, xOffset, yOffset, hostInit)) {
            Logger::error() << "Failed to parse RLE line: " << line << std::endl;
            return false;
        }
    }
    return true;
}

bool Simulation::loadRLELine(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset, std::vector<cl_ulong> &outInitData)
{
    if (line[0] == 'x') return parseRLEHeader(line, gridWidth, gridHeight, x, y, xOffset, yOffset);

    int count = 0;
    for (char c : line) {
        if (std::isdigit(c)) {
            count = count * 10 + (c - '0');
        } else if (c == 'b' || c == 'o') {
            if (!processRLECell(c, count, x, y, xOffset, yOffset, outInitData)) return false;
        } else if (c == '$') {
            y += (count == 0 ? 1 : count);
            x = 0;
            count = 0;
        } else if (c == '!') {
            break;
        } else if (!std::isspace(c)) {
            Logger::error() << "Unknown character in RLE: " << c << std::endl;
            return false;
        }
    }
    return true;
}

bool Simulation::parseRLEHeader(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset)
{
    int xVal = 0, yVal = 0;
    if (sscanf(line.c_str(), "x = %d , y = %d", &xVal, &yVal) != 2) {
        Logger::error() << "Failed to parse RLE header" << std::endl;
        return false;
    }

    gridWidth = xVal;
    gridHeight = yVal;
    xOffset = (WIDTH - gridWidth) / 2;
    yOffset = (HEIGHT - gridHeight) / 2;
    x = y = 0;
    return true;
}

bool Simulation::processRLECell(const char c, int &count, int &x, int &y, const int xOffset, const int yOffset, std::vector<cl_ulong> &outInitData)
{
    if (count == 0) count = 1;
    for (int i = 0; i < count; ++i) {
        const int gx = x + xOffset;
        const int gy = y + yOffset;
        if (c == 'o' && gx >= 0 && gx < WIDTH && gy >= 0 && gy < HEIGHT) {
            setCell(outInitData, 0, gy, gx, true);
        } else if (c == 'o') {
            Logger::error() << "Pattern exceeds grid bounds at (" << gx << ", " << gy << ")" << std::endl;
            return false;
        }
        ++x;
    }
    count = 0;
    return true;
}

inline void Simulation::setCell(std::vector<cl_ulong> &gridData, const int species, const int y, const int x, const bool alive)
{
    setCell(gridData.data(), species, y, x, alive);
}

inline void Simulation::setCell(cl_ulong *gridData, const int species, const int y, const int x, const bool alive)
{
    const int bx = x >> 6;
    const int bit = x & 63;
    if (alive)
        gridData[species * (GRID_BLOCKS_PER_ROW * GRID_HEIGHT) + (y + VERTICAL_PADDING) * GRID_BLOCKS_PER_ROW + bx + HORIZONTAL_PADDING] |= (1ULL << bit);
    else
        gridData[species * (GRID_BLOCKS_PER_ROW * GRID_HEIGHT) + (y + VERTICAL_PADDING) * GRID_BLOCKS_PER_ROW + bx + HORIZONTAL_PADDING] &= ~(1ULL << bit);
}

void Simulation::randomizeGrid()
{
    if (!_clReady) return;

    clFinish(_clQueue);

    std::vector<cl_ulong> hostInit(_gridSize * 2, 0);
    initializeRandomGrids(hostInit);

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        std::memcpy(_svmGridBuffer, hostInit.data(), sizeof(cl_ulong) * hostInit.size());
    } else {
        clEnqueueWriteBuffer(_clQueue, _clGrids, CL_TRUE, 0, sizeof(cl_ulong) * hostInit.size(), hostInit.data(), 0, nullptr, nullptr);

        if (_cpuPipelineMode == CPUPipelineMode::ExplicitCopy && _clCpuGrids) {
            clEnqueueWriteBuffer(_clCpuQueue, _clCpuGrids, CL_TRUE, 0, sizeof(cl_ulong) * hostInit.size(), hostInit.data(), 0, nullptr, nullptr);
        }
    }

    _currentStep = 0;
    if (_spsCounter) _spsCounter->reset();

    forceUpdateTexture();
}

size_t Simulation::getAliveCellCount() const
{
    if (!_clReady) return 0;

    std::vector<cl_ulong> tmp(_gridSize * 2);

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        std::memcpy(tmp.data(), _svmGridBuffer, sizeof(cl_ulong) * _gridSize * 2);
    } else {
        clEnqueueReadBuffer(_clQueue, _clGrids, CL_TRUE, 0, sizeof(cl_ulong) * _gridSize * 2, tmp.data(), 0, nullptr, nullptr);
    }

    size_t count = 0;
    for (size_t i = 0; i < _gridSize; ++i)
        count += __builtin_popcountll((uint64_t)tmp[i]);
    return count;
}

size_t Simulation::getCurrentStep() const { return _currentStep; }
double Simulation::getLastStepTime() const { return _lastStepTime; }
double Simulation::getSPS() const { return _spsCounter ? _spsCounter->getSPS() : 0.0; }

void Simulation::pause() { _paused = true; }
void Simulation::resume() { _paused = false; }
void Simulation::togglePause() { _paused = !_paused; }
bool Simulation::isPaused() const { return _paused; }
void Simulation::executeStep() { _executeSingleStep = true; }
void Simulation::setStepsPerFrame(const int steps) { _stepsPerFrame = std::max(1, steps); }
int Simulation::getStepsPerFrame() const { return _stepsPerFrame; }
void Simulation::setSpeedrunMode(const bool enabled) { _speedrunMode = enabled; }
bool Simulation::isSpeedrunMode() const { return _speedrunMode; }

void Simulation::placeCells(const int centerX, const int centerY, const int patchSize, const uint8_t species, const bool dense, const bool randomSpecies)
{
    CellPlacementRequest request{centerX, centerY, patchSize, species, dense, randomSpecies};

    if (tryEnqueueCellPlacement(request)) return;

    std::lock_guard<tbb::spin_mutex> lock(_cellPlacementMutex);
    _pendingCellPlacements.push_back(request);
}

bool Simulation::tryEnqueueCellPlacement(const CellPlacementRequest &request)
{
    size_t tail = _cellPlacementTail.load(std::memory_order_relaxed);
    size_t nextTail = (tail + 1) % CELL_PLACEMENT_QUEUE_SIZE;
    if (nextTail == _cellPlacementHead.load(std::memory_order_acquire)) return false;
    _cellPlacementQueue[tail] = request;
    _cellPlacementTail.store(nextTail, std::memory_order_release);
    return true;
}

size_t Simulation::dequeueCellPlacements(CellPlacementRequest* buffer, size_t maxCount)
{
    size_t count = 0;
    size_t head = _cellPlacementHead.load(std::memory_order_relaxed);
    size_t tail = _cellPlacementTail.load(std::memory_order_acquire);

    while (head != tail && count < maxCount) {
        buffer[count++] = _cellPlacementQueue[head];
        head = (head + 1) % CELL_PLACEMENT_QUEUE_SIZE;
    }
    if (count > 0) _cellPlacementHead.store(head, std::memory_order_release);
    return count;
}

void Simulation::processPendingCellPlacements()
{
    constexpr size_t BATCH_SIZE = 64;
    CellPlacementRequest batch[BATCH_SIZE];

    size_t count = dequeueCellPlacements(batch, BATCH_SIZE);
    for (size_t i = 0; i < count; ++i) executeCellPlacement(batch[i]);

    std::deque<CellPlacementRequest> requests;
    {
        std::lock_guard<tbb::spin_mutex> lock(_cellPlacementMutex);
        requests.swap(_pendingCellPlacements);
    }
    for (const auto &request : requests) executeCellPlacement(request);
}

void Simulation::executeCellPlacement(const CellPlacementRequest &request)
{
    if (!_clReady) return;

    clFinish(_clQueue);

    auto &rng = _threadLocalRNG.local();
    int halfSize = request.patchSize / 2;

    std::vector<cl_ulong> hostInit(_gridSize * 2, 0);

    placeCellsInPatch(request, rng, halfSize, hostInit);

    if (_cpuPipelineMode == CPUPipelineMode::SVM) {
        std::memcpy(_svmGridBuffer, hostInit.data(), sizeof(cl_ulong) * hostInit.size());
    } else {
        clEnqueueWriteBuffer(_clQueue, _clGrids, CL_TRUE, 0, sizeof(cl_ulong) * hostInit.size(), hostInit.data(), 0, nullptr, nullptr);

        if (_cpuPipelineMode == CPUPipelineMode::ExplicitCopy && _clCpuGrids) {
            clEnqueueWriteBuffer(_clCpuQueue, _clCpuGrids, CL_TRUE, 0, sizeof(cl_ulong) * hostInit.size(), hostInit.data(), 0, nullptr, nullptr);
        }
    }

    forceUpdateTexture();
}

void Simulation::placeCellsInPatch(const CellPlacementRequest &request, Xorshift64 &rng, int halfSize, std::vector<cl_ulong> &hostInit)
{
    for (int dy = -halfSize; dy <= halfSize; ++dy) {
        for (int dx = -halfSize; dx <= halfSize; ++dx) {
            int x = request.centerX + dx;
            int y = request.centerY + dy;

            if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) continue;
            if (!request.dense && (rng.randomUpto(2) == 0)) continue;

            clearCellAllSpecies(hostInit, y, x);

            if (request.species != 0) {
                int targetSpecies = request.randomSpecies ? rng.randomUpto(_numSpecies) : (request.species - 1);
                if (targetSpecies >= 0 && targetSpecies < _numSpecies) {
                    setCellBothBuffers(hostInit, targetSpecies, y, x, true);
                }
            }
        }
    }
}

void Simulation::clearCellAllSpecies(std::vector<cl_ulong> &hostInit, int y, int x)
{
    PRAGMA_UNROLL(10)
    for (int s = 0; s < _numSpecies; ++s) {
        setCell(hostInit.data() + _gridSize * _curBufferIndex, s, y, x, false);
        setCell(hostInit.data() + _gridSize * !_curBufferIndex, s, y, x, false);
    }
}

void Simulation::setCellBothBuffers(std::vector<cl_ulong> &hostInit, int species, int y, int x, bool alive)
{
    setCell(hostInit.data() + _gridSize * _curBufferIndex, species, y, x, alive);
    setCell(hostInit.data() + _gridSize * !_curBufferIndex, species, y, x, alive);
}

void Simulation::destroy()
{
    _cellUpdateArena.reset();

    cleanupOpenCLResources();
    _clReady = false;

    if (_rdr) _rdr->destroyTexture(_tex);
}

bool Simulation::setupCrossPlatformCPUPipeline()
{
    cl_platform_id cpuPlatform = nullptr;
    _clCpuDevice = findAnyCPUDevice(cpuPlatform);

    if (!_clCpuDevice) {
        return false;
    }

    Logger::info() << "CPU device found on different platform - attempting cross-platform setup" << std::endl;

    if (trySetupSVMPipeline()) {
        Logger::info() << "Cross-platform pipeline enabled using SVM (Shared Virtual Memory)" << std::endl;
        return true;
    }

    if (setupExplicitCopyPipeline()) {
        Logger::info() << "Cross-platform pipeline enabled using explicit buffer copy" << std::endl;
        return true;
    }

    Logger::warn() << "Cross-platform pipeline setup failed, falling back to GPU-only mode" << std::endl;
    _clCpuDevice = nullptr;
    return false;
}

bool Simulation::trySetupSVMPipeline()
{
    if (!_clContext) {
        Logger::error() << "Cannot setup SVM: _clContext is null" << std::endl;
        return false;
    }

    cl_device_svm_capabilities gpuSvmCaps = 0;
    cl_device_svm_capabilities cpuSvmCaps = 0;

    cl_int err = clGetDeviceInfo(_clDevice, CL_DEVICE_SVM_CAPABILITIES, sizeof(cl_device_svm_capabilities), &gpuSvmCaps, nullptr);
    if (err != CL_SUCCESS) {
        Logger::info() << "GPU does not support SVM (OpenCL 2.0+ required)" << std::endl;
        return false;
    }

    err = clGetDeviceInfo(_clCpuDevice, CL_DEVICE_SVM_CAPABILITIES, sizeof(cl_device_svm_capabilities), &cpuSvmCaps, nullptr);
    if (err != CL_SUCCESS) {
        Logger::info() << "CPU does not support SVM (OpenCL 2.0+ required)" << std::endl;
        return false;
    }

    bool gpuSupportsFineGrain = (gpuSvmCaps & CL_DEVICE_SVM_FINE_GRAIN_BUFFER) != 0;
    bool cpuSupportsFineGrain = (cpuSvmCaps & CL_DEVICE_SVM_FINE_GRAIN_BUFFER) != 0;

    if (!gpuSupportsFineGrain || !cpuSupportsFineGrain) {
        Logger::info() << "SVM fine-grain buffer not supported on both devices" << std::endl;
        Logger::info() << "  GPU fine-grain: " << (gpuSupportsFineGrain ? "yes" : "no") << std::endl;
        Logger::info() << "  CPU fine-grain: " << (cpuSupportsFineGrain ? "yes" : "no") << std::endl;
        return false;
    }

    size_t bufferSize = sizeof(cl_ulong) * _gridSize * 2;
    _svmGridBuffer = clSVMAlloc(_clContext, CL_MEM_READ_WRITE | CL_MEM_SVM_FINE_GRAIN_BUFFER, bufferSize, 0);
    if (!_svmGridBuffer) {
        Logger::error() << "Failed to allocate SVM buffer" << std::endl;
        return false;
    }

    Logger::info() << "SVM buffer allocated: " << (bufferSize / 1024 / 1024) << " MB" << std::endl;
    _cpuPipelineMode = CPUPipelineMode::SVM;
    return true;
}

bool Simulation::setupExplicitCopyPipeline()
{
    Logger::info() << "Setting up explicit buffer copy pipeline" << std::endl;

    cl_platform_id gpuPlatform = nullptr, cpuPlatform = nullptr;
    clGetDeviceInfo(_clDevice, CL_DEVICE_PLATFORM, sizeof(cl_platform_id), &gpuPlatform, nullptr);
    clGetDeviceInfo(_clCpuDevice, CL_DEVICE_PLATFORM, sizeof(cl_platform_id), &cpuPlatform, nullptr);

    bool samePlatform = (gpuPlatform == cpuPlatform);
    cl_context cpuContext = nullptr;

    if (samePlatform) {
        cpuContext = _clContext;
        _clCpuContext = _clContext;
        Logger::info() << "Using shared context" << std::endl;
    } else {
        cl_context_properties props[] = { CL_CONTEXT_PLATFORM, (cl_context_properties)cpuPlatform, 0 };
        cl_int err;
        _clCpuContext = clCreateContext(props, 1, &_clCpuDevice, nullptr, nullptr, &err);
        if (err != CL_SUCCESS) {
            Logger::error() << "Failed to create CPU context: " << err << std::endl;
            return false;
        }
        cpuContext = _clCpuContext;
        Logger::info() << "Created separate CPU context" << std::endl;
    }

    size_t bufferSize = sizeof(cl_ulong) * _gridSize * 2;
    cl_int err;
    _clCpuGrids = clCreateBuffer(cpuContext, CL_MEM_READ_WRITE, bufferSize, nullptr, &err);
    if (err != CL_SUCCESS) {
        Logger::error() << "Failed to create CPU grid buffer: " << err << std::endl;
        if (!samePlatform && _clCpuContext) {
            clReleaseContext(_clCpuContext);
            _clCpuContext = nullptr;
        }
        return false;
    }

    std::vector<std::string> sourceStrings;
    std::vector<const char*> sources;

    for (const auto& name : { "kernels/species_update.cl", "kernels/resolve_conflict.cl", "kernels/pack_to_image.cl" }) {
        std::ifstream file(name);
        if (!file) {
            Logger::error() << "Failed to open " << name << " for CPU compilation" << std::endl;
            clReleaseMemObject(_clCpuGrids);
            _clCpuGrids = nullptr;
            return false;
        }
        std::string src((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        sourceStrings.push_back(std::move(src));
    }

    sources.reserve(sourceStrings.size());
    for (auto& s : sourceStrings) sources.push_back(s.c_str());

    _clCpuProgram = clCreateProgramWithSource(cpuContext, sources.size(), sources.data(), nullptr, &err);
    if (err != CL_SUCCESS) {
        Logger::error() << "Failed to create CPU program: " << err << std::endl;
        clReleaseMemObject(_clCpuGrids);
        _clCpuGrids = nullptr;
        if (!samePlatform && _clCpuContext) {
            clReleaseContext(_clCpuContext);
            _clCpuContext = nullptr;
        }
        return false;
    }

    std::ostringstream opt;
    opt << "-cl-mad-enable -cl-fast-relaxed-math -cl-unsafe-math-optimizations -cl-finite-math-only"
        << " -D GRID_BLOCKS_PER_ROW=" << GRID_BLOCKS_PER_ROW
        << " -D GRID_HEIGHT=" << GRID_HEIGHT
        << " -D BLOCKS_PER_ROW=" << BLOCKS_PER_ROW
        << " -D SPECIES_STRIDE=" << _speciesStride
        << " -D NUM_SPECIES=" << static_cast<int>(_numSpecies)
        << " -D HORIZONTAL_PADDING=" << HORIZONTAL_PADDING
        << " -D VERTICAL_PADDING=" << VERTICAL_PADDING
        << " -D GRID_SIZE=" << _gridSize;

    std::string options = opt.str();
    err = clBuildProgram(_clCpuProgram, 1, &_clCpuDevice, options.c_str(), nullptr, nullptr);
    if (err != CL_SUCCESS) {
        clLogBuildErrors(_clCpuProgram, _clCpuDevice);
        Logger::error() << "Failed to build CPU program: " << err << std::endl;
        clReleaseProgram(_clCpuProgram);
        _clCpuProgram = nullptr;
        clReleaseMemObject(_clCpuGrids);
        _clCpuGrids = nullptr;
        if (!samePlatform && _clCpuContext) {
            clReleaseContext(_clCpuContext);
            _clCpuContext = nullptr;
        }
        return false;
    }

    _cpuPackKernel = clCreateKernel(_clCpuProgram, "pack_to_image", &err);
    if (err != CL_SUCCESS) {
        Logger::error() << "Failed to create CPU pack kernel: " << err << std::endl;
        clReleaseProgram(_clCpuProgram);
        _clCpuProgram = nullptr;
        clReleaseMemObject(_clCpuGrids);
        _clCpuGrids = nullptr;
        if (!samePlatform && _clCpuContext) {
            clReleaseContext(_clCpuContext);
            _clCpuContext = nullptr;
        }
        return false;
    }

    cl_image_format imgFormat;
    imgFormat.image_channel_order = CL_R;
    imgFormat.image_channel_data_type = CL_UNSIGNED_INT8;

    cl_image_desc imgDesc;
    std::memset(&imgDesc, 0, sizeof(imgDesc));
    imgDesc.image_type = CL_MEM_OBJECT_IMAGE2D;
    imgDesc.image_width = WIDTH;
    imgDesc.image_height = HEIGHT;

    _clCpuImage = clCreateImage(cpuContext, CL_MEM_WRITE_ONLY, &imgFormat, &imgDesc, nullptr, &err);
    if (err != CL_SUCCESS) {
        Logger::error() << "Failed to create CPU image buffer: " << err << std::endl;
        clReleaseKernel(_cpuPackKernel);
        _cpuPackKernel = nullptr;
        clReleaseProgram(_clCpuProgram);
        _clCpuProgram = nullptr;
        clReleaseMemObject(_clCpuGrids);
        _clCpuGrids = nullptr;
        if (!samePlatform && _clCpuContext) {
            clReleaseContext(_clCpuContext);
            _clCpuContext = nullptr;
        }
        return false;
    }

    _hostStagingBuffer.resize(_gridSize * 2);

    Logger::info() << "CPU pack kernel compiled successfully" << std::endl;
    Logger::info() << "Created CPU image buffer: " << WIDTH << "x" << HEIGHT << std::endl;
    Logger::info() << "Allocated host staging buffer: " << (bufferSize / 1024 / 1024) << " MB" << std::endl;
    _cpuPipelineMode = CPUPipelineMode::ExplicitCopy;
    return true;
}

void Simulation::cleanupOpenCLResources()
{
    if (_clQueue) {
        clFinish(_clQueue);
        clReleaseCommandQueue(_clQueue);
        _clQueue = nullptr;
    }
    if (_clCpuQueue) {
        clFinish(_clCpuQueue);
        clReleaseCommandQueue(_clCpuQueue);
        _clCpuQueue = nullptr;
    }
    if (_updateEvent) {
        clReleaseEvent(_updateEvent);
        _updateEvent = nullptr;
    }
    if (_lastResolveEvent) {
        clReleaseEvent(_lastResolveEvent);
        _lastResolveEvent = nullptr;
    }
    if (_lastPackEvent) {
        clReleaseEvent(_lastPackEvent);
        _lastPackEvent = nullptr;
    }
    if (_cpuPackKernel) {
        clReleaseKernel(_cpuPackKernel);
        _cpuPackKernel = nullptr;
    }
    if (_updateKernel) {
        clReleaseKernel(_updateKernel);
        _updateKernel = nullptr;
    }
    if (_resolveKernel) {
        clReleaseKernel(_resolveKernel);
        _resolveKernel = nullptr;
    }
    if (_packKernel) {
        clReleaseKernel(_packKernel);
        _packKernel = nullptr;
    }
    if (_clCpuProgram) {
        clReleaseProgram(_clCpuProgram);
        _clCpuProgram = nullptr;
    }
    if (_clProgram) {
        clReleaseProgram(_clProgram);
        _clProgram = nullptr;
    }
    if (_clCpuImage) {
        clReleaseMemObject(_clCpuImage);
        _clCpuImage = nullptr;
    }
    if (_clImage) {
        clReleaseMemObject(_clImage);
        _clImage = nullptr;
    }
    if (_clCpuGrids) {
        clReleaseMemObject(_clCpuGrids);
        _clCpuGrids = nullptr;
    }
    if (_clGrids) {
        clReleaseMemObject(_clGrids);
        _clGrids = nullptr;
    }
    if (_svmGridBuffer && _clContext) {
        clSVMFree(_clContext, _svmGridBuffer);
        _svmGridBuffer = nullptr;
    }
    if (_clCpuContext && _clCpuContext != _clContext) {
        clReleaseContext(_clCpuContext);
        _clCpuContext = nullptr;
    }
    if (_clContext) {
        clReleaseContext(_clContext);
        _clContext = nullptr;
    }
}

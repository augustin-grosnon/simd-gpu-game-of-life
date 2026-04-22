#pragma once

#include "Renderer.hpp"
#include "Parameters.hpp"
#include "Xorshift.hpp"
#include "SPSCounter.hpp"
#include <GL/glew.h>
#include <memory>
#include <random>
#include <optional>
#include <deque>
#include <array>
#include <tbb/task_arena.h>
#include <tbb/parallel_for.h>
#include <tbb/blocked_range2d.h>
#include <tbb/enumerable_thread_specific.h>
#include <tbb/spin_mutex.h>
#define CL_TARGET_OPENCL_VERSION 300
#include <CL/cl.h>

namespace gol::engine
{
    using gol::core::HEIGHT;
    using gol::core::BLOCKS_PER_ROW;
    using gol::core::MAX_SPECIES;
    using gol::graphics::Renderer;

    static constexpr int VERTICAL_PADDING = 1;
    static constexpr int HORIZONTAL_PADDING = 8;
    static constexpr int GRID_HEIGHT = HEIGHT + VERTICAL_PADDING * 2;
    static constexpr int GRID_BLOCKS_PER_ROW = BLOCKS_PER_ROW + HORIZONTAL_PADDING * 2;

    struct CellPlacementRequest
    {
        int centerX;
        int centerY;
        int patchSize;
        uint8_t species;
        bool dense;
        bool randomSpecies;
    };

    class Simulation
    {
        public:
            bool init(Renderer &r, int numSpecies, std::optional<std::string> patternFile = std::nullopt);
            void step();
            void stepBy(size_t steps);
            void updateTexture();
            void randomizeGrid();
            GLuint texture() const;
            void destroy();
            size_t getAliveCellCount() const;
            size_t getCurrentStep() const;
            double getLastStepTime() const;
            double getSPS() const;
            void placeCells(const int centerX, const int centerY, const int patchSize, const uint8_t species, const bool dense, const bool randomSpecies);
            void processPendingCellPlacements();

            bool tryEnqueueCellPlacement(const CellPlacementRequest &request);
            size_t dequeueCellPlacements(CellPlacementRequest *buffer, size_t maxCount);

            void pause();
            void resume();
            void togglePause();
            bool isPaused() const;
            void executeStep();
            void setStepsPerFrame(int steps);
            int getStepsPerFrame() const;
            void setSpeedrunMode(bool enabled);
            bool isSpeedrunMode() const;

        private:
            bool initializeBasicState(Renderer &r, int numSpecies);
            bool initializeGridData(std::optional<std::string> patternFile, std::vector<cl_ulong> &hostInit);
            bool initializeOpenCL(const std::vector<cl_ulong> &hostInit);
            bool setupOpenCLContext();
            bool createBasicOpenCLContext();
            bool createCommandQueue();
            bool buildKernels();
            bool loadAndCompileKernelSources();
            bool setupBuffersAndTexture(const std::vector<cl_ulong> &hostInit);
            void configureKernelArguments();
            void logDeviceInfo();
            void logKernelInfo(cl_kernel kernel, const std::string &name);

            inline void executeUpdateKernel();
            inline void executeResolveKernel();
            bool acquireGLTexture(cl_event &evAcquire);

            void placeCellsInPatch(const CellPlacementRequest &request, Xorshift64 &rng, int halfSize, std::vector<cl_ulong> &hostInit);
            void clearCellAllSpecies(std::vector<cl_ulong> &hostInit, int y, int x);
            void setCellBothBuffers(std::vector<cl_ulong> &hostInit, int species, int y, int x, bool alive);
            void cleanupOpenCLResources();

            void initializeRandomGrids(std::vector<cl_ulong> &outInitData);
            bool loadPatternFromFile(const std::string &filename, std::vector<cl_ulong> &outInitData);
            bool loadRLELine(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset, std::vector<cl_ulong> &outInitData);
            bool parseRLEHeader(const std::string &line, int &gridWidth, int &gridHeight, int &x, int &y, int &xOffset, int &yOffset);
            bool processRLECell(const char c, int &count, int &x, int &y, const int xOffset, const int yOffset, std::vector<cl_ulong> &outInitData);
            void setCell(std::vector<cl_ulong> &gridData, const int species, const int y, const int x, const bool alive);
            void setCell(cl_ulong *gridData, const int species, const int y, const int x, const bool alive);
            void forceUpdateTexture();
            void executeCellPlacement(const CellPlacementRequest &request);

            Renderer *_rdr = nullptr;
            unsigned char _numSpecies = 0;
            GLuint _tex = 0;

            std::unique_ptr<tbb::task_arena> _cellUpdateArena = nullptr;
            tbb::enumerable_thread_specific<Xorshift64> _threadLocalRNG;

            static constexpr size_t CELL_PLACEMENT_QUEUE_SIZE = 1024;
            std::array<CellPlacementRequest, CELL_PLACEMENT_QUEUE_SIZE> _cellPlacementQueue;
            std::atomic<size_t> _cellPlacementHead{0};
            std::atomic<size_t> _cellPlacementTail{0};
            mutable tbb::spin_mutex _cellPlacementMutex;
            std::deque<CellPlacementRequest> _pendingCellPlacements;

            double _lastStepTime = 0.0;
            size_t _currentStep = 0;

            bool _paused = false;
            bool _executeSingleStep = false;
            int _stepsPerFrame = 1;
            bool _speedrunMode = false;
            std::unique_ptr<gol::graphics::SPSCounter> _spsCounter;

            bool _clReady = false;
            cl_platform_id _clPlatform = nullptr;
            cl_device_id _clDevice = nullptr;
            cl_device_id _clCpuDevice = nullptr;
            cl_context _clContext = nullptr;
            cl_context _clCpuContext = nullptr;
            cl_command_queue _clQueue = nullptr;
            cl_command_queue _clCpuQueue = nullptr;
            cl_program _clProgram = nullptr;
            cl_program _clCpuProgram = nullptr;
            cl_kernel _updateKernel = nullptr;
            cl_kernel _resolveKernel = nullptr;
            cl_kernel _packKernel = nullptr;
            cl_kernel _cpuPackKernel = nullptr;

            cl_mem _clGrids = nullptr;
            cl_mem _clCpuGrids = nullptr;
            size_t _gridSize = 0;
            int _curBufferIndex = 0;
            cl_event _lastResolveEvent = nullptr;
            cl_event _updateEvent = nullptr;
            cl_event _lastPackEvent = nullptr;

            cl_mem _clImage = nullptr;
            cl_mem _clCpuImage = nullptr;

            size_t _speciesStride = 0;

            enum class CPUPipelineMode
            {
                Disabled,
                SVM,
                ExplicitCopy
            };
            CPUPipelineMode _cpuPipelineMode = CPUPipelineMode::Disabled;
            void *_svmGridBuffer = nullptr;
            std::vector<cl_ulong> _hostStagingBuffer;
            bool setupCrossPlatformCPUPipeline();
            bool trySetupSVMPipeline();
            bool setupExplicitCopyPipeline();
    };
}

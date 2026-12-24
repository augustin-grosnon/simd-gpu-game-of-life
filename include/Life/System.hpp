#ifndef LIFE_SYSTEM_HPP
#define LIFE_SYSTEM_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace Life
{

struct Core
{
    int processor = 0;

    bool isEfficiency = false;
};

struct SystemInfo
{
    std::string os;

    std::string cpu;

    int logicalProcessors = 0;

    int physicalCores = 0;

    int efficiencyCores = 0;

    std::uint64_t l1dBytes = 0;

    std::uint64_t l2Bytes = 0;

    std::uint64_t l3Bytes = 0;
};

[[nodiscard]]
auto systemInfo() -> SystemInfo;

// * performance cores come first.
[[nodiscard]]
auto physicalCores() -> std::vector<Core>;

auto pinCurrentThread(int processor) -> void;

} // namespace Life

#endif // LIFE_SYSTEM_HPP

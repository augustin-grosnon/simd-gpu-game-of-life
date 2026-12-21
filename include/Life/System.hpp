#ifndef LIFE_SYSTEM_HPP
#define LIFE_SYSTEM_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace Life
{

struct SystemInfo
{
    std::string os;

    std::string cpu;

    int logicalProcessors = 0;

    int physicalCores = 0;

    std::uint64_t l1dBytes = 0;

    std::uint64_t l2Bytes = 0;

    std::uint64_t l3Bytes = 0;
};

[[nodiscard]]
auto systemInfo() -> SystemInfo;

[[nodiscard]]
auto physicalCores() -> std::vector<int>;

auto pinCurrentThread(int processor) -> void;

} // namespace Life

#endif // LIFE_SYSTEM_HPP

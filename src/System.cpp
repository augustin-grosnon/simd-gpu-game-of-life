#include "Life/System.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <format>
#include <fstream>
#include <sched.h>
#include <set>
#endif

#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
#include <cpuid.h>
#endif

namespace Life
{

namespace
{

auto trimmed(
    std::string text
) -> std::string
{
    const auto isSpace = [](char letter) -> bool { return letter == ' ' || letter == '\t'; };

    text.erase(text.begin(), std::ranges::find_if_not(text, isSpace));

    while (!text.empty() && (isSpace(text.back()) || text.back() == '\n' || text.back() == '\r'))
    {
        text.pop_back();
    }

    return text;
}

auto withoutTrademarks(
    std::string name
) -> std::string
{
    for (const auto* mark : {"(R)", "(TM)"})
    {
        for (auto position = name.find(mark); position != std::string::npos;
             position = name.find(mark))
        {
            name.erase(position, std::string_view(mark).size());
        }
    }

    return trimmed(name);
}

#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
auto brandString() -> std::string
{
    std::string brand;

    for (unsigned int leaf = 0x80000002; leaf <= 0x80000004; ++leaf)
    {
        unsigned int registers[4]{};

        if (__get_cpuid(leaf, &registers[0], &registers[1], &registers[2], &registers[3]) == 0)
        {
            return {};
        }

        brand.append(reinterpret_cast<const char*>(registers), sizeof(registers));
    }

    brand.resize(brand.find('\0'));

    return brand;
}
#endif

} // namespace

#ifdef _WIN32

namespace
{

template <typename Visitor>
auto forEachRecord(
    LOGICAL_PROCESSOR_RELATIONSHIP relationship, Visitor visit
) -> void
{
    DWORD size = 0;

    GetLogicalProcessorInformationEx(relationship, nullptr, &size);

    std::vector<char> buffer(size);

    if (size == 0 || GetLogicalProcessorInformationEx(
                         relationship,
                         reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()),
                         &size
                     ) == 0)
    {
        return;
    }

    for (DWORD offset = 0; offset < size;)
    {
        const auto* record = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(
            buffer.data() + offset
        );

        visit(*record);

        offset += record->Size;
    }
}

} // namespace

auto physicalCores() -> std::vector<int>
{
    std::vector<int> cores;

    forEachRecord(
        RelationProcessorCore, [&](const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX& record) {
            const auto& group = record.Processor.GroupMask[0];

            for (auto bit = 0; bit < 64; ++bit)
            {
                if ((group.Mask >> bit) & 1U)
                {
                    cores.push_back(group.Group * 64 + bit);

                    break;
                }
            }
        }
    );

    if (cores.empty())
    {
        cores.push_back(0);
    }

    return cores;
}

auto pinCurrentThread(
    int processor
) -> void
{
    GROUP_AFFINITY affinity{};

    affinity.Group = static_cast<WORD>(processor / 64);

    affinity.Mask = static_cast<KAFFINITY>(1) << (processor % 64);

    SetThreadGroupAffinity(GetCurrentThread(), &affinity, nullptr);
}

auto systemInfo() -> SystemInfo
{
    SystemInfo info;

    info.os = "Windows";

    info.cpu = "Unknown CPU";

#if defined(__x86_64__) || defined(_M_X64)
    if (const auto brand = brandString(); !brand.empty())
    {
        info.cpu = withoutTrademarks(brand);
    }
#endif

    info.logicalProcessors = static_cast<int>(std::thread::hardware_concurrency());

    info.physicalCores = static_cast<int>(physicalCores().size());

    forEachRecord(RelationCache, [&](const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX& record) {
        const auto& cache = record.Cache;

        if (cache.Type != CacheData && cache.Type != CacheUnified)
        {
            return;
        }

        auto& bytes = cache.Level == 1   ? info.l1dBytes
                      : cache.Level == 2 ? info.l2Bytes
                                         : info.l3Bytes;

        if (cache.Level <= 3 && bytes == 0)
        {
            bytes = cache.CacheSize;
        }
    });

    return info;
}

#else

namespace
{

auto readLine(
    const std::string& path
) -> std::string
{
    std::ifstream file(path);

    std::string line;

    std::getline(file, line);

    return line;
}

auto parseSize(
    const std::string& text
) -> std::uint64_t
{
    if (text.empty())
    {
        return 0;
    }

    const auto number = static_cast<std::uint64_t>(std::stoull(text));

    switch (text.back())
    {
    case 'K':
        return number * 1024;

    case 'M':
        return number * 1024 * 1024;

    default:
        return number;
    }
}

} // namespace

auto physicalCores() -> std::vector<int>
{
    cpu_set_t allowed;

    CPU_ZERO(&allowed);

    sched_getaffinity(0, sizeof(allowed), &allowed);

    std::set<std::string> seen;

    std::vector<int> cores;

    for (auto cpu = 0; cpu < CPU_SETSIZE; ++cpu)
    {
        if (!CPU_ISSET(cpu, &allowed))
        {
            continue;
        }

        auto siblings = readLine(
            std::format("/sys/devices/system/cpu/cpu{}/topology/thread_siblings_list", cpu)
        );

        if (siblings.empty())
        {
            siblings = std::to_string(cpu);
        }

        if (seen.insert(siblings).second)
        {
            cores.push_back(cpu);
        }
    }

    return cores;
}

auto pinCurrentThread(
    int processor
) -> void
{
    cpu_set_t cores;

    CPU_ZERO(&cores);

    CPU_SET(processor, &cores);

    sched_setaffinity(0, sizeof(cores), &cores);
}

auto systemInfo() -> SystemInfo
{
    SystemInfo info;

    info.os = "Linux";

    info.cpu = "Unknown CPU";

    std::ifstream cpuinfo("/proc/cpuinfo");

    for (std::string line; std::getline(cpuinfo, line);)
    {
        if (line.starts_with("model name"))
        {
            info.cpu = withoutTrademarks(line.substr(line.find(':') + 1));

            break;
        }
    }

    info.logicalProcessors = static_cast<int>(std::thread::hardware_concurrency());

    info.physicalCores = static_cast<int>(physicalCores().size());

    for (auto index = 0; index < 8; ++index)
    {
        const auto folder = std::format("/sys/devices/system/cpu/cpu0/cache/index{}/", index);

        const auto level = readLine(folder + "level");

        const auto type = readLine(folder + "type");

        if (level.empty() || type == "Instruction")
        {
            continue;
        }

        const auto bytes = parseSize(readLine(folder + "size"));

        if (level == "1")
        {
            info.l1dBytes = bytes;
        }
        else if (level == "2")
        {
            info.l2Bytes = bytes;
        }
        else
        {
            info.l3Bytes = bytes;
        }
    }

    return info;
}

#endif

} // namespace Life

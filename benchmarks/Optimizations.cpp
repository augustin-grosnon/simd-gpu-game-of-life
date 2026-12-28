#include "Life/CpuEngine.hpp"
#include "Life/CpuKernel.hpp"
#include "Life/Engine.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"
#include "Measure.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <format>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <print>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace
{

constexpr auto passCount = 5;

constexpr auto runsPerPass = 3;

constexpr auto secondsPerRun = 0.05;

constexpr auto smallestGain = 1.03;

constexpr auto gridSizes = std::to_array({512, 1024, 2048, 4096, 8192, 16384});

using Options = std::variant<Life::CpuOptions, Life::GpuOptions>;

struct Variant
{
    std::string name;

    Options options;
};

struct Study
{
    std::string name;

    std::string engine;

    bool isCumulative = false;

    Options used;

    std::vector<Variant> variants;
};

struct Entry
{
    int size;

    Options options;

    int generations = 1;

    std::vector<double> speeds;
};

struct TunedSize
{
    int size;

    Options options;

    std::vector<double> defaultSpeeds;

    std::vector<double> tunedSpeeds;
};

struct Tuning
{
    std::string engine;

    Options used;

    std::vector<TunedSize> sizes;
};

auto isSupported(
    const Options& options
) -> bool
{
    if (const auto* cpu = std::get_if<Life::CpuOptions>(&options))
    {
        return Life::isSupported(cpu->kernel);
    }

    return Life::GpuEngine::isSupported(std::get<Life::GpuOptions>(options));
}

auto wholePasses(
    int generations, const Options& options
) -> int
{
    const auto perPass = std::visit(
        [](const auto& engineOptions) -> int { return engineOptions.generationsPerPass; }, options
    );

    return (generations + perPass - 1) / perPass * perPass;
}

auto createEngine(
    const Life::Grid& grid, const Options& options
) -> std::unique_ptr<Life::Engine>
{
    if (const auto* cpu = std::get_if<Life::CpuOptions>(&options))
    {
        return std::make_unique<Life::CpuEngine>(grid, *cpu);
    }

    return std::make_unique<Life::GpuEngine>(grid, std::get<Life::GpuOptions>(options));
}

template <typename EngineOptions, typename Value>
auto sweep(
    const EngineOptions& used, Value EngineOptions::* option, const std::vector<Value>& values
) -> std::vector<Variant>
{
    std::vector<Variant> variants;

    for (const auto value : values)
    {
        auto options = used;

        options.*option = value;

        variants.push_back({.name = std::to_string(value), .options = options});
    }

    return variants;
}

auto cpuSteps(
    const Life::CpuOptions& used
) -> std::vector<Variant>
{
    using enum Life::CpuKernel;

    Life::CpuOptions options{.generationsPerPass = 1};

    std::vector<Variant> variants;

    for (const auto& [name, kernel] :
         {std::pair{"1 byte per cell, if/else", BytesBranching},
          std::pair{"No if/else", Bytes},
          std::pair{"1 bit per cell, bitwise counting", Bits64},
          std::pair{"AVX2", BitsAvx2},
          std::pair{"AVX-512", BitsAvx512Basic},
          std::pair{"Single-instruction shifts", BitsAvx512FunnelShift},
          std::pair{"Ternary logic", BitsAvx512}})
    {
        if (Life::isSupported(kernel))
        {
            options.kernel = kernel;

            variants.push_back({.name = name, .options = options});
        }
    }

    options.threadCount = used.threadCount;

    options.sizesBandsBySpeed = used.sizesBandsBySpeed;

    variants.push_back({.name = std::format("{} threads", used.threadCount), .options = options});

    variants.push_back(
        {.name = std::format("{} generations per pass", used.generationsPerPass), .options = used}
    );

    return variants;
}

auto cpuStudies() -> std::vector<Study>
{
    using enum Life::CpuKernel;

    const auto used = Life::allCoreOptions(Life::fastestKernel());

    const auto withKernel = [&](Life::CpuKernel kernel) -> Life::CpuOptions {
        auto options = used;

        options.kernel = kernel;

        return options;
    };

    auto bytesKernel = Bytes;

    if (used.kernel == BitsAvx512)
    {
        bytesKernel = BytesAvx512;
    }
    else if (used.kernel == BitsAvx2)
    {
        bytesKernel = BytesAvx2;
    }

    auto unpinned = used;

    unpinned.isPinned = false;

    auto equalBands = used;

    equalBands.sizesBandsBySpeed = false;

    const auto performanceCores = static_cast<int>(
        std::ranges::count(Life::physicalCores(), false, &Life::Core::isEfficiency)
    );

    std::set<int> threadCounts{performanceCores, used.threadCount};

    for (auto count = 1; count < used.threadCount; count *= 2)
    {
        threadCounts.insert(count);
    }

    const auto study = [&](std::string name, std::vector<Variant> variants) -> Study {
        return {
            .name = std::move(name),
            .engine = "CPU",
            .used = used,
            .variants = std::move(variants),
        };
    };

    auto steps = study("Steps", cpuSteps(used));

    steps.isCumulative = true;

    return {
        steps,
        study(
            "Cell storage",
            {{.name = "1 byte", .options = withKernel(bytesKernel)},
             {.name = "1 bit", .options = used}}
        ),
        study(
            "Instructions",
            {{.name = "64-bit", .options = withKernel(Bits64)},
             {.name = "AVX2", .options = withKernel(BitsAvx2)},
             {.name = "AVX-512", .options = withKernel(BitsAvx512)}}
        ),
        study(
            "Single-instruction shifts",
            {{.name = "Off", .options = withKernel(BitsAvx512TernaryLogic)},
             {.name = "On", .options = withKernel(BitsAvx512)}}
        ),
        study(
            "Ternary logic",
            {{.name = "Off", .options = withKernel(BitsAvx512FunnelShift)},
             {.name = "On", .options = withKernel(BitsAvx512)}}
        ),
        study(
            "Threads",
            sweep(used, &Life::CpuOptions::threadCount, {threadCounts.begin(), threadCounts.end()})
        ),
        study(
            "Rows per core",
            {{.name = "Equal", .options = equalBands}, {.name = "By core speed", .options = used}}
        ),
        study(
            "Pinned threads",
            {{.name = "Off", .options = unpinned}, {.name = "On", .options = used}}
        ),
        study(
            "Generations per pass",
            sweep(used, &Life::CpuOptions::generationsPerPass, {1, 2, 4, 8, 16, 32, 64})
        ),
        study("Rows per tile", sweep(used, &Life::CpuOptions::rowsPerTile, {4, 16, 64, 256, 1024})),
    };
}

auto fastestDevice() -> std::optional<int>
{
    const auto grid = Life::Grid::random(gridSizes.back(), gridSizes.back(), 1);

    std::optional<int> fastest;

    auto fastestSpeed = 0.0;

    for (auto device = 0; std::cmp_less(device, Life::GpuEngine::deviceNames().size()); ++device)
    {
        const Life::GpuOptions options{.device = device};

        if (!Life::GpuEngine::isSupported(options))
        {
            continue;
        }

        const auto engine = createEngine(grid, options);

        const auto generations = Benchmark::generationsPerRun(*engine, secondsPerRun);

        const auto speed = Benchmark::measureSpeed(*engine, generations);

        if (speed > fastestSpeed)
        {
            fastest = device;

            fastestSpeed = speed;
        }
    }

    return fastest;
}

auto gpuStudies(
    int device
) -> std::vector<Study>
{
    const Life::GpuOptions used{.device = device};

    const auto rowsPerGroup = used.itemsPerGroup * used.rowsPerItem;

    std::vector<Variant> groupVariants;

    for (const auto rowsPerItem : {2, 4, 8, 16})
    {
        auto options = used;

        options.rowsPerItem = rowsPerItem;

        groupVariants.push_back(
            {.name = std::to_string(used.itemsPerGroup * rowsPerItem), .options = options}
        );
    }

    std::vector<Variant> itemVariants;

    for (const auto rowsPerItem : {2, 4, 8, 16, 32})
    {
        auto options = used;

        options.rowsPerItem = rowsPerItem;

        options.itemsPerGroup = rowsPerGroup / rowsPerItem;

        itemVariants.push_back({.name = std::to_string(rowsPerItem), .options = options});
    }

    const auto study = [&](std::string name, std::vector<Variant> variants) -> Study {
        return {
            .name = std::move(name),
            .engine = "GPU",
            .used = used,
            .variants = std::move(variants),
        };
    };

    return {
        study(
            "Generations per pass",
            sweep(used, &Life::GpuOptions::generationsPerPass, {1, 2, 4, 8, 16, 32})
        ),
        study("Rows per work-group", std::move(groupVariants)),
        study("Rows per work-item", std::move(itemVariants)),
    };
}

auto supportedStudies(
    std::optional<int> device
) -> std::vector<Study>
{
    auto studies = cpuStudies();

    if (device)
    {
        std::ranges::move(gpuStudies(*device), std::back_inserter(studies));
    }

    for (auto& study : studies)
    {
        std::erase_if(study.variants, [](const Variant& variant) -> bool {
            return !isSupported(variant.options);
        });

        const auto repeated =
            std::ranges::unique(study.variants, std::ranges::equal_to{}, &Variant::options);

        study.variants.erase(repeated.begin(), repeated.end());
    }

    std::erase_if(studies, [](const Study& study) -> bool { return study.variants.size() < 2; });

    return studies;
}

auto findEntry(
    std::vector<Entry>& entries, int size, const Options& options
) -> std::vector<Entry>::iterator
{
    return std::ranges::find_if(entries, [&](const Entry& entry) -> bool {
        return entry.size == size && entry.options == options;
    });
}

auto entriesOf(
    const std::vector<Study>& studies
) -> std::vector<Entry>
{
    std::vector<Entry> entries;

    for (const auto size : gridSizes)
    {
        for (const auto& study : studies)
        {
            for (const auto& variant : study.variants)
            {
                if (findEntry(entries, size, variant.options) == entries.end())
                {
                    entries.push_back({.size = size, .options = variant.options, .speeds = {}});
                }
            }
        }
    }

    return entries;
}

auto measure(
    std::vector<Entry>& entries
) -> void
{
    std::map<int, Life::Grid> grids;

    for (const auto& entry : entries)
    {
        if (!grids.contains(entry.size))
        {
            grids.emplace(entry.size, Life::Grid::random(entry.size, entry.size, 1));
        }
    }

    const auto create = [&](const Entry& entry) -> std::unique_ptr<Life::Engine> {
        return createEngine(grids.at(entry.size), entry.options);
    };

    std::vector<std::reference_wrapper<Entry>> order(entries.begin(), entries.end());

    std::cerr << "Preparing " << entries.size() << " variants\n";

    for (auto& entry : entries)
    {
        entry.generations =
            wholePasses(Benchmark::generationsPerRun(*create(entry), secondsPerRun), entry.options);
    }

    std::mt19937 random(std::random_device{}());

    for (auto pass = 1; pass <= passCount; ++pass)
    {
        std::cerr << "Pass " << pass << " of " << passCount << '\n';

        std::ranges::shuffle(order, random);

        for (Entry& entry : order)
        {
            const auto engine = create(entry);

            engine->advance(entry.generations / 8);

            const auto runs = entry.generations > 1 ? runsPerPass : 1;

            for (auto run = 0; run < runs; ++run)
            {
                entry.speeds.push_back(Benchmark::measureSpeed(*engine, entry.generations));
            }
        }
    }
}

auto median(
    std::vector<double> speeds
) -> double
{
    std::ranges::sort(speeds);

    return speeds.at(speeds.size() / 2);
}

template <typename EngineOptions, typename... Settings>
auto fastestWith(
    std::vector<Entry>& entries, int size, const EngineOptions& used, Settings... settings
) -> EngineOptions
{
    auto fastest = used;

    auto fastestSpeed = smallestGain * median(findEntry(entries, size, used)->speeds);

    for (const auto& entry : entries)
    {
        const auto* options = std::get_if<EngineOptions>(&entry.options);

        if (entry.size != size || options == nullptr)
        {
            continue;
        }

        auto others = *options;

        ((others.*settings = used.*settings), ...);

        const auto speed = median(entry.speeds);

        if (others == used && speed > fastestSpeed)
        {
            fastest = *options;

            fastestSpeed = speed;
        }
    }

    return fastest;
}

auto combineFastest(
    std::vector<Entry>& entries, int size, const Life::CpuOptions& used
) -> Life::CpuOptions
{
    auto options = used;

    for (const auto setting :
         {&Life::CpuOptions::threadCount,
          &Life::CpuOptions::generationsPerPass,
          &Life::CpuOptions::rowsPerTile})
    {
        options.*setting = fastestWith(entries, size, used, setting).*setting;
    }

    return options;
}

auto combineFastest(
    std::vector<Entry>& entries, int size, const Life::GpuOptions& used
) -> Life::GpuOptions
{
    auto options = fastestWith(
        entries, size, used, &Life::GpuOptions::itemsPerGroup, &Life::GpuOptions::rowsPerItem
    );

    options.generationsPerPass =
        fastestWith(entries, size, used, &Life::GpuOptions::generationsPerPass).generationsPerPass;

    return Life::GpuEngine::isSupported(options) ? options : used;
}

auto tune(
    std::vector<Entry>& entries, std::optional<int> device
) -> std::vector<Tuning>
{
    std::vector<Tuning> tunings{
        {.engine = "CPU", .used = Life::allCoreOptions(Life::fastestKernel()), .sizes = {}}};

    if (device)
    {
        tunings.push_back(
            {.engine = "GPU", .used = Life::GpuOptions{.device = *device}, .sizes = {}}
        );
    }

    // * the choices are measured again, as the fastest of many runs is partly luck.
    std::vector<Entry> choices;

    for (auto& tuning : tunings)
    {
        for (const auto size : gridSizes)
        {
            const auto options = std::visit(
                [&](const auto& used) -> Options { return combineFastest(entries, size, used); },
                tuning.used
            );

            const auto& speeds = findEntry(entries, size, tuning.used)->speeds;

            tuning.sizes.push_back(
                {.size = size, .options = options, .defaultSpeeds = speeds, .tunedSpeeds = speeds}
            );

            if (options != tuning.used)
            {
                choices.push_back({.size = size, .options = tuning.used, .speeds = {}});

                choices.push_back({.size = size, .options = options, .speeds = {}});
            }
        }
    }

    measure(choices);

    for (auto& tuning : tunings)
    {
        for (auto& [size, options, defaultSpeeds, tunedSpeeds] : tuning.sizes)
        {
            if (options == tuning.used)
            {
                continue;
            }

            defaultSpeeds = findEntry(choices, size, tuning.used)->speeds;

            tunedSpeeds = findEntry(choices, size, options)->speeds;

            if (median(tunedSpeeds) < smallestGain * median(defaultSpeeds))
            {
                options = tuning.used;

                tunedSpeeds = defaultSpeeds;
            }
        }
    }

    return tunings;
}

auto formatSettings(
    const Options& options
) -> std::string
{
    if (const auto* cpu = std::get_if<Life::CpuOptions>(&options))
    {
        return std::format(
            R"({{"threadCount": {}, "generationsPerPass": {}, "rowsPerTile": {}}})",
            cpu->threadCount,
            cpu->generationsPerPass,
            cpu->rowsPerTile
        );
    }

    const auto& gpu = std::get<Life::GpuOptions>(options);

    return std::format(
        R"({{"generationsPerPass": {}, "itemsPerGroup": {}, "rowsPerItem": {}}})",
        gpu.generationsPerPass,
        gpu.itemsPerGroup,
        gpu.rowsPerItem
    );
}

auto printTuning(
    const Tuning& tuning
) -> void
{
    std::println(
        R"(    {{"engine": "{}", "defaults": {}, "sizes": [)",
        tuning.engine,
        formatSettings(tuning.used)
    );

    for (auto position = std::size_t{}; position < tuning.sizes.size(); ++position)
    {
        const auto& [size, options, defaultSpeeds, tunedSpeeds] = tuning.sizes.at(position);

        std::println(
            R"(      {{"width": {}, "height": {}, "settings": {}, "default": {{{}}}, "tuned": {{{}}}}}{})",
            size,
            size,
            formatSettings(options),
            Benchmark::formatSpeeds(defaultSpeeds),
            Benchmark::formatSpeeds(tunedSpeeds),
            position + 1 < tuning.sizes.size() ? "," : ""
        );
    }

    std::print("    ]}}");
}

auto printStudy(
    const Study& study, std::vector<Entry>& entries
) -> void
{
    std::println(
        R"(    {{"name": "{}", "engine": "{}", "isCumulative": {}, "variants": [)",
        Benchmark::escaped(study.name),
        study.engine,
        study.isCumulative
    );

    for (auto position = std::size_t{}; position < study.variants.size(); ++position)
    {
        const auto& variant = study.variants.at(position);

        std::string speeds;

        for (const auto size : gridSizes)
        {
            speeds += std::format(
                R"({}{{"width": {}, "height": {}, {}}})",
                speeds.empty() ? "" : ", ",
                size,
                size,
                Benchmark::formatSpeeds(findEntry(entries, size, variant.options)->speeds)
            );
        }

        std::println(
            R"(      {{"name": "{}", "isUsed": {}, "speeds": [{}]}}{})",
            Benchmark::escaped(variant.name),
            variant.options == study.used,
            speeds,
            position + 1 < study.variants.size() ? "," : ""
        );
    }

    std::print("    ]}}");
}

auto run() -> void
{
    const auto device = fastestDevice();

    const auto studies = supportedStudies(device);

    auto entries = entriesOf(studies);

    measure(entries);

    const auto tunings = tune(entries, device);

    std::println("{{");

    Benchmark::printSystem(passCount * runsPerPass, secondsPerRun);

    if (device)
    {
        const auto names = Life::GpuEngine::deviceNames();

        std::println(
            R"(  "gpu": "{}",)", Benchmark::escaped(names.at(static_cast<std::size_t>(*device)))
        );
    }

    std::println(R"(  "compiler": "{}",)", Benchmark::escaped(__VERSION__));
    std::println(R"(  "studies": [)");

    for (auto position = std::size_t{}; position < studies.size(); ++position)
    {
        printStudy(studies.at(position), entries);

        std::println("{}", position + 1 < studies.size() ? "," : "");
    }

    std::println("  ],");
    std::println(R"(  "tuning": [)");

    for (auto position = std::size_t{}; position < tunings.size(); ++position)
    {
        printTuning(tunings.at(position));

        std::println("{}", position + 1 < tunings.size() ? "," : "");
    }

    std::println("  ]");
    std::println("}}");
}

} // namespace

auto main() -> int
{
    try
    {
        run();
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';

        return 1;
    }

    return 0;
}

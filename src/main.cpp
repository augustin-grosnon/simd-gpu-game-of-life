#include "Game.hpp"
#include "Error.hpp"
#include "Logger.hpp"
#include "Parameters.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <iostream>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>


using gol::game::Game;
using gol::core::Error;
using gol::core::Logger;
using gol::core::MIN_SPECIES;
using gol::core::MAX_SPECIES;

static const std::string WIN_TITLE = "Multi-species Game of Life";

static auto isNumber(const std::string &s) -> bool
{
    if (s.empty())
    {
        return false;
    }

    return std::ranges::all_of(s,
        [](char c) -> int
        {
            return std::isdigit(c);
        }
    );
}

static auto randomSpecies() -> int
{
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    return MIN_SPECIES + (std::rand() % (MAX_SPECIES - MIN_SPECIES + 1));
}

static auto parseArguments(int argc, char *argv[]) -> std::pair<int, std::optional<std::string>>
{
    int numSpecies = 0;
    std::optional<std::string> filename = std::nullopt;

    if (argc == 1) {
        numSpecies = randomSpecies();
    } else if (argc == 2) {
        std::string arg1 = argv[1];
        if (isNumber(arg1)) {
            numSpecies = std::stoi(arg1);
            if (numSpecies < MIN_SPECIES || numSpecies > MAX_SPECIES)
            {
                throw Error(Error::Code::InvalidParameter);
            }
        } else {
            filename = arg1;
            numSpecies = randomSpecies();
        }
    } else if (argc == 3) {
        std::string arg1 = argv[1];
        std::string arg2 = argv[2];

        if (!isNumber(arg1))
        {
            throw Error(Error::Code::InvalidParameter);
        }

        numSpecies = std::stoi(arg1);
        if (numSpecies < MIN_SPECIES || numSpecies > MAX_SPECIES)
        {
            throw Error(Error::Code::InvalidParameter);
        }

        filename = arg2;
    } else {
        throw Error(Error::Code::InvalidParameter);
    }

    return { numSpecies, filename };
}

static void printHelp(const std::string &programName)
{
    std::vector<std::string> helpText = {
        "Usage:  " + programName + " <num_species> <pattern_file>",
        "",
        "Arguments:",
        "  <num_species>   Number of species (" + std::to_string(MIN_SPECIES) + " to " + std::to_string(MAX_SPECIES) + "), or random if omitted",
        "  <pattern_file>  Optional RLE file specifying the initial pattern",
        "",
        "Options:",
        "  -h, --help      Show this help message and exit"
    };
    for (const auto& line : helpText)
    {
        std::cout << line << '\n';
    }
}

static auto handleArguments(int argc, char *argv[]) -> std::pair<int, std::optional<std::string>>
{
    if (argc == 2 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help")) {
        std::string programName = argv[0];
        printHelp(programName);
        exit(0);
    }
    return parseArguments(argc, argv);
}

auto main(int argc, char *argv[]) -> int
{
    Logger::init();

    Game game;
    int numSpecies = 0;
    std::optional<std::string> patternFile;

    try {
        std::tie(numSpecies, patternFile) = handleArguments(argc, argv);

        game.init(WIN_TITLE, numSpecies, patternFile);

        Logger::info() << "Starting simulation with " << numSpecies << " species"
                        << (patternFile ? ", pattern: '" + *patternFile + "'" : "") << ".\n";
    } catch (const Error &e) {
        std::cerr << e.what() << '\n';
        printHelp(argv[0]);
        return e.getCodeValue();
    }

    try {
        game.run();
    } catch (const Error &e) {
        std::cerr << e.what() << '\n';
        return e.getCodeValue();
    } catch (const std::exception &e) {
        std::cerr << "Unhandled exception: " << e.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "Unknown error occurred.\n";
        return 1;
    }

    return 0;
}

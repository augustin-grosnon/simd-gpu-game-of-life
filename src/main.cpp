#include "Error.hpp"
#include "Game.hpp"
#include "Logger.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <string>
#include <vector>


using gol::game::Game;
using gol::core::Error;
using gol::core::Logger;

static const std::string WIN_TITLE = "Game of Life";

static auto parseArguments(int argc, char *argv[]) -> std::optional<std::string>
{
    std::optional<std::string> filename = std::nullopt;

    if (argc == 2)
    {
        filename = argv[1];;
    }
    else if (argc > 2)
    {
        throw Error(Error::Code::InvalidParameter);
    }

    return filename;
}

static void printHelp(const std::string &programName)
{
    std::vector<std::string> helpText = {
        "Usage:  " + programName + " <pattern_file>",
        "",
        "Arguments:",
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

static auto handleArguments(int argc, char *argv[]) -> std::optional<std::string>
{
    if (argc == 2 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help"))
    {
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
    std::optional<std::string> patternFile;

    try {
        patternFile = handleArguments(argc, argv);

        game.init(WIN_TITLE, patternFile);

        Logger::info() << "Starting simulation"
                        << (patternFile ? " with pattern: '" + *patternFile + "'" : ".") << ".\n";
    }
    catch (const Error &e)
    {
        std::cerr << e.what() << '\n';
        printHelp(argv[0]);
        return e.getCodeValue();
    }

    try
    {
        game.run();
    }
    catch (const Error &e)
    {
        std::cerr << e.what() << '\n';
        return e.getCodeValue();
    }
    catch (const std::exception &e)
    {
        std::cerr << "Unhandled exception: " << e.what() << '\n';
        return 1;
    }
    catch (...)
    {
        std::cerr << "Unknown error occurred.\n";
        return 1;
    }

    return 0;
}

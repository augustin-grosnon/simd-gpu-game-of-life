#include "Life/Grid.hpp"
#include "Life/Pattern.hpp"
#include "Viewer.hpp"

#include <cstddef>
#include <exception>
#include <iostream>
#include <random>
#include <span>

namespace
{

auto createGrid(
    std::span<char*> arguments
) -> Life::Grid
{
    constexpr auto width = 1024;

    constexpr auto height = 768;

    if (arguments.empty())
    {
        return Life::Grid::random(width, height, std::random_device{}());
    }

    Life::Grid grid(width, height);

    Life::placeAtCenter(Life::loadRle(arguments.front()), grid);

    return grid;
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        Life::Viewer(createGrid(std::span(argv, static_cast<std::size_t>(argc)).subspan(1))).run();
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';

        return 1;
    }

    return 0;
}

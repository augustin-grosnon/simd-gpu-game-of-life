#ifndef LIFE_ENGINE_HPP
#define LIFE_ENGINE_HPP

#include "Life/Grid.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Life
{

class Engine
{
public:

    Engine() = default;

    Engine(const Engine&) = delete;

    Engine(Engine&&) = delete;

    auto operator=(const Engine&) -> Engine& = delete;

    auto operator=(Engine&&) -> Engine& = delete;

    virtual ~Engine() = default;

    virtual auto load(const Grid& grid) -> void = 0;

    virtual auto advance(int generations) -> void = 0;

    [[nodiscard]]
    virtual auto grid() -> const Grid& = 0;
};

struct Profile;

struct EngineOption
{
    std::string name;

    std::function<std::unique_ptr<Engine>(const Grid&)> create;
};

[[nodiscard]]
auto availableEngines() -> std::vector<EngineOption>;

[[nodiscard]]
auto availableEngines(const Profile& profile) -> std::vector<EngineOption>;

} // namespace Life

#endif // LIFE_ENGINE_HPP

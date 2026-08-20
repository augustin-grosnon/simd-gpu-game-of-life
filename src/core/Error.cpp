#include "Error.hpp"
#include <stdexcept>
#include <string>

using gol::core::Error;

Error::Error(Code code)
    : std::runtime_error(getMessage(code)), errorCode(code) {}

auto Error::getCode() const -> Error::Code { return errorCode; }

auto Error::getCodeValue() const -> int { return static_cast<int>(errorCode); }

auto Error::getMessage(Code code) -> std::string
{
    switch (code)
    {
        case Code::InvalidParameter:
            return "Error: Number of species must be between 5 and 10";
        case Code::GLInit:
            return "Error: OpenGL Initialization Failed";
        case Code::RendererInit:
            return "Error: Renderer Initialization Failed";
        case Code::SimInit:
            return "Error: Simulation Initialization Failed";
        case Code::GameNotInitialized:
            return "Error: Game Not Initialized";
        case Code::SimulationStepInFlight:
            return "Error: Simulation step already in flight";
        default:
            return "Error: Unknown Error";
    }
}

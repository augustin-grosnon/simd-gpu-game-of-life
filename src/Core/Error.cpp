#include "Error.hpp"

using gol::core::Error;

Error::Error(Code code)
    : std::runtime_error(getMessage(code)), errorCode(code) {}

Error::Code Error::getCode() const { return errorCode; }

int Error::getCodeValue() const { return static_cast<int>(errorCode); }

std::string Error::getMessage(Code code)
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

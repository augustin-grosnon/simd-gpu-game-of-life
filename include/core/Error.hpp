#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace gol::core
{
    class Error : public std::runtime_error
    {
        public:
            enum class Code : std::uint8_t
            {
                InvalidParameter = 1,
                GLInit = 2,
                RendererInit = 3,
                SimInit = 4,
                GameNotInitialized = 5,
                SimulationStepInFlight = 6
            };

            explicit Error(Code code);

            [[nodiscard]]
            auto getCode() const -> Code;
            [[nodiscard]]
            auto getCodeValue() const -> int;

        private:
            Code errorCode;

            static auto getMessage(Code code) -> std::string;
    };
}

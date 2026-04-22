#pragma once

#include <string>
#include <iostream>
#include <stdexcept>

namespace gol::core
{
    class Error : public std::runtime_error
    {
        public:
            enum class Code
            {
                InvalidParameter = 1,
                GLInit = 2,
                RendererInit = 3,
                SimInit = 4,
                GameNotInitialized = 5,
                SimulationStepInFlight = 6
            };

            explicit Error(Code code);

            Code getCode() const;
            int getCodeValue() const;

        private:
            Code errorCode;

            static std::string getMessage(Code code);
    };
}

#pragma once

namespace gol::game
{
    struct Flag
    {
        bool state = false;

        auto consume() -> bool
        {
            bool previousState = state;
            state = false;
            return previousState;
        }

        void set()
        {
            state = true;
        }

        void unset()
        {
            state = false;
        }

        auto toggle() -> bool
        {
            state = !state;
            return state;
        }

        operator bool() const
        {
            return state;
        }
    };
}

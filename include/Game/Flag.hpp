#pragma once

namespace gol::game
{
    struct Flag
    {
        bool state = false;

        bool consume()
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

        bool toggle()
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

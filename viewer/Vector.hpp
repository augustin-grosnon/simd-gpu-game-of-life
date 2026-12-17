#ifndef VECTOR_HPP
#define VECTOR_HPP

namespace Life
{

struct Vector
{
    float x = 0.0F;

    float y = 0.0F;

    auto operator+(
        Vector other
    ) const -> Vector
    {
        return {.x = x + other.x, .y = y + other.y};
    }

    auto operator-(
        Vector other
    ) const -> Vector
    {
        return {.x = x - other.x, .y = y - other.y};
    }

    auto operator/(
        float divisor
    ) const -> Vector
    {
        return {.x = x / divisor, .y = y / divisor};
    }
};

} // namespace Life

#endif // VECTOR_HPP

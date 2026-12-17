typedef struct
{
    ulong ones;
    ulong twos;
} Sum;

static Sum add(ulong first, ulong second, ulong third)
{
    const ulong half_sum = first ^ second;

    return (Sum){half_sum ^ third, (first & second) | (half_sum & third)};
}

static ulong left(const __global ulong* position)
{
    return (position[0] << 1) | (position[-1] >> 63);
}

static ulong right(const __global ulong* position)
{
    return (position[0] >> 1) | (position[1] << 63);
}

static Sum sum_row(const __global ulong* middle)
{
    return add(left(middle), middle[0], right(middle));
}

__kernel void step(const __global ulong* restrict current, __global ulong* restrict next)
{
    const size_t position = (get_global_id(1) * STRIDE) + get_global_id(0);

    const __global ulong* block = current + position;

    const Sum above = sum_row(block - STRIDE);
    const Sum below = sum_row(block + STRIDE);
    const Sum sides = {left(block) ^ right(block), left(block) & right(block)};
    const Sum total = add(above.ones, sides.ones, below.ones);

    const ulong two_or_three = (above.twos ^ below.twos ^ sides.twos ^ total.twos) &
                               ~(above.twos & below.twos) & ~(sides.twos & total.twos);

    next[position] = two_or_three & (total.ones | block[0]);
}

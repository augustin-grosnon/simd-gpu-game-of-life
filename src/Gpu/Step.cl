typedef uint4 Row;

typedef struct
{
    Row ones;
    Row twos;
} Sum;

static Sum add(Row first, Row second, Row third)
{
    const Row half_sum = first ^ second;

    return (Sum){half_sum ^ third, (first & second) | (half_sum & third)};
}

static Sum sum_sides(Row row)
{
    const Row left = (row << 1) | ((Row)(0, row.s012) >> 31);
    const Row right = (row >> 1) | ((Row)(row.s123, 0) << 31);

    return (Sum){left ^ right, left & right};
}

static Sum add_middle(Sum sides, Row middle)
{
    return (Sum){sides.ones ^ middle, sides.twos | (sides.ones & middle)};
}

static Row next_row(Sum above, Row middle, Sum sides, Sum below)
{
    const Sum total = add(above.ones, sides.ones, below.ones);

    const Row two_or_three = (above.twos ^ below.twos ^ sides.twos ^ total.twos) &
                             ~(above.twos & below.twos) & ~(sides.twos & total.twos);

    return two_or_three & (total.ones | middle);
}

static size_t block_position(int column, int y)
{
    return ((size_t)(y + 1) * STRIDE) + PADDING + column;
}

__kernel __attribute__((reqd_work_group_size(ITEMS, 1, 1))) void
step(const __global uint* restrict current, __global uint* restrict next, int generations)
{
    const int item = get_local_id(0);
    const int column = get_global_id(1);
    const int kept_rows = (ITEMS * ROWS) - (2 * GENERATIONS);
    const int group_row = item * ROWS;
    const int first = ((int)get_group_id(0) * kept_rows) - GENERATIONS + group_row;

    const Row inside = (Row)(column > 0 ? ~0u : 0, ~0u, ~0u, column < COLUMNS - 1 ? ~0u : 0);

    Row rows[ROWS];

    __attribute__((opencl_unroll_hint(ROWS)))
    for (int i = 0; i < ROWS; ++i)
    {
        const int y = first + i;

        rows[i] = 0;

        if (y >= 0 && y < HEIGHT)
        {
            rows[i] =
                vload4(0, current + (2 * block_position(column, y)) - 1) & inside;
        }
    }

    __local Row first_rows[ITEMS + 2];
    __local Row last_rows[ITEMS + 2];

    if (item == 0)
    {
        last_rows[0] = 0;
        first_rows[ITEMS + 1] = 0;
    }

    for (int generation = 0; generation < generations; ++generation)
    {
        first_rows[item + 1] = rows[0];
        last_rows[item + 1] = rows[ROWS - 1];

        barrier(CLK_LOCAL_MEM_FENCE);

        const Row row_above = last_rows[item];
        const Row row_below = first_rows[item + 2];

        barrier(CLK_LOCAL_MEM_FENCE);

        Sum above = add_middle(sum_sides(row_above), row_above);
        Sum sides = sum_sides(rows[0]);

        __attribute__((opencl_unroll_hint(ROWS)))
        for (int i = 0; i < ROWS; ++i)
        {
            const int y = first + i;

            const Row middle = rows[i];
            const Row below = i < ROWS - 1 ? rows[i + 1] : row_below;

            const Sum sides_below = sum_sides(below);

            const Row result = next_row(above, middle, sides, add_middle(sides_below, below));

            // A mask is 11% faster than a condition here.
            rows[i] = result & inside & (Row)((uint)y < (uint)HEIGHT ? ~0u : 0);

            above = add_middle(sides, middle);
            sides = sides_below;
        }
    }

    __attribute__((opencl_unroll_hint(ROWS)))
    for (int i = 0; i < ROWS; ++i)
    {
        const int y = first + i;

        const int is_kept =
            group_row + i >= GENERATIONS && group_row + i < GENERATIONS + kept_rows;

        if (is_kept && y < HEIGHT)
        {
            vstore2(rows[i].s12, block_position(column, y), next);
        }
    }
}

#pragma OPENCL EXTENSION cl_khr_int64_base_atomics : enable

#ifndef GRID_BLOCKS_PER_ROW
#define GRID_BLOCKS_PER_ROW 16
#endif
#ifndef GRID_HEIGHT
#define GRID_HEIGHT 768
#endif
#ifndef SPECIES_STRIDE
#define SPECIES_STRIDE (GRID_BLOCKS_PER_ROW * GRID_HEIGHT)
#endif
#ifndef HORIZONTAL_PADDING
#define HORIZONTAL_PADDING 0
#endif
#ifndef VERTICAL_PADDING
#define VERTICAL_PADDING 0
#endif
#ifndef GRID_SIZE
#define GRID_SIZE 0
#endif

inline ulong lane_shl1(ulong v, ulong leftNeighbor)
{
    return (v << 1) | (leftNeighbor >> 63);
}
inline ulong lane_shr1(ulong v, ulong rightNeighbor)
{
    return (v >> 1) | (rightNeighbor << 63);
}

inline void addMask(ulong m, __private ulong *c1, __private ulong *c2, __private ulong *c4)
{
    ulong carry  = (*c1) & m;
    *c1 = (*c1) ^ m;
    ulong carry2 = (*c2) & carry;
    *c2 = (*c2) ^ carry;
    *c4 = (*c4) | carry2;
    *c2 = (*c2) | carry;
}

inline __global const ulong *get_const_grid_row_ptr(__global const ulong *species_curr_all, const uint species_index, const uint y, const uint bx)
{
    const ulong base = (ulong)species_index * (ulong)SPECIES_STRIDE;
    const ulong idx = (ulong)(y + VERTICAL_PADDING) * (ulong)GRID_BLOCKS_PER_ROW + (ulong)(bx + HORIZONTAL_PADDING);
    return species_curr_all + base + idx;
}

inline __global ulong *get_grid_row_ptr(__global ulong *species_curr_all, const uint species_index, const uint y, const uint bx)
{
    const ulong base = (ulong)species_index * (ulong)SPECIES_STRIDE;
    const ulong idx = (ulong)(y + VERTICAL_PADDING) * (ulong)GRID_BLOCKS_PER_ROW + (ulong)(bx + HORIZONTAL_PADDING);
    return species_curr_all + base + idx;
}

__kernel void species_update(
    __global ulong *grids,
    const uint      currentBufferIndex
)
{
    const uint bx = get_global_id(0);
    const uint y = get_global_id(1);
    const uint species_index = get_global_id(2);

    __global const ulong *species_curr_all = grids + GRID_SIZE * currentBufferIndex;
    __global ulong *species_next_all = grids + GRID_SIZE * (1 - currentBufferIndex);

    __global const ulong *here_ptr  = get_const_grid_row_ptr(species_curr_all, species_index, y    , bx);
    __global const ulong *above_ptr = get_const_grid_row_ptr(species_curr_all, species_index, y - 1, bx);
    __global const ulong *below_ptr = get_const_grid_row_ptr(species_curr_all, species_index, y + 1, bx);

    ulong here  = *here_ptr;
    ulong above = *above_ptr;
    ulong below = *below_ptr;

    ulong c1 = 0UL;
    ulong c2 = 0UL;
    ulong c4 = 0UL;

    addMask(lane_shl1(here, *(here_ptr - 1)),  &c1, &c2, &c4);
    addMask(lane_shr1(here, *(here_ptr + 1)),  &c1, &c2, &c4);

    addMask(above, &c1, &c2, &c4);
    addMask(lane_shl1(above, *(above_ptr - 1)), &c1, &c2, &c4);
    addMask(lane_shr1(above, *(above_ptr + 1)), &c1, &c2, &c4);

    addMask(below, &c1, &c2, &c4);
    addMask(lane_shl1(below, *(below_ptr - 1)), &c1, &c2, &c4);
    addMask(lane_shr1(below, *(below_ptr + 1)), &c1, &c2, &c4);

    const ulong all_ones = ~0UL;
    const ulong is3 = (c1 & c2) & (~c4 & all_ones);
    const ulong is2 = ((~c1 & c2) & (~c4 & all_ones));

    *get_grid_row_ptr(species_next_all, species_index, y, bx) = (here & (is2 | is3)) | ((~here) & is3);
}

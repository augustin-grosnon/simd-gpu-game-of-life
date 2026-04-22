#pragma OPENCL EXTENSION cl_khr_int64_base_atomics : enable

#ifndef NUM_SPECIES
#define NUM_SPECIES 10
#endif
#ifndef GRID_SIZE
#define GRID_SIZE 0
#endif

inline uint xorshift32(uint state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

inline __global const ulong *get_const_grid_row_ptr(__global const ulong *species_curr_all, const uint species_index, const uint y, const uint bx);
inline __global ulong *get_grid_row_ptr(__global ulong *species_curr_all, const uint species_index, const uint y, const uint bx);

inline ulong get_block(const __global ulong *const species_curr_all, const uint species_index, const uint y, const uint bx)
{
    return *(get_const_grid_row_ptr(species_curr_all, species_index, y, bx));
}

__kernel void resolve_conflict(
    __global ulong *grids,
    const uint      currentBufferIndex,
    const uint      frame_counter
)
{
    const uint bx = get_global_id(0);
    const uint y  = get_global_id(1);

    __global const ulong *species_curr_all = grids + GRID_SIZE * currentBufferIndex;
    __global ulong *species_next_all = grids + GRID_SIZE * (1 - currentBufferIndex);

    ulong next[16];
    ulong survivors[16];
    ulong resolved[16];
    ulong new_cells[16];

    ulong previously_occupied_mask = 0UL;
    ulong survivors_mask = 0UL;
    ulong birth_candidates_mask = 0UL;

    for (int s = 0; s < NUM_SPECIES; ++s) {
        const ulong p = get_block(species_curr_all, s, y, bx);
        const ulong n = get_block(species_next_all, s, y, bx);
        next[s] = n;

        const ulong surv = p & n;
        survivors[s] = surv;
        survivors_mask |= surv;
        previously_occupied_mask |= p;
        resolved[s] = 0UL;
    }

    if ((survivors_mask | previously_occupied_mask) == 0UL) {
        return;
    }

    for (int s = 0; s < NUM_SPECIES; ++s) {
        const ulong newBits = next[s] & ~previously_occupied_mask;
        new_cells[s] = newBits;
        birth_candidates_mask |= newBits;
    }

    if ((birth_candidates_mask | survivors_mask) == 0UL) {
        return;
    }

    ulong pending = birth_candidates_mask;
    while (pending) {
        const ulong bit = pending & (ulong)(-(long)pending);
        pending &= pending - 1UL;

        int winner = -1;
        int count = 0;
        uint seed = (uint)(((bx * 64u) * 73856093u) ^ (y * 19349663u) ^ (frame_counter * 83492791u) ^ (uint)bit ^ (uint)(bit >> 32));
        if (seed == 0) seed = 0x9e3779b9u;
        uint rng = xorshift32(seed);

        for (int s = 0; s < NUM_SPECIES; ++s) {
            if ((new_cells[s] & bit) != 0UL) {
                ++count;
                rng = xorshift32(rng);
                if ((rng % (uint)count) == 0u) winner = s;
            }
        }
        if (winner >= 0) resolved[winner] |= bit;
    }

    for (int s = 0; s < NUM_SPECIES; ++s) {
        const ulong bits = survivors[s] | resolved[s];
        *get_grid_row_ptr(species_next_all, s, y, bx) = bits;
    }
}

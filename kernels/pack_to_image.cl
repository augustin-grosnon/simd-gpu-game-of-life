#ifndef NUM_SPECIES
#define NUM_SPECIES 10
#endif
#ifndef GRID_SIZE
#define GRID_SIZE 10
#endif
#ifndef BLOCKS_PER_ROW
#define BLOCKS_PER_ROW 16
#endif

inline __global const ulong *get_const_grid_row_ptr(__global const ulong *species_curr_all, const uint species_index, const uint y, const uint bx);

inline ulong get_block(const __global ulong *const species_curr_all, const uint species_index, const uint y, const uint bx);

__kernel void pack_to_image(
    __global const ulong *grids,
    write_only image2d_t  out_image,
    const uint            currentBufferIndex)
{
    const uint y = get_global_id(0);

    __global const ulong *species_curr_all = grids + GRID_SIZE * currentBufferIndex;

    for (uint bx = 0; bx < BLOCKS_PER_ROW; ++bx) {
        ulong species_masks[NUM_SPECIES];
        for (uint s = 0; s < NUM_SPECIES; ++s) {
            species_masks[s] = get_block(species_curr_all, s, y, bx);
        }

        const uint base_x = bx << 6;
        for (uint bit = 0; bit < 64; ++bit) {
            uint species_id = 0u;
            for (uint s = 0; s < NUM_SPECIES; ++s) {
                if (((species_masks[s] >> bit) & 1UL) != 0UL) {
                    species_id = s + 1u;
                    break;
                }
            }
            write_imageui(out_image, (int2)(base_x + bit, y), (uint4)(species_id, 0u, 0u, 0u));
        }
    }
}

#include <utils.h>
#include <riscv_vector.h>

void printRegister(vuint8m4_t vec)
{
    size_t vlmax_e8m4 = __riscv_vsetvlmax_e8m4();
    uint8_t memory[vlmax_e8m4];

    __riscv_vse8_v_u8m4(memory, vec, vlmax_e8m4);
    printf("register contents: ");
    for (int i = 0; i < vlmax_e8m4; i++)
    {
        printf("%c", memory[i]);
    }
    printf("\n");
}

/**
 * creates gather indices for a given vlen.
 *
 * example vlen=128, bytes shown
 * 0 0 0 0 0 0 0 1 0 0 0 2 0 0 0 3 <- vid 32-bit lanes
 * 0 0 0 0 0 0 1 0 0 0 2 0 0 0 3 0 <- left shift by 8
 * 0 0 0 0 0 1 0 0 0 2 0 0 0 3 0 0 <- left shift by 16
 * 0 0 0 0 1 0 0 0 2 0 0 0 3 0 0 0 <- left shift by 24

 * 0 0 0 0 1 1 1 1 2 2 2 2 3 3 3 3 <- or all of the above
 * 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 <- broadcast constant value 3

 * 0 0 0 0 3 3 3 3 6 6 6 6 9 9 9 9 <- multiply both lines above
 * 1 0 2 1 1 0 2 1 1 0 2 1 1 0 2 1 <- broadcast index base value 0x01020001

 * 1 0 2 1 4 3 5 4 7 6 8 7 10 9 11 10 <- add both lines above / finished index values
 */
vuint8m1_t __attribute__((always_inline)) inline createGatherIndexEncode(size_t vl)
{
    vuint32m1_t ids = __riscv_vid_v_u32m1(vl * 4);
    vuint32m1_t ids_shift8 = __riscv_vsll_vx_u32m1(ids, 8, vl);
    vuint32m1_t ids_shift16 = __riscv_vsll_vx_u32m1(ids, 16, vl);
    vuint32m1_t ids_shift24 = __riscv_vsll_vx_u32m1(ids, 24, vl);
    ids = __riscv_vor_vv_u32m1(ids, ids_shift8, vl);
    ids = __riscv_vor_vv_u32m1(ids, ids_shift16, vl);
    ids = __riscv_vor_vv_u32m1(ids, ids_shift24, vl);

    const vuint8m1_t const_vec_3 = __riscv_vmv_v_x_u8m1(3, vl);
    const vuint8m1_t const_index_vec = __riscv_vreinterpret_u8m1(__riscv_vmv_v_x_u32m1(0x01020001, vl));

    vuint8m1_t index_vec = __riscv_vmul_vv_u8m1(const_vec_3, __riscv_vreinterpret_u8m1(ids), vl);

    return __riscv_vadd_vv_u8m1(index_vec, const_index_vec, vl);
}

/**
 * creates the indices for the decode gather, if VLEN > 512 bit.
 * Index pattern: 2, 1, 0, 6, 5 ,4, 10, 9, 8, ...
 */
vuint8m1_t createGatherIndexDecode(size_t vl)
{
    size_t index_size = vl / 3 + 1;
    // The loop writes triples as far as position vl+2 while the load reads `vl`
    // entries; size the buffer to the larger of the two. (The original
    // indices[vl/3+1] under-allocated and overflowed the stack — a latent bug
    // that only surfaced as a crash at vlen>=512.)
    size_t buf_size = (3 * index_size > vl ? 3 * index_size : vl) + 1;
    uint8_t indices[buf_size];

    for (size_t i = 0, j = 0; i < index_size; i++, j += 3)
    {
        indices[j] = 4 * i + 2;
        indices[j + 1] = 4 * i + 1;
        indices[j + 2] = 4 * i;
    }
    return __riscv_vle8_v_u8m1(indices, vl);
}

vuint8m1_t createDecodeIndices(size_t vl)
{
    if (vl <= (512 / 8))
    {
        return __riscv_vle8_v_u8m1(index_decode, vl);
    }
    else
    {
        return createGatherIndexDecode(vl);
    }
}
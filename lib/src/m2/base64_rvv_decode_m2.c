
#include <libb64rvv.h>
#include <utils.h>

size_t base64_decode_rvv_m2(const char *data, int8_t *output, size_t input_length)
{
    size_t vlmax_8 = __riscv_vsetvlmax_e8m2();
    size_t vlmax_e8m1 = __riscv_vsetvlmax_e8m1();
    size_t dLen = 0;

    const vuint8m1_t index_vector = createDecodeIndices(vlmax_e8m1);

    vint8m1_t vec_shift_lut = __riscv_vmv_v_x_i8m1(0, vlmax_e8m1);
    vec_shift_lut = __riscv_vle8_v_i8m1(shift_lut, sizeof(shift_lut)/sizeof(shift_lut[0]));
    vint8m1_t vec_lower_lut = __riscv_vmv_v_x_i8m1(0, vlmax_e8m1);
    vec_lower_lut = __riscv_vle8_v_i8m1(b64_lower_bound_lut, sizeof(b64_lower_bound_lut) / sizeof(b64_lower_bound_lut[0]));
    vint8m1_t vec_upper_lut = __riscv_vmv_v_x_i8m1(0, vlmax_e8m1);
    vec_upper_lut = __riscv_vle8_v_i8m1(b64_upper_bound_lut, sizeof(b64_upper_bound_lut) / sizeof(b64_upper_bound_lut[0]));

    // Reserve the final padded quantum for the scalar tail (see decode_m1).
    size_t vec_limit = input_length;
    if (input_length >= 4 && data[input_length - 1] == '=')
    {
        vec_limit -= 4;
    }

    for (; vec_limit >= vlmax_8; vec_limit -= vlmax_8, input_length -= vlmax_8)
    {
        vint8m2_t data_reg = __riscv_vle8_v_i8m2((const signed char *)data, vlmax_8);

        // data_reg = vector_loochromkup_naive(data_reg, vlmax_8);
        // data_reg = vector_lookup_vrgather(data_reg, vlmax_8);

        size_t vlmax_8 = __riscv_vsetvlmax_e8m2();

        // const vint8m1_t vec_shift_lut = __riscv_vle8_v_i8m2(lookup_vlen8_m2, vlmax_8);

        // extract higher nibble from 8-bit data
        vuint8m2_t higher_nibble = __riscv_vsrl_vx_u8m2(__riscv_vreinterpret_v_i8m2_u8m2(data_reg), 4, vlmax_8);

        vuint8m1_t hi_0 = __riscv_vget_v_u8m2_u8m1(higher_nibble, 0);
        vuint8m1_t hi_1 = __riscv_vget_v_u8m2_u8m1(higher_nibble, 1);

        size_t vlmax_e8m1_loop = __riscv_vsetvlmax_e8m1();
        vint8m2_t upper_bound = __riscv_vcreate_v_i8m1_i8m2(
            __riscv_vrgather_vv_i8m1(vec_upper_lut, hi_0, vlmax_e8m1_loop),
            __riscv_vrgather_vv_i8m1(vec_upper_lut, hi_1, vlmax_e8m1_loop));
        vint8m2_t lower_bound = __riscv_vcreate_v_i8m1_i8m2(
            __riscv_vrgather_vv_i8m1(vec_lower_lut, hi_0, vlmax_e8m1_loop),
            __riscv_vrgather_vv_i8m1(vec_lower_lut, hi_1, vlmax_e8m1_loop));

        vlmax_8 = __riscv_vsetvlmax_e8m2();
        vbool4_t lower = __riscv_vmslt_vv_i8m2_b4(data_reg, lower_bound, vlmax_8);
        vbool4_t higher = __riscv_vmsgt_vv_i8m2_b4(data_reg, upper_bound, vlmax_8);
        vbool4_t eq = __riscv_vmseq_vx_i8m2_b4(data_reg, 0x2f, vlmax_8);

        vbool4_t out_of_range = __riscv_vmor_mm_b4(lower, higher, vlmax_8);
        vbool4_t invalid = __riscv_vmandn_mm_b4(out_of_range, eq, vlmax_8);
        if (__riscv_vfirst_m_b4(invalid, vlmax_8) != -1)
        {
            return 0;
        }

        vlmax_8 = vlmax_e8m1_loop;
        vint8m2_t shift = __riscv_vcreate_v_i8m1_i8m2(__riscv_vrgather_vv_i8m1(vec_shift_lut, hi_0, vlmax_8), __riscv_vrgather_vv_i8m1(vec_shift_lut, hi_1, vlmax_8));

        vlmax_8 = __riscv_vsetvlmax_e8m2();
        data_reg = __riscv_vadd_vv_i8m2(data_reg, shift, vlmax_8);
        data_reg = __riscv_vadd_vx_i8m2_mu(eq, data_reg, data_reg, -3, vlmax_8);

        // vuint32m1_t packed_data = pack_data(data_reg, vlmax_8);

        size_t vlmax_32 = __riscv_vsetvlmax_e32m2();

        vuint8m2_t convert = __riscv_vreinterpret_v_i8m2_u8m2(data_reg);
        vuint32m2_t data_vector = __riscv_vreinterpret_v_u8m2_u32m2(convert);

        vuint32m2_t ca = __riscv_vand_vx_u32m2(data_vector, 0x003f003f, vlmax_32);
        ca = __riscv_vsll_vx_u32m2(ca, 6, vlmax_32);

        vuint32m2_t db = __riscv_vand_vx_u32m2(data_vector, 0x3f003f00, vlmax_32);
        db = __riscv_vsrl_vx_u32m2(db, 8, vlmax_32);

        vuint32m2_t t0 = __riscv_vor_vv_u32m2(ca, db, vlmax_32);

        vuint32m2_t t1 = __riscv_vsll_vx_u32m2(t0, 12, vlmax_32);
        vuint32m2_t t2 = __riscv_vsrl_vx_u32m2(t0, 16, vlmax_32);

        vuint32m2_t packed_data = __riscv_vor_vv_u32m2(t1, t2, vlmax_32);

        // rearrange elements in vector

        vlmax_8 = __riscv_vsetvlmax_e8m1();

        vuint8m2_t packed_data_e8m2 = __riscv_vreinterpret_v_u32m2_u8m2(packed_data);
        // vuint8m2_t packed_data_e8m2 = convert;
        vuint8m1_t result_0 = __riscv_vrgather_vv_u8m1(__riscv_vget_v_u8m2_u8m1(packed_data_e8m2, 0), index_vector, vlmax_8);
        vuint8m1_t result_1 = __riscv_vrgather_vv_u8m1(__riscv_vget_v_u8m2_u8m1(packed_data_e8m2, 1), index_vector, vlmax_8);

        size_t vl = __riscv_vsetvl_e8m1((vlmax_8 / 4) * 3);

        __riscv_vse8_v_i8m1(output, __riscv_vreinterpret_v_u8m1_i8m1(result_0), vl);
        output += (vlmax_8 / 4) * 3;

        __riscv_vse8_v_i8m1(output, __riscv_vreinterpret_v_u8m1_i8m1(result_1), vl);
        output += (vlmax_8 / 4) * 3;

        data += vlmax_8 * 2;
        dLen += ((vlmax_8 / 4) * 3) * 2;
    }
    if (input_length != 0)
    {
        unsigned int tail_len = base64_decode_tail(data, input_length, (unsigned char *)output);
        if (tail_len == 0 && data[0] != '=')
        {
            return 0;
        }
        dLen += tail_len;
    }
    return dLen;
}
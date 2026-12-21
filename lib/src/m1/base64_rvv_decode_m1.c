#include <libb64rvv.h>
#include <utils.h>

size_t base64_decode_rvv_m1(const char *data, int8_t *output, size_t input_length)
{
    size_t vlmax_8 = __riscv_vsetvlmax_e8m1();
    size_t dLen = 0;

    vint8m1_t vec_shift_lut = __riscv_vmv_v_x_i8m1(0, vlmax_8);
    vec_shift_lut = __riscv_vle8_v_i8m1(shift_lut, sizeof(shift_lut) / sizeof(shift_lut[0]));
    vint8m1_t vec_lower_lut = __riscv_vmv_v_x_i8m1(0, vlmax_8);
    vec_lower_lut = __riscv_vle8_v_i8m1(b64_lower_bound_lut, sizeof(b64_lower_bound_lut) / sizeof(b64_lower_bound_lut[0]));
    vint8m1_t vec_upper_lut = __riscv_vmv_v_x_i8m1(0, vlmax_8);
    vec_upper_lut = __riscv_vle8_v_i8m1(b64_upper_bound_lut, sizeof(b64_upper_bound_lut) / sizeof(b64_upper_bound_lut[0]));

    const vuint8m1_t index_vector = createDecodeIndices(vlmax_8);

    // Padding lives only in the final 4-char base64 quantum, which the
    // vectorized loop does not handle. Reserve it for the scalar tail when the
    // input ends in '='; otherwise an encoded length that is an exact multiple
    // of vlmax would be consumed wholesale and the '=' bytes decoded as data.
    size_t vec_limit = input_length;
    if (input_length >= 4 && data[input_length - 1] == '=')
    {
        vec_limit -= 4;
    }

    for (; vec_limit >= vlmax_8; vec_limit -= vlmax_8, input_length -= vlmax_8)
    {
        vint8m1_t data_reg = __riscv_vle8_v_i8m1((const signed char *)data, vlmax_8);

        size_t vlmax_8 = __riscv_vsetvlmax_e8m1();

        // extract higher nibble from 8-bit data
        vuint8m1_t higher_nibble = __riscv_vsrl_vx_u8m1(__riscv_vreinterpret_v_i8m1_u8m1(data_reg), 4, vlmax_8);

        vint8m1_t upper_bound = __riscv_vrgather_vv_i8m1(vec_upper_lut, higher_nibble, vlmax_8);
        vint8m1_t lower_bound = __riscv_vrgather_vv_i8m1(vec_lower_lut, higher_nibble, vlmax_8);

        vbool8_t lower = __riscv_vmslt_vv_i8m1_b8(data_reg, lower_bound, vlmax_8);
        vbool8_t higher = __riscv_vmsgt_vv_i8m1_b8(data_reg, upper_bound, vlmax_8);
        vbool8_t eq = __riscv_vmseq_vx_i8m1_b8(data_reg, 0x2f, vlmax_8);

        vbool8_t out_of_range = __riscv_vmor_mm_b8(lower, higher, vlmax_8);
        vbool8_t invalid = __riscv_vmandn_mm_b8(out_of_range, eq, vlmax_8);
        if (__riscv_vfirst_m_b8(invalid, vlmax_8) != -1)
        {
            return 0;
        }

        vlmax_8 = __riscv_vsetvlmax_e8m1();
        vint8m1_t shift = __riscv_vrgather_vv_i8m1(vec_shift_lut, higher_nibble, vlmax_8);

        data_reg = __riscv_vadd_vv_i8m1(data_reg, shift, vlmax_8);

        data_reg = __riscv_vadd_vx_i8m1_mu(eq, data_reg, data_reg, -3, vlmax_8);

        // vuint32m1_t packed_data = pack_data(data_reg, vlmax_8);

        size_t vlmax_32 = __riscv_vsetvlmax_e32m1();

        vuint8m1_t convert = __riscv_vreinterpret_v_i8m1_u8m1(data_reg);
        vuint32m1_t data_vector = __riscv_vreinterpret_v_u8m1_u32m1(convert);

        vuint32m1_t ca = __riscv_vand_vx_u32m1(data_vector, 0x003f003f, vlmax_32);
        ca = __riscv_vsll_vx_u32m1(ca, 6, vlmax_32);

        vuint32m1_t db = __riscv_vand_vx_u32m1(data_vector, 0x3f003f00, vlmax_32);
        db = __riscv_vsrl_vx_u32m1(db, 8, vlmax_32);

        vuint32m1_t t0 = __riscv_vor_vv_u32m1(ca, db, vlmax_32);

        vuint32m1_t t1 = __riscv_vsll_vx_u32m1(t0, 12, vlmax_32);
        vuint32m1_t t2 = __riscv_vsrl_vx_u32m1(t0, 16, vlmax_32);

        vuint32m1_t packed_data = __riscv_vor_vv_u32m1(t1, t2, vlmax_32);

        // rearrange elements in vector

        vlmax_8 = __riscv_vsetvlmax_e8m1();

        vuint8m1_t packed_data_e8m1 = __riscv_vreinterpret_v_u32m1_u8m1(packed_data);

        vuint8m1_t result = __riscv_vrgather_vv_u8m1(packed_data_e8m1, index_vector, vlmax_8);

        size_t vl = __riscv_vsetvl_e8m1((vlmax_8 / 4) * 3);

        __riscv_vse8_v_i8m1(output, __riscv_vreinterpret_v_u8m1_i8m1(result), vl);

        data += vlmax_8;
        output += (vlmax_8 / 4) * 3;

        dLen += ((vlmax_8 / 4) * 3);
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
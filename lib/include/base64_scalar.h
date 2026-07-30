// base64_scalar.h — portable scalar base64 codec.
//
// These two functions are pure scalar C (no RVV intrinsics) and were split out
// of utils.c so they can be compiled on any target (x86 host included) and used
// as the scalar baseline row in the Base64 abstraction-tax benchmark. On RISC-V
// they are still compiled into the b64rvv static library and serve as the
// vectorized encode/decode tail handlers.
#ifndef BASE64_SCALAR_H
#define BASE64_SCALAR_H

#ifdef __cplusplus
extern "C"
{
#endif

// Standard table-based base64 encode. Writes 4*ceil(len/3) chars plus a
// trailing '\0'. Returns the number of bytes written including the '\0'.
int Base64encode(char *encoded, const char *string, int len);

// Standard table-based base64 decode. Stops at '=' padding; returns the number
// of decoded bytes. Returns 0 on an invalid input character.
unsigned int base64_decode_tail(const char *in, unsigned int inlen, unsigned char *out);

#ifdef __cplusplus
}
#endif

#endif // BASE64_SCALAR_H

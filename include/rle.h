#pragma once

#include <stddef.h>
#include <stdint.h>

int rle_encode_packbits(const uint8_t *in, size_t in_len, uint8_t **out, size_t *out_len);
int rle_decode_packbits(const uint8_t *in, size_t in_len, uint8_t **out, size_t *out_len, size_t expected_out_len);

#include "rle.h"

#include <stdlib.h>
#include <string.h>

int rle_encode_packbits(const uint8_t *in, size_t in_len, uint8_t **out, size_t *out_len) {
    if (!out || !out_len) return 0;
    *out = NULL;
    *out_len = 0;
    if (in_len == 0) return 1;

    size_t cap = in_len + (in_len + 127) / 128 + 16;
    uint8_t *buf = (uint8_t *)malloc(cap);
    if (!buf) return 0;

    size_t i = 0;
    size_t w = 0;
    while (i < in_len) {
        size_t run = 1;
        while (i + run < in_len && run < 128 && in[i] == in[i + run]) run++;

        if (run >= 2) {
            if (w + 2 > cap) {
                free(buf);
                return 0;
            }
            buf[w++] = (uint8_t)(0x80U | (uint8_t)(run - 1));
            buf[w++] = in[i];
            i += run;
            continue;
        }

        size_t lit_start = i;
        size_t lit_len = 0;
        while (i < in_len && lit_len < 128) {
            size_t r = 1;
            while (i + r < in_len && r < 128 && in[i] == in[i + r]) r++;
            if (r >= 2) break;
            i++;
            lit_len++;
        }

        if (w + 1 + lit_len > cap) {
            free(buf);
            return 0;
        }
        buf[w++] = (uint8_t)(lit_len - 1);
        memcpy(buf + w, in + lit_start, lit_len);
        w += lit_len;
    }

    uint8_t *shrunk = (uint8_t *)realloc(buf, w);
    if (shrunk) buf = shrunk;
    *out = buf;
    *out_len = w;
    return 1;
}

int rle_decode_packbits(const uint8_t *in, size_t in_len, uint8_t **out, size_t *out_len, size_t expected_out_len) {
    if (!out || !out_len) return 0;
    *out = NULL;
    *out_len = 0;

    uint8_t *buf = NULL;
    if (expected_out_len != 0) {
        buf = (uint8_t *)malloc(expected_out_len);
        if (!buf) return 0;
    }

    size_t r = 0;
    size_t w = 0;
    while (r < in_len) {
        uint8_t flag = in[r++];
        size_t count = (size_t)(flag & 0x7FU) + 1;
        if (flag & 0x80U) {
            if (r >= in_len) {
                free(buf);
                return 0;
            }
            uint8_t v = in[r++];
            if (w + count > expected_out_len) {
                free(buf);
                return 0;
            }
            memset(buf + w, v, count);
            w += count;
        } else {
            if (r + count > in_len) {
                free(buf);
                return 0;
            }
            if (w + count > expected_out_len) {
                free(buf);
                return 0;
            }
            memcpy(buf + w, in + r, count);
            r += count;
            w += count;
        }
    }

    if (w != expected_out_len) {
        free(buf);
        return 0;
    }

    *out = buf;
    *out_len = w;
    return 1;
}

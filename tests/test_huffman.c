#include "test.h"

#include "huffman.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int build_codebook(const HuffmanModel *model, uint8_t **out, size_t *out_len) {
    size_t total = 0;
    size_t entries = 0;
    for (int i = 0; i < 256; i++) {
        if (!model->codes[i].bit_len) continue;
        entries++;
        total += 2 + (model->codes[i].bit_len + 7) / 8;
    }
    if (entries == 0) {
        *out = NULL;
        *out_len = 0;
        return 1;
    }
    uint8_t *buf = (uint8_t *)malloc(total);
    if (!buf) return 0;
    size_t w = 0;
    for (int i = 0; i < 256; i++) {
        HuffCode c = model->codes[i];
        if (!c.bit_len) continue;
        size_t nb = (c.bit_len + 7) / 8;
        buf[w++] = (uint8_t)i;
        buf[w++] = c.bit_len;
        memcpy(buf + w, c.bytes, nb);
        w += nb;
    }
    *out = buf;
    *out_len = w;
    return 1;
}

static void roundtrip(const uint8_t *in, size_t in_len) {
    HuffmanModel model;
    TEST_ASSERT(huffman_build_model(in, in_len, &model));

    uint8_t *encoded = NULL;
    size_t encoded_len = 0;
    uint8_t pad = 0;
    TEST_ASSERT(huffman_encode(&model, in, in_len, &encoded, &encoded_len, &pad));

    uint8_t *codebook = NULL;
    size_t codebook_len = 0;
    TEST_ASSERT(build_codebook(&model, &codebook, &codebook_len));

    uint8_t *dec = NULL;
    size_t dec_len = 0;
    TEST_ASSERT(huffman_decode_from_codebook(codebook, codebook_len, encoded, encoded_len, pad, &dec, &dec_len, in_len));
    TEST_ASSERT_EQ_U64(dec_len, in_len);
    TEST_ASSERT(memcmp(dec, in, in_len) == 0);

    free(encoded);
    free(codebook);
    free(dec);
    huffman_free_model(&model);
}

void test_huffman(void) {
    const uint8_t one[] = "aaaaaaaaaa";
    roundtrip(one, 10);

    const uint8_t two[] = "abababababababababab";
    roundtrip(two, 20);

    uint8_t rnd[1024];
    uint32_t x = 123456789U;
    for (size_t i = 0; i < sizeof(rnd); i++) {
        x = 1664525U * x + 1013904223U;
        rnd[i] = (uint8_t)(x >> 24);
    }
    roundtrip(rnd, sizeof(rnd));
}


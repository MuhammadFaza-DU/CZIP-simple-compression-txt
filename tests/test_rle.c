#include "test.h"

#include "rle.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void test_rle(void) {
    const uint8_t in1[] = "AAAAAAAA";
    uint8_t *enc = NULL;
    size_t enc_len = 0;
    TEST_ASSERT(rle_encode_packbits(in1, 8, &enc, &enc_len));
    TEST_ASSERT_EQ_I(enc_len, 2);
    TEST_ASSERT(enc[0] == 0x87);
    TEST_ASSERT(enc[1] == 'A');

    uint8_t *dec = NULL;
    size_t dec_len = 0;
    TEST_ASSERT(rle_decode_packbits(enc, enc_len, &dec, &dec_len, 8));
    TEST_ASSERT_EQ_I(dec_len, 8);
    TEST_ASSERT(memcmp(dec, in1, 8) == 0);

    free(enc);
    free(dec);

    uint8_t in2[300];
    for (int i = 0; i < (int)sizeof(in2); i++) in2[i] = (uint8_t)(i & 0xFF);

    enc = NULL;
    enc_len = 0;
    TEST_ASSERT(rle_encode_packbits(in2, sizeof(in2), &enc, &enc_len));
    dec = NULL;
    dec_len = 0;
    TEST_ASSERT(rle_decode_packbits(enc, enc_len, &dec, &dec_len, sizeof(in2)));
    TEST_ASSERT(memcmp(dec, in2, sizeof(in2)) == 0);

    free(enc);
    free(dec);

    const uint8_t bad[] = {0x80};
    dec = NULL;
    dec_len = 0;
    TEST_ASSERT(!rle_decode_packbits(bad, sizeof(bad), &dec, &dec_len, 1));
    free(dec);
}

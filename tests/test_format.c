#include "test.h"

#include "czip_format.h"

#include <stdint.h>

void test_format(void) {
    FILE *fp = tmpfile();
    TEST_ASSERT(fp != NULL);
    if (!fp) return;

    CzipHeader w = {0};
    w.version = CZIP_VERSION;
    w.algo = CZIP_ALGO_RLE;
    w.orig_size = 1234;
    w.crc32 = 0xAABBCCDDU;
    w.encoded_size = 55;
    w.padding_bits = 0;
    w.extra = 0;

    TEST_ASSERT(czip_header_write(fp, &w));
    rewind(fp);

    CzipHeader r = {0};
    TEST_ASSERT(czip_header_read(fp, &r));
    TEST_ASSERT_EQ_I(r.version, w.version);
    TEST_ASSERT_EQ_I(r.algo, w.algo);
    TEST_ASSERT_EQ_U64(r.orig_size, w.orig_size);
    TEST_ASSERT_EQ_I(r.crc32, w.crc32);
    TEST_ASSERT_EQ_I(r.encoded_size, w.encoded_size);
    TEST_ASSERT_EQ_I(r.padding_bits, w.padding_bits);
    TEST_ASSERT_EQ_I(r.extra, w.extra);

    fclose(fp);
}


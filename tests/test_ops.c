#include "test.h"

#include "cli.h"
#include "czip_ops.h"
#include "util.h"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

static int write_file(const char *path, const uint8_t *data, size_t len) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return 0;
    if (len && fwrite(data, 1, len, fp) != len) {
        fclose(fp);
        return 0;
    }
    return fclose(fp) == 0;
}

static void roundtrip_algo(CzipAlgo algo, const char *ext, const uint8_t *data, size_t len) {
    util_mkdirs("build");
    util_mkdirs("build/test_tmp");

    const char *in_path = "build/test_tmp/in.bin";
    TEST_ASSERT(write_file(in_path, data, len));

    char comp_path[256];
    snprintf(comp_path, sizeof(comp_path), "build/test_tmp/out.%s", ext);

    CzipOptions opt = {0};
    opt.algo = algo;
    opt.force = 1;
    opt.stats = 0;

    CzipStats st = {0};
    TEST_ASSERT_EQ_I(czip_compress_one(in_path, comp_path, &opt, &st), 0);
    TEST_ASSERT(util_file_exists(comp_path));

    const char *dec_path = "build/test_tmp/decoded.bin";
    TEST_ASSERT_EQ_I(czip_decompress_one(comp_path, dec_path, &opt, &st), 0);

    ByteBuffer out = {0};
    TEST_ASSERT(util_read_entire_file(dec_path, &out));
    TEST_ASSERT_EQ_U64(out.len, len);
    TEST_ASSERT(memcmp(out.data, data, len) == 0);
    util_free_buffer(&out);

    TEST_ASSERT_EQ_I(czip_verify_one(comp_path, &opt, &st), 0);
}

void test_ops_roundtrip(void) {
    const uint8_t text[] = "ini contoh teks untuk kompresi huffman dan rle";
    roundtrip_algo(ALGO_RLE, "rle", text, sizeof(text) - 1);
    roundtrip_algo(ALGO_HUFFMAN, "huf", text, sizeof(text) - 1);
}


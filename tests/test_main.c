#include "test.h"

int g_tests_run = 0;
int g_tests_failed = 0;

int main(void) {
    test_rle();
    test_huffman();
    test_format();
    test_ops_roundtrip();

    if (g_tests_failed == 0) {
        printf("OK (%d assertions)\n", g_tests_run);
        return 0;
    }
    printf("FAILED: %d / %d assertions failed\n", g_tests_failed, g_tests_run);
    return 1;
}

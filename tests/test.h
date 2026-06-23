#pragma once

#include <stdio.h>

extern int g_tests_run;
extern int g_tests_failed;

void test_rle(void);
void test_huffman(void);
void test_format(void);
void test_ops_roundtrip(void);

#define TEST_ASSERT(cond) do { \
    g_tests_run++; \
    if (!(cond)) { \
        g_tests_failed++; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

#define TEST_ASSERT_EQ_U64(a,b) do { \
    unsigned long long _a = (unsigned long long)(a); \
    unsigned long long _b = (unsigned long long)(b); \
    g_tests_run++; \
    if (_a != _b) { \
        g_tests_failed++; \
        printf("FAIL %s:%d: %s != %s (%llu != %llu)\n", __FILE__, __LINE__, #a, #b, _a, _b); \
    } \
} while (0)

#define TEST_ASSERT_EQ_I(a,b) do { \
    long long _a = (long long)(a); \
    long long _b = (long long)(b); \
    g_tests_run++; \
    if (_a != _b) { \
        g_tests_failed++; \
        printf("FAIL %s:%d: %s != %s (%lld != %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); \
    } \
} while (0)

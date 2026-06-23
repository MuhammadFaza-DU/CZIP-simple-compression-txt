#pragma once

#include <stdio.h>
#include <stdint.h>

enum {
    CZIP_VERSION = 1
};

typedef enum {
    CZIP_ALGO_RLE = 1,
    CZIP_ALGO_HUFFMAN = 2
} CzipAlgoId;

typedef struct {
    uint8_t version;
    uint8_t algo;
    uint64_t orig_size;
    uint32_t crc32;
    uint32_t encoded_size;
    uint8_t padding_bits;
    uint8_t extra;
} CzipHeader;

int czip_header_read(FILE *fp, CzipHeader *out);
int czip_header_write(FILE *fp, const CzipHeader *hdr);

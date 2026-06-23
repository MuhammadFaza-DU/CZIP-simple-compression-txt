#pragma once

#include "cli.h"
#include "czip_error.h"
#include "czip_format.h"

#include <stdint.h>

typedef struct {
    uint64_t orig_size;
    uint64_t out_size;
    uint32_t crc32;
    uint64_t elapsed_ms;
    CzipAlgoId algo_id;
    int warned_entropy;
} CzipStats;

int czip_compress_one(const char *in_path, const char *out_path, const CzipOptions *opt, CzipStats *out_stats);
int czip_decompress_one(const char *in_path, const char *out_path, const CzipOptions *opt, CzipStats *out_stats);
int czip_verify_one(const char *in_path, const CzipOptions *opt, CzipStats *out_stats);
int czip_info_one(const char *in_path, const CzipOptions *opt);

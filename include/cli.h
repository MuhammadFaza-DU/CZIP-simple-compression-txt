#pragma once

#include <stddef.h>

typedef enum {
    CMD_NONE = 0,
    CMD_COMPRESS,
    CMD_DECOMPRESS,
    CMD_VERIFY,
    CMD_INFO,
    CMD_HELP
} CzipCommand;

typedef enum {
    ALGO_AUTO = 0,
    ALGO_RLE,
    ALGO_HUFFMAN
} CzipAlgo;

typedef struct {
    CzipCommand cmd;
    CzipAlgo algo;
    const char *output;
    int force;
    int keep;
    int quiet;
    int verbose;
    int no_check;
    int stats;
    const char **inputs;
    size_t input_count;
} CzipOptions;

int cli_parse(int argc, char **argv, CzipOptions *out);
void cli_print_help(void);

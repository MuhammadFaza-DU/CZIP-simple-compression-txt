#include "cli.h"

#include <stdio.h>
#include <string.h>

static int is_cmd(const char *s, const char *a, const char *b) {
    return (s && a && strcmp(s, a) == 0) || (s && b && strcmp(s, b) == 0);
}

void cli_print_help(void) {
    printf("czip <command> [options] <file...>\n\n");
    printf("Commands:\n");
    printf("  compress|c     Compress one or more files\n");
    printf("  decompress|d   Decompress one or more files\n");
    printf("  verify|v       Verify integrity of compressed files\n");
    printf("  info|i         Show metadata of a compressed file\n");
    printf("  help|h         Show this help\n\n");
    printf("Options:\n");
    printf("  -a, --algo <rle|huffman|auto>\n");
    printf("  -o, --output <path>\n");
    printf("  -f, --force\n");
    printf("  -k, --keep\n");
    printf("  -q, --quiet\n");
    printf("  -v, --verbose\n");
    printf("  --no-check\n");
    printf("  --stats\n");
}

static int parse_algo(const char *v, CzipAlgo *out) {
    if (!v) return 0;
    if (strcmp(v, "auto") == 0) {
        *out = ALGO_AUTO;
        return 1;
    }
    if (strcmp(v, "rle") == 0) {
        *out = ALGO_RLE;
        return 1;
    }
    if (strcmp(v, "huffman") == 0) {
        *out = ALGO_HUFFMAN;
        return 1;
    }
    return 0;
}

int cli_parse(int argc, char **argv, CzipOptions *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    out->algo = ALGO_AUTO;
    out->stats = 1;

    if (argc < 2) {
        out->cmd = CMD_HELP;
        return 1;
    }

    const char *cmd = argv[1];
    if (is_cmd(cmd, "compress", "c")) out->cmd = CMD_COMPRESS;
    else if (is_cmd(cmd, "decompress", "d")) out->cmd = CMD_DECOMPRESS;
    else if (is_cmd(cmd, "verify", "v")) out->cmd = CMD_VERIFY;
    else if (is_cmd(cmd, "info", "i")) out->cmd = CMD_INFO;
    else if (is_cmd(cmd, "help", "h")) out->cmd = CMD_HELP;
    else return 0;

    int i = 2;
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (!a) continue;
        if (strcmp(a, "--") == 0) {
            i++;
            break;
        }
        if (a[0] != '-') break;

        if (strcmp(a, "-a") == 0 || strcmp(a, "--algo") == 0) {
            if (i + 1 >= argc) return 0;
            if (!parse_algo(argv[++i], &out->algo)) return 0;
            continue;
        }
        if (strcmp(a, "-o") == 0 || strcmp(a, "--output") == 0) {
            if (i + 1 >= argc) return 0;
            out->output = argv[++i];
            continue;
        }
        if (strcmp(a, "-f") == 0 || strcmp(a, "--force") == 0) {
            out->force = 1;
            continue;
        }
        if (strcmp(a, "-k") == 0 || strcmp(a, "--keep") == 0) {
            out->keep = 1;
            continue;
        }
        if (strcmp(a, "-q") == 0 || strcmp(a, "--quiet") == 0) {
            out->quiet = 1;
            continue;
        }
        if (strcmp(a, "-v") == 0 || strcmp(a, "--verbose") == 0) {
            out->verbose = 1;
            continue;
        }
        if (strcmp(a, "--no-check") == 0) {
            out->no_check = 1;
            continue;
        }
        if (strcmp(a, "--stats") == 0) {
            out->stats = 1;
            continue;
        }
        return 0;
    }

    out->inputs = (const char **)&argv[i];
    out->input_count = (size_t)(argc - i);
    return 1;
}

#include "cli.h"
#include "czip_ops.h"
#include "glob_expand.h"
#include "util.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static const char *base_name(const char *path) {
    const char *last = path;
    for (const char *p = path; p && *p; p++) {
#ifdef _WIN32
        if (*p == '\\' || *p == '/') last = p + 1;
#else
        if (*p == '/') last = p + 1;
#endif
    }
    return last;
}

static int make_out_path_compress(char *dst, size_t cap, const char *in_path, const char *out_opt, const char *ext) {
    if (!out_opt) {
        return util_change_ext(dst, cap, in_path, ext);
    }

    if (util_is_dir(out_opt)) {
        char joined[1024];
        if (!util_join_path(joined, sizeof(joined), out_opt, base_name(in_path))) return 0;
        return util_change_ext(dst, cap, joined, ext);
    }

    return snprintf(dst, cap, "%s", out_opt) > 0;
}

static int make_out_path_decompress(char *dst, size_t cap, const char *in_path, const char *out_opt) {
    if (!out_opt) {
        if (util_strip_ext(dst, cap, in_path, ".rle") && strcmp(dst, in_path) != 0) return 1;
        if (util_strip_ext(dst, cap, in_path, ".huf") && strcmp(dst, in_path) != 0) return 1;
        size_t li = strlen(in_path);
        if (li + 4 + 1 > cap) return 0;
        memcpy(dst, in_path, li);
        memcpy(dst + li, ".out", 5);
        return 1;
    }

    if (util_is_dir(out_opt)) {
        return util_join_path(dst, cap, out_opt, base_name(in_path));
    }
    return snprintf(dst, cap, "%s", out_opt) > 0;
}

static void print_bytes(uint64_t b, char *dst, size_t cap) {
    const char *unit = "B";
    double v = (double)b;
    if (b >= 1024ULL * 1024ULL) {
        v = v / (1024.0 * 1024.0);
        unit = "MB";
    } else if (b >= 1024ULL) {
        v = v / 1024.0;
        unit = "KB";
    }
    snprintf(dst, cap, "%.1f %s", v, unit);
}

static void print_stats_compress(const char *in_path, const char *out_path, const CzipStats *st) {
    char orig[64], comp[64];
    print_bytes(st->orig_size, orig, sizeof(orig));
    print_bytes(st->out_size, comp, sizeof(comp));

    double ratio = 0.0;
    if (st->orig_size != 0) ratio = (1.0 - ((double)st->out_size / (double)st->orig_size)) * 100.0;

    double sec = st->elapsed_ms ? ((double)st->elapsed_ms / 1000.0) : 0.0;
    double mbps = (sec > 0.0) ? ((double)st->orig_size / (1024.0 * 1024.0)) / sec : 0.0;

    const char *algo = st->algo_id == CZIP_ALGO_RLE ? "RLE" : "Huffman";

    printf("czip: compressed '%s'\n", in_path);
    printf("  Original size : %llu bytes (%s)\n", (unsigned long long)st->orig_size, orig);
    printf("  Compressed    : %llu bytes (%s)\n", (unsigned long long)st->out_size, comp);
    if (ratio >= 0.0) printf("  Ratio         : %.1f%% reduction\n", ratio);
    else printf("  Ratio         : %.1f%% increase\n", -ratio);
    printf("  CRC32         : %08x\n", st->crc32);
    printf("  Time          : %llums (%.1f MB/s)\n", (unsigned long long)st->elapsed_ms, mbps);
    printf("  Algorithm     : %s\n", algo);
    printf("  Output        : %s\n", out_path);
}

static void print_stats_decompress(const char *in_path, const char *out_path, const CzipStats *st) {
    char inb[64], outb[64];
    print_bytes(st->orig_size, inb, sizeof(inb));
    print_bytes(st->out_size, outb, sizeof(outb));

    double sec = st->elapsed_ms ? ((double)st->elapsed_ms / 1000.0) : 0.0;
    double mbps = (sec > 0.0) ? ((double)st->out_size / (1024.0 * 1024.0)) / sec : 0.0;

    const char *algo = st->algo_id == CZIP_ALGO_RLE ? "RLE" : "Huffman";

    printf("czip: decompressed '%s'\n", in_path);
    printf("  Input size    : %llu bytes (%s)\n", (unsigned long long)st->orig_size, inb);
    printf("  Output size   : %llu bytes (%s)\n", (unsigned long long)st->out_size, outb);
    printf("  CRC32         : %08x\n", st->crc32);
    printf("  Time          : %llums (%.1f MB/s)\n", (unsigned long long)st->elapsed_ms, mbps);
    printf("  Algorithm     : %s\n", algo);
    printf("  Output        : %s\n", out_path);
}

static void print_stats_verify(const char *in_path, const CzipStats *st) {
    const char *algo = st->algo_id == CZIP_ALGO_RLE ? "RLE" : "Huffman";
    printf("czip: verified '%s'\n", in_path);
    printf("  CRC32         : %08x\n", st->crc32);
    printf("  Algorithm     : %s\n", algo);
}

static double entropy_shannon(const uint8_t *data, size_t len) {
    if (len == 0) return 0.0;
    double freq[256] = {0.0};
    for (size_t i = 0; i < len; i++) freq[data[i]] += 1.0;
    double h = 0.0;
    for (int i = 0; i < 256; i++) {
        if (freq[i] == 0.0) continue;
        double p = freq[i] / (double)len;
        h -= p * log2(p);
    }
    return h;
}

static double avg_run_len(const uint8_t *data, size_t len) {
    if (len == 0) return 0.0;
    size_t runs = 0;
    size_t total = 0;
    size_t i = 0;
    while (i < len) {
        size_t r = 1;
        while (i + r < len && data[i] == data[i + r]) r++;
        runs++;
        total += r;
        i += r;
    }
    return (double)total / (double)runs;
}

static int read_sample_4k(const char *path, uint8_t buf[4096], size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    size_t n = fread(buf, 1, 4096, fp);
    if (ferror(fp)) {
        fclose(fp);
        return 0;
    }
    fclose(fp);
    *out_len = n;
    return 1;
}

static CzipAlgo pick_algo_auto_for_path(const char *path, int quiet) {
    uint8_t sample[4096];
    size_t n = 0;
    if (!read_sample_4k(path, sample, &n)) {
        if (!quiet) fprintf(stderr, "czip: warning: cannot sample '%s': %s\n", path, strerror(errno));
        return ALGO_HUFFMAN;
    }

    double ar = avg_run_len(sample, n);
    double h = entropy_shannon(sample, n);

    if (ar >= 4.0) return ALGO_RLE;
    if (h < 5.0) return ALGO_HUFFMAN;
    if (h >= 7.5 && !quiet) fprintf(stderr, "czip: warning: data might already be compressed or random (entropy=%.2f)\n", h);
    return ALGO_HUFFMAN;
}

int main(int argc, char **argv) {
    CzipOptions opt;
    if (!cli_parse(argc, argv, &opt)) {
        fprintf(stderr, "czip: error: invalid arguments\n");
        cli_print_help();
        return CZIP_ERR_CLI;
    }

    if (opt.cmd == CMD_HELP) {
        cli_print_help();
        return 0;
    }

    if (opt.input_count == 0) {
        fprintf(stderr, "czip: error: no input files\n");
        return CZIP_ERR_CLI;
    }

    StringList files = {0};
    if (!glob_expand_args(opt.inputs, opt.input_count, &files)) {
        fprintf(stderr, "czip: error: failed to expand inputs\n");
        string_list_free(&files);
        return CZIP_ERR_GENERAL;
    }

    if (files.len == 0) {
        fprintf(stderr, "czip: error: no input files\n");
        string_list_free(&files);
        return CZIP_ERR_CLI;
    }

    int out_is_dir = 0;
    if (opt.output) {
        if (files.len > 1 || util_is_dir(opt.output)) out_is_dir = 1;
        if (out_is_dir && !util_is_dir(opt.output)) {
            if (!util_mkdirs(opt.output)) {
                fprintf(stderr, "czip: error: cannot create output directory '%s'\n", opt.output);
                string_list_free(&files);
                return CZIP_ERR_IO;
            }
        }
    }

    int max_rc = 0;
    size_t ok_count = 0;
    size_t fail_count = 0;

    for (size_t i = 0; i < files.len; i++) {
        const char *in_path = files.items[i];
        char out_path[1024];
        int rc = 0;
        CzipStats st;
        CzipOptions file_opt = opt;

        if (opt.cmd == CMD_COMPRESS) {
            const char *ext = NULL;
            if (opt.algo == ALGO_AUTO) {
                file_opt.algo = pick_algo_auto_for_path(in_path, opt.quiet);
                if (!opt.quiet) {
                    const char *name = file_opt.algo == ALGO_RLE ? "RLE" : "Huffman";
                    fprintf(stderr, "czip: auto: selected %s for '%s'\n", name, in_path);
                }
            }
            if (file_opt.algo == ALGO_RLE) ext = "rle";
            else ext = "huf";

            if (!make_out_path_compress(out_path, sizeof(out_path), in_path, opt.output, ext)) {
                fprintf(stderr, "czip: error: output path too long\n");
                rc = CZIP_ERR_IO;
            } else {
                rc = czip_compress_one(in_path, out_path, &file_opt, &st);
                if (rc == 0 && !opt.quiet && opt.stats) print_stats_compress(in_path, out_path, &st);
            }
        } else if (opt.cmd == CMD_DECOMPRESS) {
            if (!make_out_path_decompress(out_path, sizeof(out_path), in_path, opt.output)) {
                fprintf(stderr, "czip: error: output path too long\n");
                rc = CZIP_ERR_IO;
            } else {
                rc = czip_decompress_one(in_path, out_path, &opt, &st);
                if (rc == 0 && !opt.quiet && opt.stats) print_stats_decompress(in_path, out_path, &st);
            }
        } else if (opt.cmd == CMD_VERIFY) {
            rc = czip_verify_one(in_path, &opt, &st);
            if (rc == 0 && !opt.quiet && opt.stats) print_stats_verify(in_path, &st);
        } else if (opt.cmd == CMD_INFO) {
            rc = czip_info_one(in_path, &opt);
        } else {
            rc = CZIP_ERR_CLI;
        }

        if (rc == 0) ok_count++;
        else fail_count++;
        if (rc > max_rc) max_rc = rc;
    }

    if (!opt.quiet && files.len > 1 && (opt.cmd == CMD_COMPRESS || opt.cmd == CMD_DECOMPRESS || opt.cmd == CMD_VERIFY)) {
        printf("czip: done: %llu ok, %llu failed\n", (unsigned long long)ok_count, (unsigned long long)fail_count);
    }

    string_list_free(&files);
    return max_rc;
}

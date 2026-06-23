#include "czip_ops.h"

#include "crc32.h"
#include "czip_format.h"
#include "huffman.h"
#include "rle.h"
#include "util.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_errno(const char *prefix, const char *path) {
    fprintf(stderr, "czip: error: %s '%s': %s\n", prefix, path, strerror(errno));
}

static int ensure_parent_dir(const char *path) {
    const char *last_sep = NULL;
    for (const char *p = path; *p; p++) {
#ifdef _WIN32
        if (*p == '\\' || *p == '/') last_sep = p;
#else
        if (*p == '/') last_sep = p;
#endif
    }
    if (!last_sep) return 1;
    size_t n = (size_t)(last_sep - path);
    if (n == 0) return 1;
    char tmp[1024];
    if (n >= sizeof(tmp)) return 0;
    memcpy(tmp, path, n);
    tmp[n] = '\0';
    return util_mkdirs(tmp);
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

static CzipAlgoId pick_algo_auto(const uint8_t *data, size_t len, const CzipOptions *opt, CzipStats *out_stats) {
    size_t sample_len = len < 4096 ? len : 4096;
    double ar = avg_run_len(data, sample_len);
    double h = entropy_shannon(data, sample_len);

    if (ar >= 4.0) return CZIP_ALGO_RLE;
    if (h < 5.0) return CZIP_ALGO_HUFFMAN;

    if (h >= 7.5) {
        if (!opt->quiet) fprintf(stderr, "czip: warning: data might already be compressed or random (entropy=%.2f)\n", h);
        if (out_stats) out_stats->warned_entropy = 1;
    }
    return CZIP_ALGO_HUFFMAN;
}

static int write_file_all(const char *path, const uint8_t *data, size_t len) {
    if (!ensure_parent_dir(path)) return 0;
    FILE *fp = fopen(path, "wb");
    if (!fp) return 0;
    if (len != 0) {
        if (fwrite(data, 1, len, fp) != len) {
            fclose(fp);
            remove(path);
            return 0;
        }
    }
    if (fclose(fp) != 0) {
        remove(path);
        return 0;
    }
    return 1;
}

static int read_exact(FILE *fp, uint8_t *buf, size_t len) {
    return fread(buf, 1, len, fp) == len;
}

int czip_compress_one(const char *in_path, const char *out_path, const CzipOptions *opt, CzipStats *out_stats) {
    if (out_stats) memset(out_stats, 0, sizeof(*out_stats));

    uint64_t file_sz = 0;
    if (!util_file_size_u64(in_path, &file_sz)) {
        print_errno("cannot stat", in_path);
        return CZIP_ERR_IO;
    }
    if (file_sz > 2147483648ULL) {
        fprintf(stderr, "czip: error: input file '%s' exceeds 2GB limit\n", in_path);
        return CZIP_ERR_GENERAL;
    }

    if (util_file_exists(out_path) && !opt->force) {
        fprintf(stderr, "czip: error: output file '%s' already exists. Use --force to overwrite.\n", out_path);
        return CZIP_ERR_IO;
    }

    ByteBuffer in = {0};
    if (!util_read_entire_file(in_path, &in)) {
        print_errno("cannot open", in_path);
        return CZIP_ERR_IO;
    }

    uint64_t t0 = util_now_ms();
    uint32_t crc = crc32(in.data, in.len);

    CzipAlgoId algo_id;
    if (opt->algo == ALGO_RLE) algo_id = CZIP_ALGO_RLE;
    else if (opt->algo == ALGO_HUFFMAN) algo_id = CZIP_ALGO_HUFFMAN;
    else algo_id = pick_algo_auto(in.data, in.len, opt, out_stats);

    if (opt->algo == ALGO_AUTO && !opt->quiet) {
        const char *name = algo_id == CZIP_ALGO_RLE ? "RLE" : "Huffman";
        fprintf(stderr, "czip: auto: selected %s for '%s'\n", name, in_path);
    }

    uint8_t *encoded = NULL;
    size_t encoded_len = 0;
    uint8_t padding = 0;
    uint8_t extra = 0;
    uint8_t *codebook = NULL;
    size_t codebook_len = 0;

    int ok = 0;
    if (algo_id == CZIP_ALGO_RLE) {
        if (!rle_encode_packbits(in.data, in.len, &encoded, &encoded_len)) goto cleanup;
        padding = 0;
        extra = 0;
        ok = 1;
    } else {
        HuffmanModel model;
        if (!huffman_build_model(in.data, in.len, &model)) goto cleanup;
        if (!huffman_encode(&model, in.data, in.len, &encoded, &encoded_len, &padding)) {
            huffman_free_model(&model);
            goto cleanup;
        }

        size_t entries = 0;
        for (int i = 0; i < 256; i++) if (model.codes[i].bit_len) entries++;
        if (entries > 255) {
            huffman_free_model(&model);
            goto cleanup;
        }
        extra = (uint8_t)entries;

        size_t total = 0;
        for (int i = 0; i < 256; i++) {
            if (!model.codes[i].bit_len) continue;
            size_t nb = (model.codes[i].bit_len + 7) / 8;
            total += 2 + nb;
        }

        if (total != 0) {
            codebook = (uint8_t *)malloc(total);
            if (!codebook) {
                huffman_free_model(&model);
                goto cleanup;
            }
            size_t w = 0;
            for (int i = 0; i < 256; i++) {
                HuffCode c = model.codes[i];
                if (!c.bit_len) continue;
                size_t nb = (c.bit_len + 7) / 8;
                codebook[w++] = (uint8_t)i;
                codebook[w++] = c.bit_len;
                memcpy(codebook + w, c.bytes, nb);
                w += nb;
            }
            codebook_len = total;
        }

        huffman_free_model(&model);
        ok = 1;
    }

    if (!ok) goto cleanup;

    if (encoded_len > 0xFFFFFFFFU) goto cleanup;

    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        print_errno("cannot open output", out_path);
        goto cleanup;
    }

    CzipHeader hdr;
    hdr.version = CZIP_VERSION;
    hdr.algo = (uint8_t)algo_id;
    hdr.orig_size = (uint64_t)in.len;
    hdr.crc32 = crc;
    hdr.encoded_size = (uint32_t)encoded_len;
    hdr.padding_bits = padding;
    hdr.extra = extra;

    if (!czip_header_write(fp, &hdr)) {
        fclose(fp);
        remove(out_path);
        goto cleanup;
    }
    if (codebook_len != 0) {
        if (fwrite(codebook, 1, codebook_len, fp) != codebook_len) {
            fclose(fp);
            remove(out_path);
            goto cleanup;
        }
    }
    if (encoded_len != 0) {
        if (fwrite(encoded, 1, encoded_len, fp) != encoded_len) {
            fclose(fp);
            remove(out_path);
            goto cleanup;
        }
    }
    if (fclose(fp) != 0) {
        remove(out_path);
        goto cleanup;
    }

    uint64_t t1 = util_now_ms();
    if (out_stats) {
        out_stats->orig_size = (uint64_t)in.len;
        out_stats->out_size = 24ULL + (uint64_t)codebook_len + (uint64_t)encoded_len;
        out_stats->crc32 = crc;
        out_stats->elapsed_ms = t1 - t0;
        out_stats->algo_id = algo_id;
    }

    util_free_buffer(&in);
    free(encoded);
    free(codebook);
    return CZIP_OK;

cleanup:
    util_free_buffer(&in);
    free(encoded);
    free(codebook);
    return CZIP_ERR_GENERAL;
}

static int read_codebook(FILE *fp, uint8_t entries, uint8_t **out, size_t *out_len) {
    *out = NULL;
    *out_len = 0;
    if (entries == 0) return 1;

    size_t cap = (size_t)entries * 34;
    uint8_t *buf = (uint8_t *)malloc(cap);
    if (!buf) return 0;
    size_t w = 0;
    for (uint8_t i = 0; i < entries; i++) {
        uint8_t sym;
        uint8_t blen;
        if (!read_exact(fp, &sym, 1) || !read_exact(fp, &blen, 1)) {
            free(buf);
            return 0;
        }
        if (blen == 0) {
            free(buf);
            return 0;
        }
        size_t nb = (blen + 7) / 8;
        if (w + 2 + nb > cap) {
            free(buf);
            return 0;
        }
        buf[w++] = sym;
        buf[w++] = blen;
        if (nb != 0) {
            if (!read_exact(fp, buf + w, nb)) {
                free(buf);
                return 0;
            }
            w += nb;
        }
    }
    *out = buf;
    *out_len = w;
    return 1;
}

static int write_output_checked(const char *out_path, const uint8_t *data, size_t len, const CzipOptions *opt) {
    if (util_file_exists(out_path) && !opt->force) {
        fprintf(stderr, "czip: error: output file '%s' already exists. Use --force to overwrite.\n", out_path);
        return 0;
    }
    if (!write_file_all(out_path, data, len)) {
        print_errno("cannot write", out_path);
        return 0;
    }
    return 1;
}

int czip_decompress_one(const char *in_path, const char *out_path, const CzipOptions *opt, CzipStats *out_stats) {
    if (out_stats) memset(out_stats, 0, sizeof(*out_stats));
    uint64_t t0 = util_now_ms();

    FILE *fp = fopen(in_path, "rb");
    if (!fp) {
        print_errno("cannot open", in_path);
        return CZIP_ERR_IO;
    }

    CzipHeader hdr;
    if (!czip_header_read(fp, &hdr) || hdr.version != CZIP_VERSION) {
        fclose(fp);
        fprintf(stderr, "czip: error: invalid or unsupported format '%s'\n", in_path);
        return CZIP_ERR_FORMAT;
    }

    uint8_t *codebook = NULL;
    size_t codebook_len = 0;
    if (hdr.algo == CZIP_ALGO_HUFFMAN) {
        if (!read_codebook(fp, hdr.extra, &codebook, &codebook_len)) {
            fclose(fp);
            free(codebook);
            fprintf(stderr, "czip: error: corrupted codebook in '%s'\n", in_path);
            return CZIP_ERR_FORMAT;
        }
    }

    uint8_t *encoded = NULL;
    if (hdr.encoded_size != 0) {
        encoded = (uint8_t *)malloc(hdr.encoded_size);
        if (!encoded) {
            fclose(fp);
            free(codebook);
            return CZIP_ERR_NOMEM;
        }
        if (!read_exact(fp, encoded, hdr.encoded_size)) {
            fclose(fp);
            free(codebook);
            free(encoded);
            fprintf(stderr, "czip: error: truncated data in '%s'\n", in_path);
            return CZIP_ERR_FORMAT;
        }
    }

    fclose(fp);

    if (hdr.orig_size > (uint64_t)SIZE_MAX) {
        free(codebook);
        free(encoded);
        return CZIP_ERR_GENERAL;
    }

    uint8_t *out_buf = NULL;
    size_t out_len = 0;
    int ok = 0;
    if (hdr.algo == CZIP_ALGO_RLE) {
        if (hdr.padding_bits != 0) {
            free(codebook);
            free(encoded);
            return CZIP_ERR_FORMAT;
        }
        ok = rle_decode_packbits(encoded, hdr.encoded_size, &out_buf, &out_len, (size_t)hdr.orig_size);
    } else if (hdr.algo == CZIP_ALGO_HUFFMAN) {
        ok = huffman_decode_from_codebook(codebook, codebook_len, encoded, hdr.encoded_size, hdr.padding_bits, &out_buf, &out_len, (size_t)hdr.orig_size);
    }

    free(codebook);
    free(encoded);

    if (!ok) {
        free(out_buf);
        fprintf(stderr, "czip: error: failed to decode '%s'\n", in_path);
        return CZIP_ERR_FORMAT;
    }

    uint32_t out_crc = crc32(out_buf, out_len);
    if (!opt->no_check && out_crc != hdr.crc32) {
        free(out_buf);
        fprintf(stderr, "czip: error: CRC32 mismatch for '%s'\n", in_path);
        return CZIP_ERR_INTEGRITY;
    }

    if (!write_output_checked(out_path, out_buf, out_len, opt)) {
        free(out_buf);
        return CZIP_ERR_IO;
    }

    uint64_t t1 = util_now_ms();
    if (out_stats) {
        uint64_t in_sz = 0;
        util_file_size_u64(in_path, &in_sz);
        out_stats->orig_size = in_sz;
        out_stats->out_size = (uint64_t)out_len;
        out_stats->crc32 = out_crc;
        out_stats->elapsed_ms = t1 - t0;
        out_stats->algo_id = (CzipAlgoId)hdr.algo;
    }

    free(out_buf);
    return CZIP_OK;
}

int czip_verify_one(const char *in_path, const CzipOptions *opt, CzipStats *out_stats) {
    CzipStats st = {0};
    uint64_t t0 = util_now_ms();

    FILE *fp = fopen(in_path, "rb");
    if (!fp) {
        print_errno("cannot open", in_path);
        return CZIP_ERR_IO;
    }

    CzipHeader hdr;
    if (!czip_header_read(fp, &hdr) || hdr.version != CZIP_VERSION) {
        fclose(fp);
        fprintf(stderr, "czip: error: invalid or unsupported format '%s'\n", in_path);
        return CZIP_ERR_FORMAT;
    }

    uint8_t *codebook = NULL;
    size_t codebook_len = 0;
    if (hdr.algo == CZIP_ALGO_HUFFMAN) {
        if (!read_codebook(fp, hdr.extra, &codebook, &codebook_len)) {
            fclose(fp);
            free(codebook);
            fprintf(stderr, "czip: error: corrupted codebook in '%s'\n", in_path);
            return CZIP_ERR_FORMAT;
        }
    }

    uint8_t *encoded = NULL;
    if (hdr.encoded_size != 0) {
        encoded = (uint8_t *)malloc(hdr.encoded_size);
        if (!encoded) {
            fclose(fp);
            free(codebook);
            return CZIP_ERR_NOMEM;
        }
        if (!read_exact(fp, encoded, hdr.encoded_size)) {
            fclose(fp);
            free(codebook);
            free(encoded);
            fprintf(stderr, "czip: error: truncated data in '%s'\n", in_path);
            return CZIP_ERR_FORMAT;
        }
    }

    fclose(fp);

    if (hdr.orig_size > (uint64_t)SIZE_MAX) {
        free(codebook);
        free(encoded);
        return CZIP_ERR_GENERAL;
    }

    uint8_t *out_buf = NULL;
    size_t out_len = 0;
    int ok = 0;
    if (hdr.algo == CZIP_ALGO_RLE) ok = rle_decode_packbits(encoded, hdr.encoded_size, &out_buf, &out_len, (size_t)hdr.orig_size);
    else if (hdr.algo == CZIP_ALGO_HUFFMAN) ok = huffman_decode_from_codebook(codebook, codebook_len, encoded, hdr.encoded_size, hdr.padding_bits, &out_buf, &out_len, (size_t)hdr.orig_size);

    free(codebook);
    free(encoded);

    if (!ok) {
        free(out_buf);
        fprintf(stderr, "czip: error: failed to decode '%s'\n", in_path);
        return CZIP_ERR_FORMAT;
    }

    uint32_t out_crc = crc32(out_buf, out_len);
    free(out_buf);

    if (!opt->no_check && out_crc != hdr.crc32) {
        fprintf(stderr, "czip: error: CRC32 mismatch for '%s'\n", in_path);
        return CZIP_ERR_INTEGRITY;
    }

    uint64_t t1 = util_now_ms();
    if (out_stats) {
        uint64_t in_sz = 0;
        util_file_size_u64(in_path, &in_sz);
        st.orig_size = in_sz;
        st.out_size = (uint64_t)hdr.orig_size;
        st.crc32 = out_crc;
        st.elapsed_ms = t1 - t0;
        st.algo_id = (CzipAlgoId)hdr.algo;
        *out_stats = st;
    }
    return CZIP_OK;
}

int czip_info_one(const char *in_path, const CzipOptions *opt) {
    (void)opt;
    FILE *fp = fopen(in_path, "rb");
    if (!fp) {
        print_errno("cannot open", in_path);
        return CZIP_ERR_IO;
    }
    CzipHeader hdr;
    if (!czip_header_read(fp, &hdr) || hdr.version != CZIP_VERSION) {
        fclose(fp);
        fprintf(stderr, "czip: error: invalid or unsupported format '%s'\n", in_path);
        return CZIP_ERR_FORMAT;
    }
    fclose(fp);

    const char *algo = "unknown";
    if (hdr.algo == CZIP_ALGO_RLE) algo = "RLE";
    else if (hdr.algo == CZIP_ALGO_HUFFMAN) algo = "Huffman";

    printf("File      : %s\n", in_path);
    printf("Version   : %u\n", (unsigned)hdr.version);
    printf("Algo      : %s\n", algo);
    printf("Orig size : %llu\n", (unsigned long long)hdr.orig_size);
    printf("CRC32     : %08x\n", hdr.crc32);
    printf("Data size : %u\n", (unsigned)hdr.encoded_size);
    printf("Padding   : %u\n", (unsigned)hdr.padding_bits);
    if (hdr.algo == CZIP_ALGO_HUFFMAN) printf("Codebook  : %u\n", (unsigned)hdr.extra);
    return CZIP_OK;
}

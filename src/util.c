#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif

static int util_has_sep(char c) {
#ifdef _WIN32
    return c == '\\' || c == '/';
#else
    return c == '/';
#endif
}

int util_read_entire_file(const char *path, ByteBuffer *out) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0;
    }

    long sz = ftell(fp);
    if (sz < 0) {
        fclose(fp);
        return 0;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return 0;
    }

    uint8_t *buf = NULL;
    size_t len = (size_t)sz;
    if (len != 0) {
        buf = (uint8_t *)malloc(len);
        if (!buf) {
            fclose(fp);
            return 0;
        }

        size_t nread = fread(buf, 1, len, fp);
        if (nread != len) {
            free(buf);
            fclose(fp);
            return 0;
        }
    }

    fclose(fp);
    out->data = buf;
    out->len = len;
    return 1;
}

void util_free_buffer(ByteBuffer *buf) {
    if (!buf) return;
    free(buf->data);
    buf->data = NULL;
    buf->len = 0;
}

int util_file_exists(const char *path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES;
#else
    return access(path, F_OK) == 0;
#endif
}

int util_is_dir(const char *path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    if (attr == INVALID_FILE_ATTRIBUTES) return 0;
    return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return S_ISDIR(st.st_mode);
#endif
}

static int util_mkdir_one(const char *path) {
#ifdef _WIN32
    if (CreateDirectoryA(path, NULL)) return 1;
    return GetLastError() == ERROR_ALREADY_EXISTS;
#else
    if (mkdir(path, 0755) == 0) return 1;
    return errno == EEXIST;
#endif
}

int util_mkdirs(const char *path) {
    if (!path || !path[0]) return 0;

    if (util_is_dir(path)) return 1;

    size_t n = strlen(path);
    char *tmp = (char *)malloc(n + 1);
    if (!tmp) return 0;
    memcpy(tmp, path, n + 1);

    for (size_t i = 1; i < n; i++) {
        if (!util_has_sep(tmp[i])) continue;
        char old = tmp[i];
        tmp[i] = '\0';
        if (tmp[0] && !util_is_dir(tmp)) {
            if (!util_mkdir_one(tmp)) {
                free(tmp);
                return 0;
            }
        }
        tmp[i] = old;
    }

    if (!util_mkdir_one(tmp)) {
        free(tmp);
        return 0;
    }

    free(tmp);
    return 1;
}

int util_join_path(char *dst, size_t dst_cap, const char *a, const char *b) {
    if (!dst || dst_cap == 0) return 0;
    if (!a) a = "";
    if (!b) b = "";

#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif

    size_t la = strlen(a);
    size_t lb = strlen(b);

    int need_sep = 0;
    if (la > 0 && lb > 0 && !util_has_sep(a[la - 1]) && !util_has_sep(b[0])) need_sep = 1;
    if (la > 0 && lb > 0 && util_has_sep(a[la - 1]) && util_has_sep(b[0])) {
        a = a;
        la--;
    }

    size_t total = la + (size_t)need_sep + lb;
    if (total + 1 > dst_cap) return 0;

    memcpy(dst, a, la);
    size_t pos = la;
    if (need_sep) dst[pos++] = sep;
    memcpy(dst + pos, b, lb);
    dst[pos + lb] = '\0';
    return 1;
}

int util_change_ext(char *dst, size_t dst_cap, const char *path, const char *new_ext) {
    if (!dst || dst_cap == 0 || !path || !new_ext) return 0;
    const char *last_sep = NULL;
    for (const char *p = path; *p; p++) {
        if (util_has_sep(*p)) last_sep = p;
    }
    const char *base = last_sep ? last_sep + 1 : path;
    const char *dot = NULL;
    for (const char *p = base; *p; p++) {
        if (*p == '.') dot = p;
    }

    size_t head_len = dot ? (size_t)(dot - path) : strlen(path);
    size_t ext_len = strlen(new_ext);
    if (ext_len > 0 && new_ext[0] != '.') ext_len += 1;

    if (head_len + ext_len + 1 > dst_cap) return 0;
    memcpy(dst, path, head_len);
    size_t pos = head_len;
    if (new_ext[0] != '.') dst[pos++] = '.';
    memcpy(dst + pos, new_ext, strlen(new_ext));
    dst[pos + strlen(new_ext)] = '\0';
    return 1;
}

int util_strip_ext(char *dst, size_t dst_cap, const char *path, const char *ext) {
    if (!dst || dst_cap == 0 || !path || !ext) return 0;
    size_t lp = strlen(path);
    size_t le = strlen(ext);
    if (lp >= le && le > 0 && memcmp(path + (lp - le), ext, le) == 0) {
        if (lp - le + 1 > dst_cap) return 0;
        memcpy(dst, path, lp - le);
        dst[lp - le] = '\0';
        return 1;
    }
    if (lp + 1 > dst_cap) return 0;
    memcpy(dst, path, lp + 1);
    return 1;
}

int util_file_size_u64(const char *path, uint64_t *out_size) {
    if (!out_size) return 0;
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER sz;
    sz.HighPart = fad.nFileSizeHigh;
    sz.LowPart = fad.nFileSizeLow;
    *out_size = (uint64_t)sz.QuadPart;
    return 1;
#else
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    *out_size = (uint64_t)st.st_size;
    return 1;
#endif
}

uint64_t util_now_ms(void) {
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL;
#endif
}

uint32_t util_u32_le_read(const uint8_t b[4]) {
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

uint64_t util_u64_le_read(const uint8_t b[8]) {
    return (uint64_t)b[0] | ((uint64_t)b[1] << 8) | ((uint64_t)b[2] << 16) | ((uint64_t)b[3] << 24) |
           ((uint64_t)b[4] << 32) | ((uint64_t)b[5] << 40) | ((uint64_t)b[6] << 48) | ((uint64_t)b[7] << 56);
}

void util_u32_le_write(uint8_t b[4], uint32_t v) {
    b[0] = (uint8_t)(v & 0xFF);
    b[1] = (uint8_t)((v >> 8) & 0xFF);
    b[2] = (uint8_t)((v >> 16) & 0xFF);
    b[3] = (uint8_t)((v >> 24) & 0xFF);
}

void util_u64_le_write(uint8_t b[8], uint64_t v) {
    b[0] = (uint8_t)(v & 0xFF);
    b[1] = (uint8_t)((v >> 8) & 0xFF);
    b[2] = (uint8_t)((v >> 16) & 0xFF);
    b[3] = (uint8_t)((v >> 24) & 0xFF);
    b[4] = (uint8_t)((v >> 32) & 0xFF);
    b[5] = (uint8_t)((v >> 40) & 0xFF);
    b[6] = (uint8_t)((v >> 48) & 0xFF);
    b[7] = (uint8_t)((v >> 56) & 0xFF);
}

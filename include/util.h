#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t len;
} ByteBuffer;

int util_read_entire_file(const char *path, ByteBuffer *out);
void util_free_buffer(ByteBuffer *buf);

int util_file_exists(const char *path);
int util_is_dir(const char *path);
int util_mkdirs(const char *path);

int util_join_path(char *dst, size_t dst_cap, const char *a, const char *b);
int util_change_ext(char *dst, size_t dst_cap, const char *path, const char *new_ext);
int util_strip_ext(char *dst, size_t dst_cap, const char *path, const char *ext);

int util_file_size_u64(const char *path, uint64_t *out_size);

uint64_t util_now_ms(void);

uint32_t util_u32_le_read(const uint8_t b[4]);
uint64_t util_u64_le_read(const uint8_t b[8]);
void util_u32_le_write(uint8_t b[4], uint32_t v);
void util_u64_le_write(uint8_t b[8], uint64_t v);

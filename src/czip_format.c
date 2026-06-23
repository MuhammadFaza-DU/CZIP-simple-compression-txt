#include "czip_format.h"

#include "util.h"

#include <stdio.h>
#include <string.h>

static const uint8_t CZIP_MAGIC[4] = {0x43, 0x5A, 0x49, 0x50};

int czip_header_read(FILE *fp, CzipHeader *out) {
    if (!fp || !out) return 0;
    uint8_t buf[24];
    size_t n = fread(buf, 1, sizeof(buf), fp);
    if (n != sizeof(buf)) return 0;
    if (memcmp(buf, CZIP_MAGIC, 4) != 0) return 0;

    out->version = buf[4];
    out->algo = buf[5];
    out->orig_size = util_u64_le_read(&buf[6]);
    out->crc32 = util_u32_le_read(&buf[14]);
    out->encoded_size = util_u32_le_read(&buf[18]);
    out->padding_bits = buf[22];
    out->extra = buf[23];
    return 1;
}

int czip_header_write(FILE *fp, const CzipHeader *hdr) {
    if (!fp || !hdr) return 0;
    uint8_t buf[24];
    memcpy(buf, CZIP_MAGIC, 4);
    buf[4] = hdr->version;
    buf[5] = hdr->algo;
    util_u64_le_write(&buf[6], hdr->orig_size);
    util_u32_le_write(&buf[14], hdr->crc32);
    util_u32_le_write(&buf[18], hdr->encoded_size);
    buf[22] = hdr->padding_bits;
    buf[23] = hdr->extra;
    size_t n = fwrite(buf, 1, sizeof(buf), fp);
    return n == sizeof(buf);
}

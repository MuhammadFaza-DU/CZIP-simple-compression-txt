#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t bit_len;
    uint8_t bytes[32];
} HuffCode;

typedef struct HuffNode {
    uint64_t freq;
    int is_leaf;
    uint8_t sym;
    struct HuffNode *left;
    struct HuffNode *right;
} HuffNode;

typedef struct {
    HuffNode *root;
    uint8_t used_syms;
    HuffCode codes[256];
} HuffmanModel;

int huffman_build_model(const uint8_t *data, size_t len, HuffmanModel *out_model);
void huffman_free_model(HuffmanModel *model);

int huffman_encode(const HuffmanModel *model, const uint8_t *in, size_t in_len, uint8_t **out, size_t *out_len, uint8_t *out_padding_bits);
int huffman_decode_from_codebook(const uint8_t *codebook, size_t codebook_len, const uint8_t *in, size_t in_len, uint8_t padding_bits, uint8_t **out, size_t *out_len, size_t expected_out_len);

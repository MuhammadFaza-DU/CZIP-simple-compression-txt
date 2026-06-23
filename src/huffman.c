#include "huffman.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    HuffNode **items;
    size_t len;
} NodeHeap;

static void heap_swap(HuffNode **a, HuffNode **b) {
    HuffNode *t = *a;
    *a = *b;
    *b = t;
}

static int heap_less(const HuffNode *a, const HuffNode *b) {
    if (a->freq != b->freq) return a->freq < b->freq;
    if (a->is_leaf != b->is_leaf) return a->is_leaf > b->is_leaf;
    return a->sym < b->sym;
}

static void heap_sift_up(NodeHeap *h, size_t idx) {
    while (idx > 0) {
        size_t parent = (idx - 1) / 2;
        if (!heap_less(h->items[idx], h->items[parent])) break;
        heap_swap(&h->items[idx], &h->items[parent]);
        idx = parent;
    }
}

static void heap_sift_down(NodeHeap *h, size_t idx) {
    for (;;) {
        size_t left = idx * 2 + 1;
        size_t right = idx * 2 + 2;
        size_t smallest = idx;
        if (left < h->len && heap_less(h->items[left], h->items[smallest])) smallest = left;
        if (right < h->len && heap_less(h->items[right], h->items[smallest])) smallest = right;
        if (smallest == idx) break;
        heap_swap(&h->items[idx], &h->items[smallest]);
        idx = smallest;
    }
}

static int heap_push(NodeHeap *h, HuffNode *n) {
    h->items[h->len++] = n;
    heap_sift_up(h, h->len - 1);
    return 1;
}

static HuffNode *heap_pop(NodeHeap *h) {
    if (h->len == 0) return NULL;
    HuffNode *n = h->items[0];
    h->items[0] = h->items[h->len - 1];
    h->len--;
    if (h->len > 0) heap_sift_down(h, 0);
    return n;
}

static HuffNode *node_new_leaf(uint8_t sym, uint64_t freq) {
    HuffNode *n = (HuffNode *)calloc(1, sizeof(HuffNode));
    if (!n) return NULL;
    n->freq = freq;
    n->is_leaf = 1;
    n->sym = sym;
    return n;
}

static HuffNode *node_new_internal(HuffNode *left, HuffNode *right) {
    HuffNode *n = (HuffNode *)calloc(1, sizeof(HuffNode));
    if (!n) return NULL;
    n->freq = (left ? left->freq : 0) + (right ? right->freq : 0);
    n->is_leaf = 0;
    n->left = left;
    n->right = right;
    return n;
}

static void node_free(HuffNode *n) {
    if (!n) return;
    node_free(n->left);
    node_free(n->right);
    free(n);
}

static void set_bit(uint8_t *buf, uint8_t bit_idx, int bit) {
    uint8_t byte = bit_idx / 8;
    uint8_t off = (uint8_t)(7 - (bit_idx % 8));
    if (bit) buf[byte] |= (uint8_t)(1U << off);
    else buf[byte] &= (uint8_t)~(1U << off);
}

static int get_bit(const uint8_t *buf, size_t bit_idx) {
    size_t byte = bit_idx / 8;
    size_t off = 7 - (bit_idx % 8);
    return (buf[byte] >> off) & 1U;
}

static void build_codes_rec(const HuffNode *n, const uint8_t *path, uint8_t path_len, HuffCode codes[256]) {
    if (!n) return;
    if (n->is_leaf) {
        HuffCode c;
        memset(&c, 0, sizeof(c));
        if (path_len == 0) path_len = 1;
        c.bit_len = path_len;
        memcpy(c.bytes, path, (path_len + 7) / 8);
        codes[n->sym] = c;
        return;
    }

    uint8_t left_path[32];
    uint8_t right_path[32];
    memcpy(left_path, path, sizeof(left_path));
    memcpy(right_path, path, sizeof(right_path));

    if (path_len < 255) {
        set_bit(right_path, path_len, 1);
        build_codes_rec(n->left, left_path, (uint8_t)(path_len + 1), codes);
        build_codes_rec(n->right, right_path, (uint8_t)(path_len + 1), codes);
    }
}

int huffman_build_model(const uint8_t *data, size_t len, HuffmanModel *out_model) {
    if (!out_model) return 0;
    memset(out_model, 0, sizeof(*out_model));

    uint64_t freq[256] = {0};
    for (size_t i = 0; i < len; i++) freq[data[i]]++;

    size_t leaf_count = 0;
    for (int i = 0; i < 256; i++) if (freq[i] > 0) leaf_count++;
    out_model->used_syms = (uint8_t)leaf_count;
    if (leaf_count == 0) return 1;

    HuffNode **heap_items = (HuffNode **)calloc(leaf_count * 2 + 1, sizeof(HuffNode *));
    if (!heap_items) return 0;
    NodeHeap heap = {heap_items, 0};

    for (int i = 0; i < 256; i++) {
        if (freq[i] == 0) continue;
        HuffNode *leaf = node_new_leaf((uint8_t)i, freq[i]);
        if (!leaf) {
            free(heap_items);
            return 0;
        }
        heap_push(&heap, leaf);
    }

    while (heap.len > 1) {
        HuffNode *a = heap_pop(&heap);
        HuffNode *b = heap_pop(&heap);
        HuffNode *p = node_new_internal(a, b);
        if (!p) {
            node_free(a);
            node_free(b);
            for (size_t i = 0; i < heap.len; i++) node_free(heap.items[i]);
            free(heap_items);
            return 0;
        }
        heap_push(&heap, p);
    }

    out_model->root = heap_pop(&heap);
    free(heap_items);

    uint8_t path[32];
    memset(path, 0, sizeof(path));
    build_codes_rec(out_model->root, path, 0, out_model->codes);
    return 1;
}

void huffman_free_model(HuffmanModel *model) {
    if (!model) return;
    node_free(model->root);
    model->root = NULL;
}

int huffman_encode(const HuffmanModel *model, const uint8_t *in, size_t in_len, uint8_t **out, size_t *out_len, uint8_t *out_padding_bits) {
    if (!out || !out_len || !out_padding_bits) return 0;
    *out = NULL;
    *out_len = 0;
    *out_padding_bits = 0;

    if (in_len == 0) return 1;
    if (!model || !model->root) return 0;

    uint64_t bit_len = 0;
    for (size_t i = 0; i < in_len; i++) bit_len += (uint64_t)model->codes[in[i]].bit_len;

    uint64_t byte_len64 = (bit_len + 7) / 8;
    if (byte_len64 > (uint64_t)SIZE_MAX) return 0;
    size_t byte_len = (size_t)byte_len64;

    uint8_t *buf = NULL;
    if (byte_len != 0) {
        buf = (uint8_t *)calloc(byte_len, 1);
        if (!buf) return 0;
    }

    uint64_t wbit = 0;
    for (size_t i = 0; i < in_len; i++) {
        HuffCode c = model->codes[in[i]];
        for (uint8_t j = 0; j < c.bit_len; j++) {
            int bit = get_bit(c.bytes, j);
            if (bit) {
                size_t byte = (size_t)(wbit / 8);
                size_t off = (size_t)(7 - (wbit % 8));
                buf[byte] |= (uint8_t)(1U << off);
            }
            wbit++;
        }
    }

    uint8_t pad = (uint8_t)((8 - (bit_len % 8)) % 8);
    *out_padding_bits = pad;
    *out = buf;
    *out_len = byte_len;
    return 1;
}

typedef struct DecodeNode {
    int leaf;
    uint8_t sym;
    struct DecodeNode *child[2];
} DecodeNode;

static DecodeNode *dec_new(void) {
    DecodeNode *n = (DecodeNode *)calloc(1, sizeof(DecodeNode));
    return n;
}

static void dec_free(DecodeNode *n) {
    if (!n) return;
    dec_free(n->child[0]);
    dec_free(n->child[1]);
    free(n);
}

static int codebook_insert(DecodeNode *root, uint8_t sym, uint8_t bit_len, const uint8_t *bits) {
    DecodeNode *cur = root;
    for (uint8_t i = 0; i < bit_len; i++) {
        int b = get_bit(bits, i);
        if (!cur->child[b]) {
            cur->child[b] = dec_new();
            if (!cur->child[b]) return 0;
        }
        cur = cur->child[b];
    }
    if (cur->leaf) return 0;
    cur->leaf = 1;
    cur->sym = sym;
    return 1;
}

int huffman_decode_from_codebook(const uint8_t *codebook, size_t codebook_len, const uint8_t *in, size_t in_len, uint8_t padding_bits, uint8_t **out, size_t *out_len, size_t expected_out_len) {
    if (!out || !out_len) return 0;
    *out = NULL;
    *out_len = 0;

    DecodeNode *root = dec_new();
    if (!root) return 0;

    size_t r = 0;
    while (r < codebook_len) {
        if (r + 2 > codebook_len) {
            dec_free(root);
            return 0;
        }
        uint8_t sym = codebook[r++];
        uint8_t blen = codebook[r++];
        size_t nbytes = (blen + 7) / 8;
        if (r + nbytes > codebook_len) {
            dec_free(root);
            return 0;
        }
        if (!codebook_insert(root, sym, blen ? blen : 1, &codebook[r])) {
            dec_free(root);
            return 0;
        }
        r += nbytes;
    }

    uint8_t *buf = NULL;
    if (expected_out_len != 0) {
        buf = (uint8_t *)malloc(expected_out_len);
        if (!buf) {
            dec_free(root);
            return 0;
        }
    }

    uint64_t total_bits = (uint64_t)in_len * 8ULL;
    if (padding_bits > 7) {
        free(buf);
        dec_free(root);
        return 0;
    }
    if (total_bits < padding_bits) {
        free(buf);
        dec_free(root);
        return 0;
    }
    total_bits -= padding_bits;

    DecodeNode *cur = root;
    size_t w = 0;
    for (uint64_t bit = 0; bit < total_bits; bit++) {
        int b = get_bit(in, (size_t)bit);
        if (!cur->child[b]) {
            free(buf);
            dec_free(root);
            return 0;
        }
        cur = cur->child[b];
        if (cur->leaf) {
            if (w >= expected_out_len) {
                free(buf);
                dec_free(root);
                return 0;
            }
            buf[w++] = cur->sym;
            cur = root;
            if (w == expected_out_len) break;
        }
    }

    if (w != expected_out_len) {
        free(buf);
        dec_free(root);
        return 0;
    }

    dec_free(root);
    *out = buf;
    *out_len = w;
    return 1;
}

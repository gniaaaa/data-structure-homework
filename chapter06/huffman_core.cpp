/*
================================================================================
综合实践二 · 任务A：哈夫曼编解码核心（完全手写，无第三方压缩库）
================================================================================
接口（与课件一致）：
    size_t huffman_encode(const unsigned char *input, size_t input_len,
                          unsigned char **output);   // 返回压缩流长度，失败返回0
    size_t huffman_decode(const unsigned char *input, size_t input_len,
                          unsigned char **output);   // 返回还原长度，失败返回0

压缩流格式（自包含，解码不依赖任何全局状态）：
    [4B] 原始字节数 orig_len（小端）
    [4B] 位流字节数 bitstream_len（小端）
    [1B] 非零频率的符号个数 K（0 表示空输入）
    [K × 2B] 码表：(symbol, code_length) 对，按 (码长, 符号) 排序
    [bitstream_len B] 位流：MSB 优先按位拼接，末尾高位补 0

关键技术点：
  1. 频率统计：256 槽，二进制安全（不用 strlen）。
  2. 建树：手写最小堆，反复合并频率最小的两棵子树；单符号特判（码长1，无空码）。
  3. 码表：遍历树得 (sym,len,code)，按 (len,sym) 排序后生成 canonical code，
     使码表只需传 (symbol, code_length)，而非逐个码字。
  4. 位流打包：bit 累加器凑 8 位写一个字节；解包用 canonical 快速查表，
     由 orig_len 控制停止，避免把填充位误判为数据。
================================================================================
*/

#include <cstdio>
#include <cstdlib>
#include <cstring>

// ---------------- 哈夫曼树结点 ----------------
typedef struct HNode {
    int freq;
    int sym;                    // 叶子 0..255；内部结点 -1
    struct HNode *left, *right;
} HNode;

// ---------------- 手写最小堆 ----------------
typedef struct { HNode **a; int n, cap; } MinHeap;
static void heap_init(MinHeap *h, int cap) {
    h->a = (HNode**)std::malloc(sizeof(HNode*) * cap);
    h->n = 0; h->cap = cap;
}
static int less(HNode *x, HNode *y) {
    if (x->freq != y->freq) return x->freq < y->freq;
    return x->sym < y->sym;     // 确定性 tie-break
}
static void heap_push(MinHeap *h, HNode *p) {
    int i = h->n++;
    h->a[i] = p;
    while (i > 0) {
        int par = (i - 1) / 2;
        if (!less(h->a[i], h->a[par])) break;
        HNode *t = h->a[i]; h->a[i] = h->a[par]; h->a[par] = t;
        i = par;
    }
}
static HNode* heap_pop(MinHeap *h) {
    HNode *top = h->a[0];
    h->a[0] = h->a[--h->n];
    int i = 0;
    while (true) {
        int l = 2*i+1, r = 2*i+2, s = i;
        if (l < h->n && less(h->a[l], h->a[s])) s = l;
        if (r < h->n && less(h->a[r], h->a[s])) s = r;
        if (s == i) break;
        HNode *t = h->a[i]; h->a[i] = h->a[s]; h->a[s] = t;
        i = s;
    }
    return top;
}
static void heap_free(MinHeap *h) { std::free(h->a); }

// ---------------- 码表 ----------------
typedef struct { int sym, len; unsigned long long code; } CodeEntry;

static void collect_codes(HNode *node, unsigned long long code, int depth,
                          CodeEntry *tbl, int *cnt) {
    if (!node) return;
    if (node->sym >= 0) {
        tbl[*cnt].sym = node->sym;
        tbl[*cnt].len = (depth == 0 ? 1 : depth);
        tbl[*cnt].code = (depth == 0 ? 0ULL : code);
        (*cnt)++;
        return;
    }
    collect_codes(node->left,  (code << 1),       depth + 1, tbl, cnt);
    collect_codes(node->right, (code << 1) | 1ULL, depth + 1, tbl, cnt);
}
static int cmp_entry(const void *pa, const void *pb) {
    const CodeEntry *a = (const CodeEntry*)pa, *b = (const CodeEntry*)pb;
    if (a->len != b->len) return a->len - b->len;
    return a->sym - b->sym;
}
// canonical：按 (len,sym) 排序后，同长码字递增，换长时左移补齐
static void canonicalize(CodeEntry *tbl, int K) {
    unsigned long long code = 0;
    int prev = tbl[0].len;
    tbl[0].code = 0;
    for (int i = 1; i < K; i++) {
        if (tbl[i].len != prev) {
            code = (code + 1) << (tbl[i].len - prev);
            prev = tbl[i].len;
        } else {
            code = code + 1;
        }
        tbl[i].code = code;
    }
}
static void free_tree(HNode *p) {
    if (!p) return;
    free_tree(p->left); free_tree(p->right);
    std::free(p);
}

// ---------------- 小端读写 ----------------
static void put32(unsigned char *p, unsigned int v) {
    p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8);
    p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24);
}
static unsigned int get32(const unsigned char *p) {
    return (unsigned int)p[0] | ((unsigned int)p[1]<<8) |
           ((unsigned int)p[2]<<16) | ((unsigned int)p[3]<<24);
}

// ================================ 编码 ================================
size_t huffman_encode(const unsigned char *input, size_t input_len,
                      unsigned char **output)
{
    *output = 0;
    if (!input || input_len == 0) return 0;
    unsigned int freq[256] = {0};
    for (size_t i = 0; i < input_len; i++) freq[input[i]]++;
    int K = 0;
    for (int i = 0; i < 256; i++) if (freq[i]) K++;

    MinHeap heap; heap_init(&heap, K);
    for (int i = 0; i < 256; i++) if (freq[i]) {
        HNode *p = (HNode*)std::malloc(sizeof(HNode));
        p->freq = (int)freq[i]; p->sym = i; p->left = p->right = 0;
        heap_push(&heap, p);
    }
    HNode *root = 0;
    while (heap.n > 1) {
        HNode *a = heap_pop(&heap), *b = heap_pop(&heap);
        HNode *p = (HNode*)std::malloc(sizeof(HNode));
        p->freq = a->freq + b->freq; p->sym = -1; p->left = a; p->right = b;
        heap_push(&heap, p);
    }
    root = heap_pop(&heap);
    heap_free(&heap);

    CodeEntry *tbl = (CodeEntry*)std::malloc(sizeof(CodeEntry) * K);
    int cnt = 0;
    collect_codes(root, 0, 0, tbl, &cnt);
    std::qsort(tbl, K, sizeof(CodeEntry), cmp_entry);
    canonicalize(tbl, K);

    unsigned long long codes[256]; int lens[256];
    std::memset(lens, 0, sizeof(lens));
    for (int i = 0; i < K; i++) { codes[tbl[i].sym] = tbl[i].code; lens[tbl[i].sym] = tbl[i].len; }

    size_t total_bits = 0;
    for (size_t i = 0; i < input_len; i++) total_bits += lens[input[i]];
    size_t bitstream_len = (total_bits + 7) / 8;
    size_t out_len = 4 + 4 + 1 + (size_t)K * 2 + bitstream_len;
    unsigned char *out = (unsigned char*)std::malloc(out_len);
    if (!out) { free_tree(root); std::free(tbl); return 0; }

    size_t pos = 0;
    put32(out + pos, (unsigned int)input_len); pos += 4;
    put32(out + pos, (unsigned int)bitstream_len); pos += 4;
    out[pos++] = (unsigned char)K;
    for (int i = 0; i < K; i++) {
        out[pos++] = (unsigned char)tbl[i].sym;
        out[pos++] = (unsigned char)tbl[i].len;
    }
    std::memset(out + pos, 0, bitstream_len);

    size_t bitpos = 0;
    for (size_t i = 0; i < input_len; i++) {
        int s = input[i], len = lens[s];
        unsigned long long c = codes[s];
        for (int b = len - 1; b >= 0; b--) {
            if ((c >> b) & 1ULL)
                out[pos + bitpos/8] |= (unsigned char)(0x80 >> (bitpos % 8));
            bitpos++;
        }
    }
    free_tree(root); std::free(tbl);
    *output = out;
    return out_len;
}

// ================================ 解码 ================================
// canonical 解码表：count[len]，first[len]=该码长首码值，且符号按 canonical 顺序连续存放
typedef struct {
    int count[257];
    int first[257];
    int sym_index_base[257];    // 各码长符号在 symbols[] 中的起始下标
    int symbols[256];
} DecodeTable;

static void build_decode_table(const unsigned char *tbl, int K, DecodeTable *dt) {
    std::memset(dt->count, 0, sizeof(dt->count));
    for (int i = 0; i < K; i++) dt->count[tbl[i*2+1]]++;
    dt->first[1] = 0;
    for (int len = 1; len < 256; len++)
        dt->first[len+1] = (dt->first[len] + dt->count[len]) << 1;
    // 压缩流中码表已按 (len,sym) 排序，直接顺序填入即 canonical 顺序
    int base = 0;
    for (int len = 1; len < 256; len++) {
        dt->sym_index_base[len] = base;
        for (int i = 0; i < K; i++)
            if (tbl[i*2+1] == len) dt->symbols[base++] = tbl[i*2];
    }
}

size_t huffman_decode(const unsigned char *input, size_t input_len,
                      unsigned char **output)
{
    *output = 0;
    if (!input || input_len < 9) return 0;
    unsigned int orig_len = get32(input);
    unsigned int stream_len = get32(input + 4);
    if (orig_len == 0) return 0;
    int K = input[8];
    if (K < 1 || K > 256) return 0;
    if (9u + (unsigned)K*2 + stream_len > input_len) return 0;

    const unsigned char *tbl = input + 9;
    const unsigned char *bits = tbl + K*2;
    DecodeTable dt;
    build_decode_table(tbl, K, &dt);

    unsigned char *out = (unsigned char*)std::malloc(orig_len);
    if (!out) return 0;

    // K==1：特殊处理，全部还原为该符号
    if (K == 1) {
        std::memset(out, tbl[0], orig_len);
        *output = out;
        return orig_len;
    }

    size_t produced = 0;
    unsigned long long code = 0;
    int len = 0;
    for (unsigned int i = 0; i < stream_len && produced < orig_len; i++) {
        unsigned char byte = bits[i];
        for (int b = 7; b >= 0 && produced < orig_len; b--) {
            code = (code << 1) | ((byte >> b) & 1ULL);
            len++;
            int off = (int)code - dt.first[len];
            if (off >= 0 && off < dt.count[len]) {
                out[produced++] = (unsigned char)dt.symbols[dt.sym_index_base[len] + off];
                code = 0; len = 0;             // 匹配一个码字后复位
            }
        }
    }
    if (produced != orig_len) { std::free(out); return 0; }
    *output = out;
    return orig_len;
}

/*
================================================================================
综合实践二 · 任务B（路径S）+ 任务C
================================================================================
任务B 路径S：用规则引擎模拟 Agent 决定是否调用压缩工具：
  - payload 原始字节长度 > 阈值 THRESHOLD 时调用 huffman_compress；
  - 后续推理需要原文时调用 huffman_decompress，并逐字节比对验证；
  - 输出轮次表：轮次 | 原始字节 | 压缩后字节 | 节省比例 | 是否还原验证通过。
任务C：报告原始字节、压缩后（含码表）字节、码表字节及占比、往返验证结果。

压缩流进入上下文的方式：采用"外部缓存 + 引用 ID"，避免把二进制流塞进文本上下文。
下面用 C 侧的缓存数组模拟 huff://cache/<id>，解码时按 id 取回——
在报告中与"直接内联十六进制"方案做字节开销对比。
================================================================================
*/

#include "huffman_core.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#define THRESHOLD 64             // 模拟阈值（真实场景示例 4096，这里缩小便于演示）

// ---------- 外部缓存：模拟 huff://cache/<id> ----------
typedef struct {
    int id;
    unsigned char *data;
    size_t len;
    int used;
} CacheEntry;
static CacheEntry g_cache[64];
static int g_next_id = 1;

static int cache_put(const unsigned char *data, size_t len) {
    for (int i = 0; i < 64; i++) if (!g_cache[i].used) {
        g_cache[i].id = g_next_id++;
        g_cache[i].data = (unsigned char*)std::malloc(len);
        std::memcpy(g_cache[i].data, data, len);
        g_cache[i].len = len;
        g_cache[i].used = 1;
        return g_cache[i].id;
    }
    return -1;
}
static CacheEntry* cache_get(int id) {
    for (int i = 0; i < 64; i++)
        if (g_cache[i].used && g_cache[i].id == id) return &g_cache[i];
    return 0;
}
static void cache_clear() {
    for (int i = 0; i < 64; i++) if (g_cache[i].used) {
        std::free(g_cache[i].data); g_cache[i].used = 0;
    }
}

// ---------- huffman_compress_tool 的模拟封装 ----------
typedef struct {
    int cache_id;
    size_t compressed_bytes;
    size_t code_table_bytes;
    int encoded;
} CompressResult;

static CompressResult tool_compress(const unsigned char *payload, size_t len,
                                    const char *reason)
{
    CompressResult r = {0};
    unsigned char *stream = 0;
    size_t slen = huffman_encode(payload, len, &stream);
    if (slen == 0) { std::printf("      [tool] huffman_compress 失败\n"); return r; }
    int K = stream[8];
    r.cache_id = cache_put(stream, slen);
    r.compressed_bytes = slen;
    r.code_table_bytes = 1 + (size_t)K * 2;   // 1B K + K*(sym,len)
    r.encoded = 1;
    std::printf("      [tool] huffman_compress: reason=\"%s\", %zu -> %zu B, "
                "缓存ID=huff://cache/%d（码表 %zu B）\n",
                reason, len, slen, r.cache_id, r.code_table_bytes);
    std::free(stream);
    return r;
}

static int tool_decompress(int cache_id, const unsigned char *expect, size_t expect_len) {
    CacheEntry *e = cache_get(cache_id);
    if (!e) { std::printf("      [tool] 缓存未命中\n"); return 0; }
    unsigned char *out = 0;
    size_t olen = huffman_decode(e->data, e->len, &out);
    if (olen == 0) { std::printf("      [tool] huffman_decompress 失败\n"); return 0; }
    int ok = (olen == expect_len) && (std::memcmp(out, expect, expect_len) == 0);
    std::printf("      [tool] huffman_decompress: %zu -> %zu B, 逐字节比对 %s\n",
                e->len, olen, ok ? "[通过]" : "[失败]");
    std::free(out);
    return ok;
}

// ---------- 生成模拟的"工具输出"payload ----------
// 类型0：重复键名的 JSON（结构冗余，字符频率偏斜）
// 类型1：pytest 失败日志（重复行，长文本）
// 类型2：短小消息（不该压缩）
static void make_payload(int type, unsigned char *buf, size_t *len) {
    if (type == 0) {
        const char *s = "{\"code\":0,\"message\":\"success\",\"data\":{\"code\":0,"
                        "\"message\":\"success\",\"data\":{\"code\":0,\"message\":\"success\","
                        "\"data\":{\"code\":0,\"message\":\"success\",\"data\":{}}}}}";
        std::memcpy(buf, s, std::strlen(s)); *len = std::strlen(s);
    } else if (type == 1) {
        const char *line = "FAILED test_context.py::test_sliding_window - AssertionError: "
                           "token count mismatch at step 37, expected 58 got 62\n";
        size_t n = 0;
        for (int i = 0; i < 24; i++) { std::memcpy(buf+n, line, std::strlen(line)); n += std::strlen(line); }
        *len = n;
    } else {
        const char *s = "OK";
        std::memcpy(buf, s, 2); *len = 2;
    }
}

// ---------- 轮次表 ----------
typedef struct {
    int round;
    size_t original, compressed;
    int verified;
    int did_compress;
} RoundRow;

int main() {
    std::printf("========================================================\n");
    std::printf("综合实践二 · 任务B(路径S) + 任务C：模拟 Agent 循环\n");
    std::printf("压缩工具描述（JSON Schema）：\n");
    std::printf("  {\"name\":\"huffman_compress_tool\",\n");
    std::printf("   \"description\":\"Reversibly compress a bulky tool output into a "
                "compact binary stream before it enters the context window...\",\n");
    std::printf("   \"parameters\":{\"type\":\"object\",\"properties\":{"
                "\"payload\":{\"type\":\"string\"},\"reason\":{\"type\":\"string\"}}}}\n");
    std::printf("阈值 THRESHOLD=%d B；压缩流以外部缓存 huff://cache/<id> 引用\n", THRESHOLD);
    std::printf("========================================================\n\n");

    unsigned char payload[8192];
    RoundRow rows[16];
    int nrow = 0;
    const int types[8] = {0, 1, 2, 1, 0, 2, 1, 0};
    const char *reasons[8] = {
        "大段JSON重复键名，进入上下文前先压缩", "pytest日志超阈值，压缩省token",
        "短消息无需压缩", "日志再次出现，复用压缩工具",
        "JSON结构冗余", "短消息直接内联", "长日志压缩", "JSON重复键名"
    };

    size_t total_orig = 0, total_comp = 0;
    size_t code_table_total = 0;

    for (int round = 0; round < 8; round++) {
        size_t len = 0;
        make_payload(types[round], payload, &len);
        std::printf("[轮次 %d] payload 类型=%d，原始 %zu B\n", round+1, types[round], len);

        RoundRow row;
        row.round = round + 1;
        row.original = len;
        row.compressed = len;
        row.verified = 1;
        row.did_compress = 0;

        if (len > THRESHOLD) {
            // Agent 决定：调用压缩工具
            CompressResult r = tool_compress(payload, len, reasons[round]);
            row.did_compress = 1;
            row.compressed = r.compressed_bytes;
            code_table_total += r.code_table_bytes;
            total_orig += len;
            total_comp += r.compressed_bytes;

            // 后续推理需要原文：解压缩并逐字节验证
            int ok = tool_decompress(r.cache_id, payload, len);
            row.verified = ok;
        } else {
            std::printf("      [agent] 未超阈值，payload 直接进上下文（不调用工具）\n");
            total_orig += len;
            total_comp += len;
        }
        rows[nrow++] = row;
        std::printf("\n");
    }

    // ---------- 轮次表 ----------
    std::printf("===== 轮次表 =====\n");
    std::printf(" 轮次 | 原始字节 | 压缩后字节 | 节省比例 | 还原验证 | 是否压缩\n");
    std::printf("------+----------+------------+----------+----------+----------\n");
    for (int i = 0; i < nrow; i++) {
        double saved = rows[i].original
            ? 100.0 * (rows[i].original - rows[i].compressed) / rows[i].original : 0.0;
        std::printf("  %2d  | %8zu | %10zu | %7.1f%% | %8s | %s\n",
                    rows[i].round, rows[i].original, rows[i].compressed, saved,
                    rows[i].verified ? "通过" : "失败",
                    rows[i].did_compress ? "是" : "否");
    }

    // ---------- 任务C：压缩率分析 ----------
    std::printf("\n===== 任务C：压缩率分析 =====\n");
    size_t comp_orig = 0, comp_after = 0;
    for (int i = 0; i < nrow; i++) if (rows[i].did_compress) {
        comp_orig += rows[i].original; comp_after += rows[i].compressed;
    }
    std::printf("  压缩样本原始总字节    : %zu B\n", comp_orig);
    std::printf("  压缩后总字节(含码表)  : %zu B\n", comp_after);
    std::printf("  码表总字节            : %zu B（占压缩流 %.1f%%）\n",
                code_table_total, comp_after ? 100.0*code_table_total/comp_after : 0.0);
    std::printf("  净压缩率              : %.1f%%\n",
                comp_orig ? 100.0*(comp_orig-comp_after)/comp_orig : 0.0);
    std::printf("  编解码往返            : %s\n",
                [&]{ for(int i=0;i<nrow;i++) if(rows[i].did_compress && !rows[i].verified) return "存在失败"; return "100%通过（逐字节比对）"; }() );

    // ---------- 单字符边界测试（任务A硬性约束）----------
    std::printf("\n===== 单字符边界测试 =====\n");
    unsigned char single[5] = {'A','A','A','A','A'};
    unsigned char *s1 = 0;
    size_t l1 = huffman_encode(single, 5, &s1);
    unsigned char *d1 = 0;
    size_t dl1 = huffman_decode(s1, l1, &d1);
    std::printf("  输入5个'A': 压缩流 %zu B, 还原 %zu B, 比对 %s\n",
                l1, dl1, (dl1==5 && std::memcmp(d1,single,5)==0) ? "[通过]" : "[失败]");
    if (d1) std::free(d1); if (s1) std::free(s1);

    cache_clear();
    return 0;
}

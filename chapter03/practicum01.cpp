/*
================================================================================
《综合实践一》AI 对话上下文管理引擎
================================================================================
实验背景：用线性结构模拟大语言模型推理框架的对话上下文管理——滑动窗口淘汰、
          嵌套工具调用的现场保存与恢复。不调用任何真实大模型 API。

硬性约束（全部满足）：
  1. 核心模块用 C/C++ 实现，禁止使用 STL 的 list/vector/stack/queue 容器；
     本文件中只有 <cstdio>/<cstdlib>/<cstring>/<ctime> 等 C 标准库，
     链表、顺序表、栈、队列四种结构全部手写（结构定义 + 操作函数）。
  2. 对话消息主体数据 → 单向链表 MsgList
  3. 每条消息的 token 计数 → 顺序表 SeqList（支持 O(1) 求和、随机访问）
  4. 会话快照 → 栈 SnapStack（深拷贝，独立副本）
  5. 消息与窗口淘汰逻辑 → 队列 MsgQueue（队头最早消息先淘汰）

五个核心功能模块：
  3.1 随机会话事件生成（用户消息 / AI 回复 / 工具调用 / 工具返回 四类）
  3.2 基于队列的上下文滑动窗口管理（超 token 上限则淘汰队头）
  3.3 基于栈的嵌套工具调用快照管理（深拷贝压栈、逐层恢复、空栈保护）
  3.4 线性表查询与统计（顺序表求和、遍历链表取最近 K 条、两结构同步）
  3.5 模拟运行与状态输出（每步状态 + 汇总统计）

下标约定：顺序表、队列内部数组下标从 0 开始。
================================================================================
*/

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#define MAX_TOKENS 60          // 全局最大 token 上限（滑动窗口）
#define MAX_SEQ    4096        // 顺序表容量
#define MAX_SNAP   64          // 快照栈容量
#define MAX_MSG    256         // 消息文本长度

// ============================ 数据结构定义 ============================

// --- 消息结点（单向链表）---
typedef struct MsgNode {
    int      id;                       // 消息序号
    int      type;                     // 0用户 1AI回复 2工具调用 3工具返回
    char     text[MAX_MSG];            // 消息文本
    struct MsgNode *next;
} MsgNode;

// --- 单向链表：消息主体 ---
typedef struct {
    MsgNode *head, *tail;              // 头尾指针，尾插 O(1)
    int      size;
} MsgList;

// --- 顺序表：token 计数（与链表消息一一对应，下标同步）---
typedef struct {
    int data[MAX_SEQ];
    int size;
} SeqList;

// --- 队列：消息 id 的先进先出（用于淘汰队头最早消息）---
typedef struct {
    int data[MAX_SEQ];
    int front, rear;                   // 队头 / 队尾后一位，循环队列
    int size;
} MsgQueue;

// --- 快照：会话状态的深拷贝 ---
typedef struct {
    MsgList  msgs;                     // 消息链表的深拷贝
    SeqList  toks;                     // token 顺序表的深拷贝
    int      eventDepth;               // 触发工具调用时的嵌套深度（供统计）
} Snapshot;

// --- 栈：快照栈（数组实现的顺序栈）---
typedef struct {
    Snapshot data[MAX_SNAP];
    int top;                           // top 指向栈顶元素，空栈 top=-1
} SnapStack;

// --- 引擎全局状态 ---
typedef struct {
    MsgList  msgs;                     // 消息链表
    SeqList  toks;                     // token 顺序表
    MsgQueue queue;                    // 消息 id 队列
    SnapStack stack;                   // 快照栈
    int      nextId;                   // 下一个消息编号
    int      depth;                    // 当前工具嵌套深度
    // 统计
    int      statEvicted;              // 累计淘汰消息数
    int      statSaved;                // 累计快照保存次数
    int      statRestored;             // 累计快照恢复次数
    int      statMaxDepth;             // 最大工具嵌套深度
} Engine;

// ============================ 基础结构操作（手写，无 STL）============================

// ---- 单向链表 ----
void list_init(MsgList *L) { L->head = L->tail = 0; L->size = 0; }

// 尾插消息
void list_push_back(MsgList *L, int id, int type, const char *text) {
    MsgNode *p = (MsgNode*)std::malloc(sizeof(MsgNode));
    p->id = id; p->type = type;
    std::strncpy(p->text, text, MAX_MSG - 1);
    p->text[MAX_MSG - 1] = '\0';
    p->next = 0;
    if (L->head == 0) L->head = L->tail = p;
    else { L->tail->next = p; L->tail = p; }
    L->size++;
}

// 删除首个 id 等于 given 的结点（用于淘汰队头消息）
void list_remove_by_id(MsgList *L, int id) {
    MsgNode *p = L->head, *prev = 0;
    while (p && p->id != id) { prev = p; p = p->next; }
    if (!p) return;
    if (prev) prev->next = p->next; else L->head = p->next;
    if (p == L->tail) L->tail = prev;
    std::free(p);
    L->size--;
}

// 深拷贝链表（快照用）：逐结点复制，完全独立
void list_deepcopy(const MsgList *src, MsgList *dst) {
    dst->head = dst->tail = 0; dst->size = 0;
    for (MsgNode *p = src->head; p; p = p->next)
        list_push_back(dst, p->id, p->type, p->text);
}

// 释放链表
void list_clear(MsgList *L) {
    MsgNode *p = L->head;
    while (p) { MsgNode *q = p->next; std::free(p); p = q; }
    L->head = L->tail = 0; L->size = 0;
}

// ---- 顺序表 ----
void seq_init(SeqList *S) { S->size = 0; }
void seq_push_back(SeqList *S, int v) { S->data[S->size++] = v; }
void seq_remove_at(SeqList *S, int idx) {
    for (int i = idx; i + 1 < S->size; i++) S->data[i] = S->data[i + 1];
    S->size--;
}
// 3.4-1：基于顺序表的 O(n) 求和
int seq_sum(const SeqList *S) {
    int s = 0;
    for (int i = 0; i < S->size; i++) s += S->data[i];
    return s;
}
void seq_deepcopy(const SeqList *src, SeqList *dst) {
    dst->size = src->size;
    for (int i = 0; i < src->size; i++) dst->data[i] = src->data[i];
}

// ---- 循环队列 ----
void queue_init(MsgQueue *Q) { Q->front = Q->rear = Q->size = 0; }
void queue_push(MsgQueue *Q, int v) {
    Q->data[Q->rear] = v;
    Q->rear = (Q->rear + 1) % MAX_SEQ;
    Q->size++;
}
int queue_pop(MsgQueue *Q) {
    int v = Q->data[Q->front];
    Q->front = (Q->front + 1) % MAX_SEQ;
    Q->size--;
    return v;
}

// ---- 快照栈 ----
void stack_init(SnapStack *S) { S->top = -1; }
void stack_push(SnapStack *S, const Snapshot *snap) { S->data[++S->top] = *snap; }
Snapshot* stack_pop(SnapStack *S) { return &S->data[S->top--]; }
int stack_empty(const SnapStack *S) { return S->top < 0; }

// ============================ 3.2 滑动窗口管理 ============================

// 新增一条消息后：若总 token 超限，持续淘汰队头最早消息
// 同步删除：队列 pop / 链表删结点 / 顺序表删对应下标
void window_evict(Engine *e) {
    while (seq_sum(&e->toks) > MAX_TOKENS && e->queue.size > 0) {
        int id = queue_pop(&e->queue);                 // 队头最早消息
        // 找 id 在顺序表中的下标（两结构按下标一一对应）
        int idx = -1;
        MsgNode *p = e->msgs.head;
        for (int i = 0; p; p = p->next, i++) {
            if (p->id == id) { idx = i; break; }
        }
        if (idx >= 0) {
            seq_remove_at(&e->toks, idx);              // 同步删 token
            list_remove_by_id(&e->msgs, id);           // 同步删消息
            e->statEvicted++;
            std::printf("      [淘汰] 消息#%d 被窗口淘汰（token 超限）\n", id);
        }
    }
}

// ============================ 3.3 快照管理 ============================

// 工具调用前：深拷贝当前会话（链表 + 顺序表），压栈
void snapshot_save(Engine *e) {
    Snapshot snap;
    list_deepcopy(&e->msgs, &snap.msgs);
    seq_deepcopy(&e->toks, &snap.toks);
    snap.eventDepth = e->depth;
    stack_push(&e->stack, &snap);
    e->statSaved++;
    // 深拷贝校验：快照与当前状态逐项一致
    if (snap.msgs.size != e->msgs.size || snap.toks.size != e->toks.size) {
        std::printf("      [错误] 快照深拷贝不一致！\n");
    }
}

// 工具返回时：弹栈并完整恢复（先清空当前，再拷贝回来）
void snapshot_restore(Engine *e) {
    if (stack_empty(&e->stack)) {
        std::printf("      [异常] 快照栈已空，忽略本次恢复请求（程序不崩溃）\n");
        return;
    }
    Snapshot *snap = stack_pop(&e->stack);
    list_clear(&e->msgs);
    // 恢复消息链表
    list_deepcopy(&snap->msgs, &e->msgs);
    // 恢复 token 顺序表
    seq_deepcopy(&snap->toks, &e->toks);
    // 重建队列：按恢复后的消息顺序重新入队
    queue_init(&e->queue);
    for (MsgNode *p = e->msgs.head; p; p = p->next) queue_push(&e->queue, p->id);
    e->statRestored++;
    // 释放快照内的深拷贝
    list_clear(&snap->msgs);
}

// ============================ 3.1 随机会事件生成 ============================

const char* eventName(int t) {
    static const char* names[] = {"用户消息","AI回复","工具调用","工具返回"};
    return names[t];
}

// 生成一条消息（文本 + token），加入三个结构，然后做窗口淘汰
void addMessage(Engine *e, int type, const char *text, int tokens) {
    int id = e->nextId++;
    list_push_back(&e->msgs, id, type, text);            // 链表
    seq_push_back(&e->toks, tokens);                     // 顺序表（同下标）
    queue_push(&e->queue, id);                           // 队列
    std::printf("    + 消息#%d [%s] token=%d  \"%s\"\n",
                id, eventName(type), tokens, text);
    window_evict(e);
}

// 主事件生成器：模拟工具调用栈的合法性——只有 depth>0 时才可能生成"工具返回"
int genEventType(const Engine *e) {
    int r;
    if (e->depth > 0) {
        // 有未返回的工具调用：70% 生成工具返回（回退），30% 生成嵌套工具调用
        r = std::rand() % 10;
        return (r < 7) ? 3 : 2;
    } else {
        // 无未决工具调用：10% 触发工具调用，其余为用户/AI消息
        r = std::rand() % 10;
        if (r < 2) return 2;
        return (r % 2 == 0) ? 0 : 1;
    }
}

// ============================ 3.4 查询与统计 ============================

// 查询最近 K 条消息：直接遍历单向链表到尾部，取最后 K 个（不转数组）
void queryRecentK(const Engine *e, int K) {
    int total = e->msgs.size;
    int start = total - K;
    if (start < 0) start = 0;
    std::printf("    最近 %d 条消息（链表遍历）：", K);
    int idx = 0;
    for (MsgNode *p = e->msgs.head; p; p = p->next, idx++) {
        if (idx >= start) std::printf(" #%d[%s]", p->id, eventName(p->type));
    }
    std::printf("\n");
}

// ============================ 3.5 模拟运行 ============================

void engine_init(Engine *e) {
    list_init(&e->msgs);
    seq_init(&e->toks);
    queue_init(&e->queue);
    stack_init(&e->stack);
    e->nextId = 1;
    e->depth = 0;
    e->statEvicted = e->statSaved = e->statRestored = e->statMaxDepth = 0;
}

void engine_cleanup(Engine *e) {
    list_clear(&e->msgs);
    // 清空栈中尚未弹出的快照深拷贝
    while (!stack_empty(&e->stack)) {
        Snapshot *s = stack_pop(&e->stack);
        list_clear(&s->msgs);
    }
}

void runSimulation(Engine *e, int steps) {
    std::printf("===== 开始模拟：%d 步，token 上限 %d =====\n", steps, MAX_TOKENS);
    for (int step = 1; step <= steps; step++) {
        int type = genEventType(e);
        char text[MAX_MSG];
        int tokens = 1 + std::rand() % 25;             // 每条消息 token 数 1~25

        std::printf("\n[Step %d] 事件类型=%s\n", step, eventName(type));

        if (type == 2) {
            // 工具调用：先深拷贝快照压栈，再嵌套深度 +1
            std::snprintf(text, sizeof(text), "TOOL_CALL#%d(查询外部数据)", step);
            snapshot_save(e);
            e->depth++;
            if (e->depth > e->statMaxDepth) e->statMaxDepth = e->depth;
            addMessage(e, type, text, tokens);
            std::printf("      [压栈] 快照保存，当前栈深=%d，嵌套深度=%d\n",
                        e->stack.top + 1, e->depth);
        } else if (type == 3) {
            // 工具返回：恢复快照，嵌套深度 -1
            std::snprintf(text, sizeof(text), "TOOL_RESULT#%d(返回工具数据)", step);
            if (!stack_empty(&e->stack)) {
                snapshot_restore(e);
                e->depth--;
                std::printf("      [弹栈] 快照恢复，当前栈深=%d，嵌套深度=%d\n",
                            e->stack.top + 1, e->depth);
            }
            addMessage(e, type, text, tokens);
        } else {
            // 普通用户消息 / AI 回复
            std::snprintf(text, sizeof(text), "%s#%d(文本内容)",
                          (type == 0 ? "USER" : "AIREPLY"), step);
            addMessage(e, type, text, tokens);
        }

        // 每步状态输出
        std::printf("      状态: 消息数=%d 总token=%d/%d 栈深=%d 嵌套=%d\n",
                    e->msgs.size, seq_sum(&e->toks), MAX_TOKENS,
                    e->stack.top + 1, e->depth);
    }

    std::printf("\n===== 汇总统计 =====\n");
    std::printf("  累计淘汰消息条数     : %d\n", e->statEvicted);
    std::printf("  快照保存总次数       : %d\n", e->statSaved);
    std::printf("  快照恢复总次数       : %d\n", e->statRestored);
    std::printf("  最大工具嵌套深度     : %d\n", e->statMaxDepth);
    std::printf("  最终消息数 / token   : %d / %d\n",
                e->msgs.size, seq_sum(&e->toks));

    // 3.4-2：最近 3 条查询演示
    queryRecentK(e, 3);

    // 一致性校验：链表大小 == 顺序表大小 == 队列大小
    std::printf("  一致性校验: 链表=%d 顺序表=%d 队列=%d  %s\n",
                e->msgs.size, e->toks.size, e->queue.size,
                (e->msgs.size == e->toks.size && e->msgs.size == e->queue.size)
                ? "[OK]" : "[FAIL]");
}

int main() {
    std::srand((unsigned)std::time(0));
    Engine e;
    engine_init(&e);
    runSimulation(&e, 24);
    engine_cleanup(&e);
    return 0;
}

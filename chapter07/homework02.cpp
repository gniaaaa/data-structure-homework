/*
第二题 (6)：把无向图的邻接矩阵转换成邻接表。
    void convert(Mgraph g, Agraph *G)

下标从 0 开始。为了保持邻接表中结点的次序与矩阵列序一致，用尾插法建表。
*/

#include <iostream>
#include <cstring>
using namespace std;

#define MAXV 20

// 邻接矩阵
typedef struct {
    int n;                       // 顶点数
    int edges[MAXV][MAXV];       // edges[i][j]=1 表示 (i,j) 有边
} Mgraph;

// 邻接表的结点与表头
typedef struct ArcNode {
    int adjvex;                  // 邻接点编号
    struct ArcNode *next;
} ArcNode;

typedef struct {
    char data;                   // 顶点信息（本题用不到）
    ArcNode *first;              // 第一条边结点
} VNode;

typedef struct {
    int n;                       // 顶点数
    VNode vertices[MAXV];
} Agraph;

void convert(Mgraph g, Agraph *G)
{
    G->n = g.n;
    // 初始化各表头为空
    for (int i = 0; i < g.n; i++) {
        G->vertices[i].first = NULL;
        G->vertices[i].data = char('A' + i);
    }

    // 只扫上三角 j>i：无向图对称，每条边恰好处理一次
    for (int i = 0; i < g.n; i++) {
        for (int j = i + 1; j < g.n; j++) {
            if (g.edges[i][j] == 0) {
                continue;
            }
            // 尾插 j 到 i 的表
            ArcNode *p = new ArcNode;
            p->adjvex = j;
            p->next = NULL;
            if (G->vertices[i].first == NULL) {
                G->vertices[i].first = p;
            } else {
                ArcNode *q = G->vertices[i].first;
                while (q->next != NULL) q = q->next;
                q->next = p;
            }
            // 无向图：再尾插 i 到 j 的表
            ArcNode *r = new ArcNode;
            r->adjvex = i;
            r->next = NULL;
            if (G->vertices[j].first == NULL) {
                G->vertices[j].first = r;
            } else {
                ArcNode *s = G->vertices[j].first;
                while (s->next != NULL) s = s->next;
                s->next = r;
            }
        }
    }
}

void printAdjList(const Agraph &G)
{
    for (int i = 0; i < G.n; i++) {
        cout << "v" << i + 1 << ":";
        for (ArcNode *p = G.vertices[i].first; p != NULL; p = p->next) {
            cout << " -> " << p->adjvex + 1;   // 显示成题目里的 1 起编号
        }
        cout << endl;
    }
}

void release(Agraph &G)
{
    for (int i = 0; i < G.n; i++) {
        ArcNode *p = G.vertices[i].first;
        while (p != NULL) {
            ArcNode *q = p;
            p = p->next;
            delete q;
        }
        G->vertices[i].first = NULL;
    }
}

int main()
{
    // 第二题给的邻接矩阵（v1~v6 对应下标 0~5）
    int m[6][6] = {
        {0,1,1,1,0,0},
        {1,0,0,0,1,0},
        {1,0,0,0,1,0},
        {1,0,0,0,0,1},
        {0,1,1,0,0,0},
        {0,0,0,1,0,0}
    };
    Mgraph g;
    g.n = 6;
    // 注意：g.edges 是 20×20 的定长数组，不能用 memcpy 直接拷 6×6 的数据
    // （源按 6 元素换行、目标按 20 元素换行，字节错位）。必须逐元素赋值。
    for (int i = 0; i < 6; i++)
        for (int j = 0; j < 6; j++)
            g.edges[i][j] = m[i][j];

    Agraph G;
    convert(g, &G);
    cout << "由邻接矩阵转换得到的邻接表：" << endl;
    printAdjList(G);

    cout << endl << "期望："
         << "v1:->2->3->4 | v2:->1->5 | v3:->1->5 | "
         << "v4:->1->6 | v5:->2->3 | v6:->4" << endl;

    release(G);
    return 0;
}

/*
第五题

已知某图的邻接矩阵 A：若从 i 到 j 有边则 A[i][j]=1，否则为 0。
试编写算法求 A 的传递闭包 C：若从 i 到 j 有一条或多条路径则 C[i][j]=1，否则 0。
    typedef int adjmatrix[maxvtxnum][maxvtxnum];
    void change(adjmatrix A, adjmatrix C, int n);

思路：传递闭包 = Warshall 算法，与 Floyd 同构，只是把「+」换成逻辑或、「min」换成逻辑或：
    C = A（自反闭包：对角元置 1，顶点到自身视为可达）
    for k in 0..n-1:
        for i in 0..n-1:
            for j in 0..n-1:
                C[i][j] = C[i][j] || (C[i][k] && C[k][j])
含义：允许以 vk 为中间点，若 i 可达 k 且 k 可达 j，则 i 可达 j。
k 外层循环保证第 k 轮结束后 C[i][j]=1 当且仅当 i 到 j 存在仅用 {v0..vk} 作中间点的路径。
时间复杂度 O(n^3)，空间复杂度 O(n^2)（原地更新 C，不改 A）。
*/

#include <iostream>
using namespace std;

#define maxvtxnum 20
typedef int adjmatrix[maxvtxnum][maxvtxnum];

void change(adjmatrix A, adjmatrix C, int n)
{
    // 1) 复制邻接矩阵，并把对角元置 1（每个顶点到自身可达）
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            C[i][j] = A[i][j];
        }
        C[i][i] = 1;
    }

    // 2) Warshall 三重循环
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < n; i++) {
            if (C[i][k] == 0) {
                continue;            // i 到 k 不可达，跳过内层，省一半判断
            }
            for (int j = 0; j < n; j++) {
                if (C[k][j] && !C[i][j]) {
                    C[i][j] = 1;     // i->k->j 连通
                }
            }
        }
    }
}

void printMatrix(const char *name, adjmatrix M, int n)
{
    cout << name << endl;
    for (int i = 0; i < n; i++) {
        cout << "  ";
        for (int j = 0; j < n; j++) {
            cout << M[i][j] << ' ';
        }
        cout << endl;
    }
}

int main()
{
    // 测试图：0->1, 1->2, 2->3, 3->1（1-2-3 构成环），另有 0->4
    // 可达性：0 可达全体；1/2/3 三者互通但到不了 0 和 4；4 谁也到不了（只自身）
    int a[maxvtxnum][maxvtxnum] = {0};
    int n = 5;
    a[0][1] = a[1][2] = a[2][3] = a[3][1] = a[0][4] = 1;

    adjmatrix A, C;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            A[i][j] = a[i][j];

    printMatrix("邻接矩阵 A：", A, n);
    change(A, C, n);
    printMatrix("传递闭包 C：", C, n);

    cout << endl << "期望（对角为1；0行全1；1/2/3行在1,2,3列为1；4行只有4列）：" << endl;
    cout << "  1 1 1 1 1" << endl
         << "  0 1 1 1 0" << endl
         << "  0 1 1 1 0" << endl
         << "  0 1 1 1 0" << endl
         << "  0 0 0 0 1" << endl;
    return 0;
}

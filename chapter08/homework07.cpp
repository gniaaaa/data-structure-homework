/*
第七题

选取哈希函数 H(k) = (3k) MOD 11。
1) 用线性探测开放定址法处理冲突；
2) 用链地址法处理冲突；
在 0~10 的散列地址空间中对关键字序列 (22,41,53,46,30,13,01,67) 造哈希表，
并求等概率情况下查找成功时的平均查找长度、不成功时的平均查找长度以及装填因子。
下标即哈希地址 0..10（从 0 开始）。
*/

#include <iostream>
#include <cstring>
using namespace std;

#define M 11
const int keys[] = {22,41,53,46,30,13,1,67};
const int N = sizeof(keys)/sizeof(keys[0]);

int H(int k) { return (3*k) % 11; }

/* ---------- 1) 线性探测 ---------- */
void linearProbing(int table[], int cmp[])
{
    for (int i = 0; i < M; i++) table[i] = -1;   // -1 表示空
    for (int i = 0; i < N; i++) {
        int k = keys[i];
        int h = H(k);
        int c = 1;
        while (table[h] != -1) {                 // 冲突，线性探测下一个槽
            h = (h + 1) % M;
            c++;
        }
        table[h] = k;
        cmp[i] = c;                              // 该关键字的查找长度
    }
}

/* ---------- 2) 链地址 ---------- */
struct Node { int key; Node* next; };
void chaining(Node* heads[])
{
    for (int i = 0; i < M; i++) heads[i] = NULL;
    for (int i = 0; i < N; i++) {
        int k = keys[i], h = H(k);
        Node* p = new Node;
        p->key = k;
        p->next = heads[h];                      // 头插法
        heads[h] = p;
    }
}

int main()
{
    cout << "各关键字的哈希地址 H(k)=(3k)MOD11：" << endl;
    for (int i = 0; i < N; i++)
        cout << "  " << keys[i] << " -> " << H(keys[i]) << endl;

    /* ---- 线性探测 ---- */
    int table[M], cmp[N];
    linearProbing(table, cmp);
    cout << endl << "1) 线性探测开放定址法哈希表（下标0~10）：" << endl;
    for (int i = 0; i < M; i++)
        cout << "  [" << i << "] " << (table[i]==-1 ? "空" : to_string(table[i])) << endl;

    long long sumSucc = 0;
    for (int i = 0; i < N; i++) sumSucc += cmp[i];
    cout << "  查找成功 ASL = " << sumSucc << "/" << N
         << " = " << (double)sumSucc/N << endl;

    // 不成功：从每个地址 h 出发探测到空槽的比较次数
    int sumFail = 0;
    for (int h = 0; h < M; h++) {
        int i = h, c = 0;
        while (table[i] != -1) { i = (i+1)%M; c++; }
        sumFail += c + 1;
    }
    cout << "  查找不成功 ASL = " << sumFail << "/" << M
         << " = " << (double)sumFail/M << endl;
    cout << "  装填因子 α = " << N << "/" << M
         << " = " << (double)N/M << endl;

    /* ---- 链地址 ---- */
    Node* heads[M];
    chaining(heads);
    cout << endl << "2) 链地址法哈希表（下标0~10）：" << endl;
    long long succChain = 0;
    for (int i = 0; i < M; i++) {
        cout << "  [" << i << "] ";
        int pos = 1;
        for (Node* p = heads[i]; p != NULL; p = p->next) {
            cout << p->key << (p->next ? " -> " : "");
            succChain += pos++;
        }
        cout << endl;
    }
    cout << "  查找成功 ASL = " << succChain << "/" << N
         << " = " << (double)succChain/N << endl;
    // 链地址不成功：探测到空链表所比较的次数 = 所在链长（本实现按"查到链尾"计）
    int failChain = 0;
    for (int i = 0; i < M; i++) {
        int len = 0;
        for (Node* p = heads[i]; p != NULL; p = p->next) len++;
        failChain += len;
    }
    cout << "  查找不成功 ASL = " << failChain << "/" << M
         << " = " << (double)failChain/M << "（按各链长计）" << endl;

    for (int i = 0; i < M; i++) {
        Node* p = heads[i];
        while (p) { Node* q=p; p=p->next; delete q; }
    }
    return 0;
}
